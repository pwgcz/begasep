#include <getopt.h>
#include <stdio.h>
#include <stdlib.h>

#include "config.h"
#include "logs.h"

void parse_args(int argc, char *argv[], config_t *cfg) {
  cfg->port = 2222;
  cfg->num_client = BEGASEP_NUM_CLIENTS;
  cfg->verbose = 0;

  int opt;
  while ((opt = getopt(argc, argv, "p:n:vh")) != -1) {
    switch (opt) {
    case 'p': {
      char *end;
      long v = strtol(optarg, &end, 10);
      if (*end || v < 1 || v > 65535)
        log_fatal("invalid port");

      cfg->port = (int)v;
      break;
    }
    case 'n': {
      char *end;
      long v = strtol(optarg, &end, 10);
      if (*end || v < 1 || v > 64500)
        log_fatal("invalid client count");
      cfg->num_client = (int)v;
      break;
    }
    case 'v':
      cfg->verbose = 1;
      break;
    case 'h':
    default:
      fprintf(stderr,
              "Usage %s [-v] [-p port] [-n clients]\n"
              " -v          verbose\n"
              " -p port     listen port (default: 2222)\n"
              " -n count    max clients 1-64500 (default: 40)\n",
              argv[0]);
      exit(opt == 'h' ? EXIT_SUCCESS : EXIT_FAILURE);
    }
  }
}
