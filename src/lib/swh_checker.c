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
#include "xmalloc.h"

struct url_set {
	char	**urls;
	size_t	  count;
	size_t	  cap;
};

static void
url_set_add(struct url_set *set, const char *url)
{
	size_t	i;

	for (i = 0; i < set->count; i++) {
		if (!strcmp(set->urls[i], url))
			return;
	}

	if (set->count == set->cap) {
		set->cap = set->cap ? set->cap * 2 : 256;
		set->urls = xrealloc(set->urls, set->cap * sizeof(*set->urls));
	}

	set->urls[set->count++] = xstrdup(url);
}

static void
collect_urls(struct url_set *set)
{
	struct source	*srcs;
	size_t		 n;

	if (source_list(&srcs, &n) == 0) {
		size_t	i;

		for (i = 0; i < n; i++)
			url_set_add(set, srcs[i].original_url);
		source_list_free(srcs);
	}
}

int
swh_checker_run(void)
{
	struct url_set		set;
	struct swh_result	result;
	size_t			i;
	int			status, checked, skipped, failed;
	unsigned		check_count;
	time_t			checked_at, now;

	if (swh_init() == -1) {
		app_log(LOG_ERR, "curl_global_init failed");
		return (1);
	}

	memset(&set, 0, sizeof(set));
	collect_urls(&set);

	now = time(NULL);
	app_log(LOG_INFO, "checking %zu distinct origins", set.count);

	checked = skipped = failed = 0;

	for (i = 0; i < set.count; i++) {
		int	have_cache;

		have_cache = (swh_cache_get(set.urls[i], &status, &checked_at,
		    &check_count) == 0);
		if (have_cache &&
		    !check_backoff_due(checked_at, check_count, now)) {
			skipped++;
			continue;
		}

		if (swh_check_origin(set.urls[i],
		    app_cfg.swh_token[0] ? app_cfg.swh_token : NULL,
		    &result) == -1) {
			failed++;
			continue;
		}

		if (have_cache && status == result.status)
			check_count++;
		else
			check_count = 0;

		swh_cache_set(set.urls[i], result.status, now, check_count);
		checked++;

		if (result.rate_remaining >= 0 && result.rate_remaining <= 1) {
			app_log(LOG_INFO,
			    "rate limit nearly exhausted, stopping this run");
			break;
		}

		nanosleep(&(struct timespec){ .tv_nsec = 200000000 }, NULL);
	}

	app_log(LOG_INFO, "checked=%d skipped=%d failed=%d (of %zu)",
	    checked, skipped, failed, set.count);

	for (i = 0; i < set.count; i++)
		free(set.urls[i]);
	free(set.urls);

	swh_cleanup();

	return (0);
}
