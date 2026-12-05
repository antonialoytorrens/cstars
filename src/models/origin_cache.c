/*
 * cstars - upstream origin reachability cache (SQLite origin_cache).
 */

#include <sys/types.h>

#include <time.h>

#include "app.h"
#include "checker_cache.h"
#include "models.h"

int
origin_cache_get(const char *original_url, int *status, time_t *checked_at,
    unsigned *check_count)
{
	return (checker_cache_get("origin_cache", ORIGIN_STATUS_UNKNOWN,
	    original_url, status, checked_at, check_count));
}

int
origin_cache_set(const char *original_url, int status, time_t checked_at,
    unsigned check_count)
{
	return (checker_cache_set("origin_cache", original_url, status,
	    checked_at, check_count));
}
