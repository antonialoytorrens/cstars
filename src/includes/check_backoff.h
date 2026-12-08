/*
 * cstars - shared exponential backoff for the Software Heritage checker. Base 1 day, doubles per unchanged result,
 * capped at 90 days.
 */

#ifndef CSTARS_CHECK_BACKOFF_H
#define CSTARS_CHECK_BACKOFF_H

#include <time.h>

#define CHECK_BACKOFF_BASE_SEC	(24 * 60 * 60)		/* 1 day */
#define CHECK_BACKOFF_MAX_SEC	(90 * 24 * 60 * 60)	/* 90 days */

/** Interval until the next due check after `count` unchanged successes. */
time_t	check_backoff_interval(unsigned count);

/** True if never checked (checked_at == 0) or now is past the interval. */
int	check_backoff_due(time_t checked_at, unsigned count, time_t now);

/*
 * What to do after one Software Heritage response that is not a definitive
 * archive answer. HTTP 403 always stops. `attempt` is how many times this
 * URL was already retried for HTTP 429 (0 on the first 429). `rate_reset`
 * is a unix time, or 0.
 */
#define SWH_RATE_LIMIT_MAX_SLEEP_SEC	120
#define SWH_RATE_LIMIT_MAX_RETRIES	3
#define SWH_RATE_LIMIT_BASE_SLEEP_SEC	10

#define SWH_LIMIT_STOP			(-1)	/* end the sweep */
#define SWH_LIMIT_CONTINUE		0	/* next URL */
#define SWH_LIMIT_RETRY			1	/* sleep, then same URL */

/** swh_rate_limit_action. */
int	swh_rate_limit_action(long http_status, long rate_reset, time_t now,
	    int attempt, int *wait_sec);

#endif /* !CSTARS_CHECK_BACKOFF_H */
