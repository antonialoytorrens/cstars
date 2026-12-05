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
	size_t		 n, i;

	if (source_list(&srcs, &n) != 0)
		return;
	for (i = 0; i < n; i++)
		url_set_add(set, srcs[i].original_url);
	source_list_free(srcs);
}

static void
url_set_free(struct url_set *set)
{
	size_t	i;

	for (i = 0; i < set->count; i++)
		free(set->urls[i]);
	free(set->urls);
}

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
	collect_urls(&set);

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
