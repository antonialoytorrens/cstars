/*
 * cstars - shared exponential backoff for periodic checkers.
 */

#include "check_backoff.h"

time_t
check_backoff_interval(unsigned count)
{
	time_t		interval;
	unsigned	i;

	interval = CHECK_BACKOFF_BASE_SEC;
	for (i = 0; i < count; i++) {
		if (interval >= CHECK_BACKOFF_MAX_SEC / 2)
			return (CHECK_BACKOFF_MAX_SEC);
		interval *= 2;
	}
	if (interval > CHECK_BACKOFF_MAX_SEC)
		return (CHECK_BACKOFF_MAX_SEC);
	return (interval);
}

int
check_backoff_due(time_t checked_at, unsigned count, time_t now)
{
	if (checked_at == 0)
		return (1);
	return (now >= checked_at + check_backoff_interval(count));
}

static int
swh_rate_limit_retry(long rate_reset, time_t now, int attempt, int *wait_sec)
{
	long long	wait;
	int		i;

	if (attempt >= SWH_RATE_LIMIT_MAX_RETRIES)
		return (SWH_LIMIT_STOP);

	/* A reset at or just after `now` is a short wait. Past or absent is not. */
	if (rate_reset > 0 && (long long)rate_reset >= (long long)now) {
		wait = (long long)rate_reset - (long long)now;
		if (wait > SWH_RATE_LIMIT_MAX_SLEEP_SEC)
			return (SWH_LIMIT_STOP);
		if (wait_sec != NULL)
			*wait_sec = (int)wait;
		return (SWH_LIMIT_RETRY);
	}

	wait = SWH_RATE_LIMIT_BASE_SLEEP_SEC;
	for (i = 0; i < attempt; i++)
		wait *= 2;
	if (wait_sec != NULL)
		*wait_sec = (int)wait;
	return (SWH_LIMIT_RETRY);
}

int
swh_rate_limit_action(long http_status, long rate_reset, time_t now,
    int attempt, int *wait_sec)
{
	if (wait_sec != NULL)
		*wait_sec = 0;

	if (http_status == 403)
		return (SWH_LIMIT_STOP);
	if (http_status != 429)
		return (SWH_LIMIT_CONTINUE);
	return (swh_rate_limit_retry(rate_reset, now, attempt, wait_sec));
}
