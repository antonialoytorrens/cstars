/*
 * cstars - Software Heritage sweep.
 * Invoked as `cstars --swh-check` (cron). Resumable across runs: stops when
 * the rate limit is nearly exhausted; exponential backoff (1 day → 90 days)
 * via the swh_cache SQLite table.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "app.h"
#include "check_backoff.h"
#include "models.h"
#include "swh.h"
#include "swh_checker.h"
#include "url_set.h"
#include "xmalloc.h"

static void
log_swh_failure(const char *url, size_t idx, size_t total,
    const struct swh_result *result)
{
	if (result->http_status > 0 && result->error[0] != '\0')
		app_log(LOG_INFO, "[%zu/%zu] %s: failed (HTTP %ld: %s)",
		    idx, total, url, result->http_status, result->error);
	else if (result->http_status > 0)
		app_log(LOG_INFO, "[%zu/%zu] %s: failed (HTTP %ld)",
		    idx, total, url, result->http_status);
	else if (result->error[0] != '\0')
		app_log(LOG_INFO, "[%zu/%zu] %s: failed (curl: %s)",
		    idx, total, url, result->error);
	else
		app_log(LOG_INFO, "[%zu/%zu] %s: failed", idx, total, url);
}

static void
log_swh_stop(const struct swh_result *result, time_t now)
{
	if (result->rate_reset > 0 &&
	    (long long)result->rate_reset > (long long)now) {
		time_t	 reset = (time_t)result->rate_reset;
		char	 stamp[32];

		strftime(stamp, sizeof(stamp), "%Y-%m-%dT%H:%M:%S",
		    localtime(&reset));
		app_log(LOG_INFO, "HTTP %ld, stopping this run until %s",
		    result->http_status, stamp);
	} else
		app_log(LOG_INFO, "HTTP %ld, stopping this run",
		    result->http_status);
}

/* Returns 1 to stop the sweep. Sets *retry when the same URL should be repeated. */
static int
handle_swh_failure(const char *url, size_t idx, size_t total,
    const struct swh_result *result, int attempt, int *retry)
{
	int	wait_sec = 0;
	int	action;
	time_t	now;

	*retry = 0;
	log_swh_failure(url, idx, total, result);

	now = time(NULL);
	action = swh_rate_limit_action(result->http_status, result->rate_reset,
	    now, attempt, &wait_sec);
	if (action == SWH_LIMIT_RETRY) {
		if (wait_sec > 0) {
			app_log(LOG_INFO, "HTTP 429, sleeping %d s", wait_sec);
			nanosleep(&(struct timespec){ .tv_sec = (time_t)wait_sec },
			    NULL);
		}
		*retry = 1;
		return (0);
	}

	if (action == SWH_LIMIT_STOP) {
		log_swh_stop(result, now);
		return (1);
	}

	return (0);
}

static const char *
swh_status_label(int status)
{
	switch (status) {
	case SWH_STATUS_ARCHIVED:
		return ("archived");
	case SWH_STATUS_NOT_FOUND:
		return ("not found");
	default:
		return ("unknown");
	}
}

static int
swh_should_stop_for_rate(const struct swh_result *result)
{
	if (result->rate_remaining >= 0 && result->rate_remaining <= 1) {
		app_log(LOG_INFO,
		    "rate limit nearly exhausted, stopping this run");
		return (1);
	}
	return (0);
}

/*
 * Probe until success or a non-retryable failure. Returns 1 to stop the
 * sweep, 0 to continue (success or failed-but-continue). Sets *ok on success.
 */
static int
swh_probe_with_retries(const char *url, size_t idx, size_t total,
    struct swh_result *result, int *failed, int *ok)
{
	int	attempt;

	*ok = 0;
	for (attempt = 0;; attempt++) {
		int	retry;

		if (swh_check_origin(url,
		    app_cfg.swh_token[0] ? app_cfg.swh_token : NULL,
		    result) == 0) {
			*ok = 1;
			return (0);
		}

		if (handle_swh_failure(url, idx, total, result, attempt,
		    &retry)) {
			(*failed)++;
			return (1);
		}
		if (retry)
			continue;

		(*failed)++;
		return (0);
	}
}

/* Returns 1 to stop the run (rate limit), 0 to continue. */
static int
check_one_origin(const char *url, size_t idx, size_t total, time_t now,
    int *checked, int *skipped, int *failed)
{
	struct swh_result	result;
	int			status, have_cache, ok;
	unsigned		check_count;
	time_t			checked_at;

	have_cache = (swh_cache_get(url, &status, &checked_at,
	    &check_count) == 0);
	if (have_cache && !check_backoff_due(checked_at, check_count, now)) {
		(*skipped)++;
		app_log(LOG_INFO, "[%zu/%zu] %s: skipped (backoff)",
		    idx, total, url);
		return (0);
	}

	if (swh_probe_with_retries(url, idx, total, &result, failed, &ok))
		return (1);
	if (!ok)
		return (0);

	if (have_cache && status == result.status)
		check_count++;
	else
		check_count = 0;

	swh_cache_set(url, result.status, now, check_count);
	(*checked)++;

	app_log(LOG_INFO, "[%zu/%zu] %s: %s", idx, total, url,
	    swh_status_label(result.status));

	if (swh_should_stop_for_rate(&result))
		return (1);

	nanosleep(&(struct timespec){ .tv_nsec = 200000000 }, NULL);
	return (0);
}

int
swh_checker_run(void)
{
	struct url_set	set;
	size_t		i;
	int		checked, skipped, failed;
	time_t		now;

	if (swh_init() == -1) {
		app_log(LOG_ERR, "curl_global_init failed");
		return (1);
	}

	memset(&set, 0, sizeof(set));
	url_set_collect_sources(&set);

	now = time(NULL);
	app_log(LOG_INFO, "SWH token: %s",
	    app_cfg.swh_token[0] != '\0' ? "set" : "unset");
	app_log(LOG_INFO, "checking %zu distinct origins", set.count);

	checked = skipped = failed = 0;

	for (i = 0; i < set.count; i++) {
		if (check_one_origin(set.urls[i], i + 1, set.count, now,
		    &checked, &skipped, &failed))
			break;
	}

	app_log(LOG_INFO, "checked=%d skipped=%d failed=%d (of %zu)",
	    checked, skipped, failed, set.count);

	url_set_free(&set);
	swh_cleanup();

	return (0);
}
