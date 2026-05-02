#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "logs.h"

static int _verbose = 0;

void log_set_verbose(int v) { _verbose = v; }

static const char *timestamp(void) {
  static char buf[20];
  time_t t = time(NULL);
  struct tm *tm = localtime(&t);
  strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", tm);
  return buf;
}

static void _log(FILE *out, const char *prefix, const char *fmt, va_list ap) {
  fprintf(out, "%s %s ", timestamp(), prefix);
  vfprintf(out, fmt, ap);
  fputc('\n', out);
  fflush(out);
}

void log_debug(const char *fmt, ...) {
  if (!_verbose)
    return;
  va_list ap;
  va_start(ap, fmt);
  _log(stdout, "[DEBUG]", fmt, ap);
  va_end(ap);
}

void log_info(const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  _log(stdout, "[INFO]", fmt, ap);
  va_end(ap);
}

void log_err(const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  _log(stderr, "[ERR]", fmt, ap);
  va_end(ap);
}

void log_fatal(const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  _log(stderr, "[FATAL]", fmt, ap);
  va_end(ap);
  if (errno)
    fprintf(stderr, "       reason: %s\n", strerror(errno));
  exit(EXIT_FAILURE);
}
