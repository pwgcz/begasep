#ifndef CONFIG_H
#define CONFIG_H

#define BEGASEP_NUM_CLIENTS 40

typedef struct {
  int port;
  int num_client;
  int verbose;
} config_t;

void parse_args(int argc, char *argv[], config_t *cfg);
#endif
