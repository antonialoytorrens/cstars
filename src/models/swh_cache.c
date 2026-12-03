/*
 * cstars - Software Heritage check-result cache (SQLite swh_cache).
 * Shared by the web app and `cstars --swh-check`.
 */

#include <sys/types.h>

#include <string.h>
#include <time.h>

#include <sqlite3.h>

#include "app.h"
#include "db.h"
#include "models.h"

int
swh_cache_get(const char *original_url, int *status, time_t *checked_at,
    unsigned *check_count)
{
	sqlite3		*db;
	sqlite3_stmt	*st = NULL;
	int		 rc, found = -1;

	*status = SWH_STATUS_UNKNOWN;
	*checked_at = 0;
	if (check_count != NULL)
		*check_count = 0;

	if (original_url == NULL || (db = db_conn()) == NULL)
		return (-1);

	if (sqlite3_prepare_v2(db,
	    "SELECT status, checked_at, check_count FROM swh_cache"
	    " WHERE original_url = ?",
	    -1, &st, NULL) != SQLITE_OK)
		return (-1);

	sqlite3_bind_text(st, 1, original_url, -1, SQLITE_TRANSIENT);
	rc = sqlite3_step(st);
	if (rc == SQLITE_ROW) {
		*status = sqlite3_column_int(st, 0);
		*checked_at = (time_t)sqlite3_column_int64(st, 1);
		if (check_count != NULL)
			*check_count = (unsigned)sqlite3_column_int64(st, 2);
		found = 0;
	}

	sqlite3_finalize(st);
	return (found);
}

int
swh_cache_set(const char *original_url, int status, time_t checked_at,
    unsigned check_count)
{
	sqlite3		*db;
	sqlite3_stmt	*st = NULL;
	int		 rc;

	if (original_url == NULL || (db = db_conn()) == NULL)
		return (-1);

	if (sqlite3_prepare_v2(db,
	    "INSERT INTO swh_cache (original_url, status, checked_at, check_count)"
	    " VALUES (?, ?, ?, ?)"
	    " ON CONFLICT(original_url) DO UPDATE SET"
	    " status = excluded.status,"
	    " checked_at = excluded.checked_at,"
	    " check_count = excluded.check_count",
	    -1, &st, NULL) != SQLITE_OK)
		return (-1);

	sqlite3_bind_text(st, 1, original_url, -1, SQLITE_TRANSIENT);
	sqlite3_bind_int(st, 2, status);
	sqlite3_bind_int64(st, 3, (sqlite3_int64)checked_at);
	sqlite3_bind_int64(st, 4, (sqlite3_int64)check_count);

	rc = sqlite3_step(st);
	sqlite3_finalize(st);

	return (rc == SQLITE_DONE ? 0 : -1);
}
