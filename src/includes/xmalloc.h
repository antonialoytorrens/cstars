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

void	*xmalloc(size_t);
void	*xcalloc(size_t, size_t);
void	*xrealloc(void *, size_t);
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
#else
#define APP_NORETURN	APP_NORETURN_STD
#endif

APP_NORETURN void	 fatal(const char *, ...)
			    __attribute__((format (printf, 1, 2)));

/* Severity levels mirror syslog's. */
#define LOG_ERR		3
#define LOG_WARNING	4
#define LOG_INFO	6

void	 app_log(int, const char *, ...)
	    __attribute__((format (printf, 2, 3)));

#endif /* !CSTARS_XMALLOC_H */
