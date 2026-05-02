#include <netinet/in.h>
#include <stdint.h>

#define CLIENT_RX_BUF 8 /* sized for the largest incoming message (BET = 8 bytes) */

typedef enum {
  STATE_CONNECTED = 0,
  STATE_ACCEPTED,
  STATE_BETTING,
} client_state_t;

typedef struct {
  int fd;
  int id;
  client_state_t state;
  uint32_t bet_number;
  char addr_str[INET6_ADDRSTRLEN];
  uint8_t rx_buf[CLIENT_RX_BUF];
  int rx_got;
} client_t;

void clients_init(int num_clients);
void clients_free(void);

client_t *client_alloc(int fd);
void client_free(client_t *c);

client_t *client_get(int id);
int client_count(void);
