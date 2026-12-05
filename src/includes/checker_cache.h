/*
 * cstars - shared SQLite get/set for swh_cache / origin_cache tables.
 */

#ifndef CSTARS_CHECKER_CACHE_H
#define CSTARS_CHECKER_CACHE_H

#include <time.h>

/**
 * Read one cache row from @p table.
 * @return 0 if found, -1 if missing or on error.
 * On miss/error sets *@p status to @p unknown_status and *@p checked_at to 0.
 */
/** checker_cache_get. */
int	checker_cache_get(const char *table, int unknown_status,
	    const char *original_url, int *status, time_t *checked_at,
	    unsigned *check_count);

/** Upsert one cache row into @p table. @return 0 on success, -1 on error. */
int	checker_cache_set(const char *table, const char *original_url,
	    int status, time_t checked_at, unsigned check_count);

#endif /* !CSTARS_CHECKER_CACHE_H */
