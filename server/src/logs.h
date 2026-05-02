#ifndef LOGS_H
#define LOGS_H

void log_set_verbose(int v);

void log_debug(const char *fmt, ...);
void log_info(const char *fmt, ...);
void log_err(const char *fmt, ...);
void log_fatal(const char *fmt, ...) __attribute__((noreturn));

#endif
