/*
 * cstars - Software Heritage check-result cache (SQLite swh_cache).
 * Shared by the web app and `cstars --swh-check`.
 */

#include <sys/types.h>

#include <time.h>

#include "app.h"
#include "checker_cache.h"
#include "models.h"

int
swh_cache_get(const char *original_url, int *status, time_t *checked_at,
    unsigned *check_count)
{
	return (checker_cache_get("swh_cache", SWH_STATUS_UNKNOWN,
	    original_url, status, checked_at, check_count));
}

int
swh_cache_set(const char *original_url, int status, time_t checked_at,
    unsigned check_count)
{
	return (checker_cache_set("swh_cache", original_url, status,
	    checked_at, check_count));
}
