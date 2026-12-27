/*
 * rexlog.h - lightweight logging (file + OutputDebugString)
 * by the Retro Driver Consortium (initial development: ages2001)
 */
#ifndef REXLOG_H
#define REXLOG_H

#ifdef __cplusplus
extern "C" {
#endif

/* Open the log. 'tag' (e.g. "LDR", "CORE") prefixes every line. If path is
 * NULL the log goes only to the debugger (OutputDebugString). */
void rex_log_open(const char *path, const char *tag);
void rex_log_close(void);

/* printf-style line. A newline is appended automatically. */
void rex_logf(const char *fmt, ...);

#ifdef __cplusplus
}
#endif

#endif /* REXLOG_H */
