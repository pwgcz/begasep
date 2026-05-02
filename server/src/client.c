#include <stdlib.h>
#include <string.h>

#include "client.h"
#include "logs.h"

static client_t *pool = NULL;
static int *free_stack = NULL;
static int free_top = 0;
static int pool_size = 0;

void clients_init(int num_clients) {
  pool_size = num_clients;
  pool = calloc(num_clients, sizeof(client_t));
  if (!pool)
    log_fatal("pool alloc");

  free_stack = malloc(num_clients * sizeof(int));
  if (!free_stack)
    log_fatal("free_stack alloc");

  for (int i = 0; i < num_clients; i++) {
    pool[i].fd = -1;
    free_stack[i] = i;
  }
  free_top = num_clients;
}

void clients_free(void) {
  free(pool);
  free(free_stack);
}

client_t *client_alloc(int fd) {
  if (free_top == 0)
    return NULL;
  int i = free_stack[--free_top];
  pool[i].id = i;
  pool[i].fd = fd;
  pool[i].state = STATE_CONNECTED;
  pool[i].bet_number = 0;
  pool[i].rx_got = 0;
  return &pool[i];
}

void client_free(client_t *c) {
  if (c && c->id >= 0 && c->id < pool_size && c->fd != -1) {
    free_stack[free_top++] = c->id;
    c->fd = -1;
  }
}

client_t *client_get(int id) {
  if (id >= 0 && id < pool_size && pool[id].fd != -1)
    return &pool[id];
  return NULL;
}

int client_count(void) {
  return pool_size - free_top;
}
