/*
 * cstars - allocation and logging shims.
 *
 * These abort on out-of-memory rather than returning NULL. Every call site
 * in the model layer relies on that, which is what keeps those files free of
 * allocation error handling.
 */

#ifndef CSTARS_XMALLOC_H
#define CSTARS_XMALLOC_H

#include <stddef.h>

/** xmalloc. */
void	*xmalloc(size_t);
/** xcalloc. */
void	*xcalloc(size_t, size_t);
/** xrealloc. */
void	*xrealloc(void *, size_t);
/** xstrdup. */
char	*xstrdup(const char *);

/*
 * Prefer the GNU attribute so analyzers (cppcheck) that define __GNUC__ but
 * not C11 still treat fatal() as noreturn. Stack _Noreturn when available.
 */
#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
#define APP_NORETURN_STD	_Noreturn
#else
#define APP_NORETURN_STD
#endif
#if defined(__GNUC__)
#define APP_NORETURN	APP_NORETURN_STD __attribute__((noreturn))
#define APP_PRINTF(f, a)	__attribute__((format(__printf__, (f), (a))))
#else
#define APP_NORETURN	APP_NORETURN_STD
#define APP_PRINTF(f, a)
#endif

/** fatal. */
APP_NORETURN void	 fatal(const char *, ...) APP_PRINTF(1, 2);

/* Severity levels mirror syslog's. */
#define LOG_ERR		3
#define LOG_WARNING	4
#define LOG_INFO	6

/** app_log. */
void	 app_log(int, const char *, ...) APP_PRINTF(2, 3);

#endif /* !CSTARS_XMALLOC_H */
