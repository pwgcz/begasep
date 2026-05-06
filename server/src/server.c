#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <arpa/inet.h>
#include <signal.h>
#include <sys/signalfd.h>
#include <sys/timerfd.h>

#include "client.h"
#include "config.h"
#include "libproto.h"
#include "logs.h"

#define BACKLOG 128
#define MAX_EVENTS 64
#define ROUND_INTERVAL_SEC 15

static int _ev_server, _ev_timer, _ev_signal;

#define EV_SERVER ((void *)&_ev_server)
#define EV_TIMER ((void *)&_ev_timer)
#define EV_SIGNAL ((void *)&_ev_signal)

static int setnonblocking(int sockfd) {
  return fcntl(sockfd, F_SETFL, fcntl(sockfd, F_GETFL, 0) | O_NONBLOCK);
}

static uint32_t random_in_range(uint32_t min, uint32_t max) {
  /* arc4random_uniform avoids modulo bias — available on Linux/FreeBSD */
  return min + arc4random_uniform(max - min + 1);
}

static void client_teardown(int epfd, client_t *c) {
  log_info("client [id=%d, fd=%d, addr=%s] disconnected", c->id, c->fd,
           c->addr_str);
  epoll_ctl(epfd, EPOLL_CTL_DEL, c->fd, NULL);
  close(c->fd);
  client_free(c);
}

static void handle_state_connected(int epfd, client_t *c) {
  recv_result r = recv_fill(c->fd, c->rx_buf, &c->rx_got, MSG_OPEN_LEN);
  if (r == RECV_AGAIN)
    return;
  if (r != RECV_OK) {
    client_teardown(epfd, c);
    return;
  }

  begasep_header_t hdr;
  if (proto_decode_header(c->rx_buf, &hdr) != PROTO_OK ||
      proto_validate_open(&hdr) != PROTO_OK) {
    client_teardown(epfd, c);
    return;
  }

  uint8_t resp[MSG_ACCEPT_LEN];
  proto_build_accept(resp, (uint16_t)c->id);
  if (send(c->fd, resp, MSG_ACCEPT_LEN, MSG_NOSIGNAL) != MSG_ACCEPT_LEN) {
    client_teardown(epfd, c);
    return;
  }

  c->rx_got = 0;
  c->state = STATE_ACCEPTED;
  log_info("client [id=%d] OPEN received, ACCEPT sent", c->id);
}

static void handle_state_accepted(int epfd, client_t *c) {
  recv_result r = recv_fill(c->fd, c->rx_buf, &c->rx_got, MSG_BET_LEN);
  if (r == RECV_AGAIN)
    return;
  if (r != RECV_OK) {
    client_teardown(epfd, c);
    return;
  }

  begasep_header_t hdr;
  if (proto_decode_header(c->rx_buf, &hdr) != PROTO_OK) {
    client_teardown(epfd, c);
    return;
  }

  uint32_t bet;
  if (proto_validate_bet(&hdr, c->rx_buf, (uint16_t)c->id, &bet) != PROTO_OK) {
    client_teardown(epfd, c);
    return;
  }

  c->rx_got = 0;
  c->bet_number = bet;
  c->state = STATE_BETTING;
  log_info("client [id=%d] bet placed: 0x%08x (%u)", c->id, bet, bet);
}

static void handle_state_betting(int epfd, client_t *c) {
  client_teardown(epfd, c);
}

static void epoll_add(int epfd, int fd, void *tag) {
  struct epoll_event ev = {
      .events = EPOLLIN,
      .data.ptr = tag,
  };
  if (epoll_ctl(epfd, EPOLL_CTL_ADD, fd, &ev) < 0)
    log_fatal("epoll_ctl ADD failed");
}

static void handle_accept(int epfd, int lfd) {
  struct sockaddr_in6 addr;
  socklen_t addrlen = sizeof(addr);

  int cfd = accept(lfd, (struct sockaddr *)&addr, &addrlen);
  if (cfd < 0) {
    log_err("accept() failed: %s", strerror(errno));
    return;
  }
  if (setnonblocking(cfd) < 0) {
    log_err("setnonblocking failed: %s", strerror(errno));
    close(cfd);
    return;
  }

  char addr_str[INET6_ADDRSTRLEN];
  inet_ntop(AF_INET6, &addr.sin6_addr, addr_str, sizeof(addr_str));

  client_t *c = client_alloc(cfd);
  if (!c) {
    log_info("max clients reached, rejecting %s", addr_str);
    close(cfd);
    return;
  }
  strncpy(c->addr_str, addr_str, sizeof(c->addr_str) - 1);

  epoll_add(epfd, cfd, c);

  log_info("client [id=%d] connected from %s, waiting for OPEN", c->id,
           addr_str);
}

static void handle_client(int epfd, client_t *c) {
  switch (c->state) {
  case STATE_CONNECTED:
    handle_state_connected(epfd, c);
    break;
  case STATE_ACCEPTED:
    handle_state_accepted(epfd, c);
    break;
  case STATE_BETTING:
    handle_state_betting(epfd, c);
    break;
  }
}

static void handle_round(int epfd, int tfd, config_t *cfg) {
  uint64_t exp;
  if (read(tfd, &exp, sizeof(exp)) < 0)
    return;

  if (client_count() == 0) {
    log_debug("no clients");
    return;
  }

  uint32_t winning = random_in_range(BEGASEP_NUM_MIN, BEGASEP_NUM_MAX);
  log_info("=== betting round — winning number: 0x%08x (%u) ===", winning,
           winning);

  /* iterate pool — send RESULT to every BETTING client */
  for (int i = 0; i < cfg->num_client; i++) {
    client_t *c = client_get(i);
    if (!c || c->state != STATE_BETTING)
      continue;

    uint8_t status = (c->bet_number == winning) ? 1 : 0;
    uint8_t msg[MSG_RESULT_LEN];
    proto_build_result(msg, (uint16_t)c->id, status, winning);
    if (send(c->fd, msg, MSG_RESULT_LEN, MSG_NOSIGNAL) != MSG_RESULT_LEN)
      log_err("client [id=%d] result send failed", c->id);

    if (status) {
      log_info("=== THE WINNER: client [id=%d addr=%s] bet 0x%08x ===", c->id,
               c->addr_str, c->bet_number);
    }

    client_teardown(epfd, c);
  }
}

static int create_listen_socket(config_t *cfg) {
  int sfd = socket(AF_INET6, SOCK_STREAM, 0);
  if (sfd < 0)
    log_fatal("socket");

  int opt = 1, off = 0;
  setsockopt(sfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
  setsockopt(sfd, IPPROTO_IPV6, IPV6_V6ONLY, &off, sizeof(off));

  struct sockaddr_in6 addr = {
      .sin6_family = AF_INET6,
      .sin6_port = htons(cfg->port),
      .sin6_addr = in6addr_any,
  };
  if (bind(sfd, (struct sockaddr *)&addr, sizeof(addr)) < 0)
    log_fatal("bind");
  if (setnonblocking(sfd) < 0) {
    log_fatal("setnonblocking failed");
  }

  if (listen(sfd, BACKLOG) < 0)
    log_fatal("listen");
  return sfd;
}

static int create_timer(int interval_sec) {
  int fd = timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK);
  if (fd < 0)
    log_fatal("timerfd_create");

  struct itimerspec ts = {
      .it_interval = {.tv_sec = interval_sec},
      .it_value = {.tv_sec = interval_sec},
  };
  if (timerfd_settime(fd, 0, &ts, NULL) < 0)
    log_fatal("timerfd_settime");
  return fd;
}

static int create_signal_fd(void) {
  sigset_t mask;
  sigemptyset(&mask);
  sigaddset(&mask, SIGINT);
  sigaddset(&mask, SIGTERM);

  /* block normal delivery so the signals arrive only via signalfd */
  if (sigprocmask(SIG_BLOCK, &mask, NULL) < 0)
    log_fatal("sigprocmask");

  int fd = signalfd(-1, &mask, SFD_NONBLOCK);
  if (fd < 0)
    log_fatal("signalfd");
  return fd;
}

static void server_run(config_t *cfg) {
  clients_init(cfg->num_client);

  int epfd = epoll_create1(0);
  if (epfd < 0)
    log_fatal("epoll_create1");

  int lfd = create_listen_socket(cfg);
  int tfd = create_timer(ROUND_INTERVAL_SEC);
  int sfd = create_signal_fd();

  epoll_add(epfd, lfd, EV_SERVER);
  epoll_add(epfd, tfd, EV_TIMER);
  epoll_add(epfd, sfd, EV_SIGNAL);

  log_info("listening on port %d, max clients %d", cfg->port, cfg->num_client);

  struct epoll_event events[MAX_EVENTS];

  for (;;) {
    int n = epoll_wait(epfd, events, MAX_EVENTS, -1);
    if (n < 0 && errno == EINTR)
      continue;

    for (int i = 0; i < n; i++) {
      void *ptr = events[i].data.ptr;
      if (ptr == EV_SERVER)
        handle_accept(epfd, lfd);
      else if (ptr == EV_TIMER)
        handle_round(epfd, tfd, cfg);
      else if (ptr == EV_SIGNAL) {
        struct signalfd_siginfo si;
        read(sfd, &si, sizeof(si));
        log_info("Received signal: %u, shutting down cleanly", si.ssi_signo);
        for (int j = 0; j < cfg->num_client; j++) {
          client_t *c = client_get(j);
          if (c)
            close(c->fd);
        }
        clients_free();
        close(lfd);
        close(tfd);
        close(sfd);
        close(epfd);
        log_info("Program exited gracefully");
        exit(EXIT_SUCCESS);
      } else
        handle_client(epfd, (client_t *)ptr);
    }
  }
}

int main(int argc, char *argv[]) {
  config_t cfg;
  parse_args(argc, argv, &cfg);
  log_set_verbose(cfg.verbose);

  log_debug("Starting begsep server!");
  server_run(&cfg);

  return (EXIT_SUCCESS);
}
