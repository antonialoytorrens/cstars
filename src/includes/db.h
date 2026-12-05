/*
 * cstars - process-wide SQLite connection.
 * Single-threaded caller; open once at startup / CLI entry.
 */

#ifndef CSTARS_DB_H
#define CSTARS_DB_H

#include <sqlite3.h>

/** db_close. */
void		db_close(void);
/** db_conn. */
sqlite3		*db_conn(void);

/** Ensure DATA_DIR exists and open+init the configured database. */
int		db_setup(void);

#endif /* !CSTARS_DB_H */
