/*
 * cstars - upstream origin existence sweep (`cstars --origin-check`).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "app.h"
#include "check_backoff.h"
#include "models.h"
#include "origin.h"
#include "origin_checker.h"
#include "url_set.h"
#include "xmalloc.h"

static void
probe_one(const char *url, size_t idx, size_t total, time_t now,
    int *checked, int *skipped, int *failed)
{
	struct origin_result	result;
	int			status, have_cache, rc;
	unsigned		check_count;
	time_t			checked_at;
	const char		*label;

	have_cache = (origin_cache_get(url, &status, &checked_at,
	    &check_count) == 0);
	if (have_cache && !check_backoff_due(checked_at, check_count, now)) {
		(*skipped)++;
		app_log(LOG_INFO, "[%zu/%zu] %s: skipped (backoff)",
		    idx, total, url);
		return;
	}

	rc = origin_probe(url, &result);
	if (rc == -1) {
		(*failed)++;
		if (result.error[0] != '\0')
			app_log(LOG_INFO, "[%zu/%zu] %s: failed: %s",
			    idx, total, url, result.error);
		else
			app_log(LOG_INFO, "[%zu/%zu] %s: failed",
			    idx, total, url);
		return;
	}

	if (have_cache && status == result.status)
		check_count++;
	else
		check_count = 0;

	origin_cache_set(url, result.status, now, check_count);
	(*checked)++;

	label = (result.status == ORIGIN_STATUS_ALIVE) ? "alive" : "gone";
	app_log(LOG_INFO, "[%zu/%zu] %s: %s", idx, total, url, label);

	nanosleep(&(struct timespec){ .tv_nsec = 200000000 }, NULL);
}

int
origin_checker_run(void)
{
	struct url_set	set;
	size_t		i;
	int		checked, skipped, failed;
	time_t		now;

	if (origin_probe_init() == -1) {
		app_log(LOG_ERR, "git_libgit2_init failed");
		return (1);
	}

	memset(&set, 0, sizeof(set));
	url_set_collect_sources(&set);

	now = time(NULL);
	app_log(LOG_INFO, "probing %zu distinct origins", set.count);

	checked = skipped = failed = 0;
	for (i = 0; i < set.count; i++)
		probe_one(set.urls[i], i + 1, set.count, now, &checked,
		    &skipped, &failed);

	app_log(LOG_INFO, "checked=%d skipped=%d failed=%d (of %zu)",
	    checked, skipped, failed, set.count);

	url_set_free(&set);
	origin_probe_cleanup();
	return (0);
}
