/*
 * cstars - SQLite helpers (WAL, foreign keys, schema init).
 */

#include <sys/stat.h>
#include <sys/types.h>

#include <errno.h>
#include <stdio.h>
#include <string.h>

#include <sqlite3.h>

#include "app.h"
#include "db.h"
#include "strutil.h"
#include "xmalloc.h"

static sqlite3	*g_db;

/* Embedded copy of src/schema.sql (canonical file kept in sync). */
static const char schema_sql[] =
    "CREATE TABLE IF NOT EXISTS users (\n"
    "    username TEXT PRIMARY KEY,\n"
    "    password_hash TEXT NOT NULL,\n"
    "    created_at INTEGER NOT NULL,\n"
    "    language TEXT NOT NULL DEFAULT 'en'\n"
    ");\n"
    "CREATE TABLE IF NOT EXISTS categories (\n"
    "    slug TEXT PRIMARY KEY,\n"
    "    name TEXT NOT NULL,\n"
    "    description TEXT NOT NULL DEFAULT '',\n"
    "    color TEXT NOT NULL DEFAULT ''\n"
    ");\n"
    "CREATE TABLE IF NOT EXISTS sources (\n"
    "    slug TEXT PRIMARY KEY,\n"
    "    name TEXT NOT NULL DEFAULT '',\n"
    "    original_url TEXT NOT NULL UNIQUE,\n"
    "    description TEXT NOT NULL DEFAULT '',\n"
    "    notes TEXT NOT NULL DEFAULT '',\n"
    "    created_at INTEGER NOT NULL,\n"
    "    updated_at INTEGER NOT NULL\n"
    ");\n"
    "CREATE TABLE IF NOT EXISTS source_categories (\n"
    "    source_slug TEXT NOT NULL,\n"
    "    category_slug TEXT NOT NULL,\n"
    "    PRIMARY KEY (source_slug, category_slug),\n"
    "    FOREIGN KEY (source_slug) REFERENCES sources(slug) ON DELETE CASCADE,\n"
    "    FOREIGN KEY (category_slug) REFERENCES categories(slug) ON DELETE CASCADE\n"
    ");\n"
    "CREATE TABLE IF NOT EXISTS swh_cache (\n"
    "    original_url TEXT PRIMARY KEY,\n"
    "    status INTEGER NOT NULL DEFAULT 0,\n"
    "    checked_at INTEGER NOT NULL DEFAULT 0,\n"
    "    check_count INTEGER NOT NULL DEFAULT 0\n"
    ");\n"
    "CREATE TABLE IF NOT EXISTS origin_cache (\n"
    "    original_url TEXT PRIMARY KEY,\n"
    "    status INTEGER NOT NULL DEFAULT 0,\n"
    "    checked_at INTEGER NOT NULL DEFAULT 0,\n"
    "    check_count INTEGER NOT NULL DEFAULT 0\n"
    ");\n"
    "CREATE INDEX IF NOT EXISTS idx_sources_url ON sources(original_url);\n"
    "CREATE INDEX IF NOT EXISTS idx_sc_category ON source_categories(category_slug);\n";

static int
mkdir_p(const char *path)
{
	if (mkdir(path, 0750) == -1 && errno != EEXIST)
		return (-1);
	return (0);
}

static int
db_exec_pragma(const char *sql, const char *label)
{
	char	*errmsg = NULL;

	if (sqlite3_exec(g_db, sql, NULL, NULL, &errmsg) != SQLITE_OK) {
		app_log(LOG_ERR, "%s: %s", label, errmsg ? errmsg : "?");
		sqlite3_free(errmsg);
		db_close();
		return (-1);
	}
	return (0);
}

static int
db_apply_pragmas(void)
{
	if (db_exec_pragma("PRAGMA foreign_keys = ON;",
	    "PRAGMA foreign_keys") == -1)
		return (-1);
	if (db_exec_pragma("PRAGMA journal_mode = WAL;",
	    "PRAGMA journal_mode") == -1)
		return (-1);
	/* NORMAL is the usual companion to WAL (less fsync, still safe). */
	if (db_exec_pragma("PRAGMA synchronous = NORMAL;",
	    "PRAGMA synchronous") == -1)
		return (-1);
	/* Wait on lock instead of failing immediately (serve + swh-check). */
	if (db_exec_pragma("PRAGMA busy_timeout = 5000;",
	    "PRAGMA busy_timeout") == -1)
		return (-1);
	return (0);
}

static int
db_open(const char *path)
{
	int	rc;

	if (g_db != NULL)
		return (0);

	if (path == NULL || path[0] == '\0')
		path = DEFAULT_DATABASE;

	rc = sqlite3_open(path, &g_db);
	if (rc != SQLITE_OK) {
		app_log(LOG_ERR, "sqlite3_open(%s): %s", path,
		    g_db ? sqlite3_errmsg(g_db) : sqlite3_errstr(rc));
		if (g_db != NULL) {
			sqlite3_close(g_db);
			g_db = NULL;
		}
		return (-1);
	}

	return (db_apply_pragmas());
}

void
db_close(void)
{
	if (g_db == NULL)
		return;
	sqlite3_close(g_db);
	g_db = NULL;
}

sqlite3 *
db_conn(void)
{
	return (g_db);
}

static int
db_init_schema(void)
{
	char	*errmsg = NULL;
	int	 rc;

	if (g_db == NULL)
		return (-1);

	rc = sqlite3_exec(g_db, schema_sql, NULL, NULL, &errmsg);
	if (rc != SQLITE_OK) {
		app_log(LOG_ERR, "schema: %s", errmsg ? errmsg : "?");
		sqlite3_free(errmsg);
		return (-1);
	}

	rc = sqlite3_exec(g_db,
	    "INSERT OR IGNORE INTO categories"
	    " (slug, name, description, color) VALUES"
	    " ('uncategorized', 'Uncategorized',"
	    "  'Sources without a category', '');",
	    NULL, NULL, &errmsg);
	if (rc != SQLITE_OK) {
		app_log(LOG_ERR, "seed uncategorized: %s",
		    errmsg ? errmsg : "?");
		sqlite3_free(errmsg);
		return (-1);
	}

	return (0);
}

int
db_setup(void)
{
	const char	*path;

	if (mkdir_p(DATA_DIR) == -1) {
		app_log(LOG_ERR, "mkdir %s: %s", DATA_DIR, strerror(errno));
		return (-1);
	}
	if (mkdir_p(BODY_TMP_DIR) == -1) {
		app_log(LOG_ERR, "mkdir %s: %s", BODY_TMP_DIR,
		    strerror(errno));
		return (-1);
	}

	path = app_cfg.database[0] != '\0' ? app_cfg.database : DEFAULT_DATABASE;
	if (db_open(path) == -1)
		return (-1);
	if (db_init_schema() == -1) {
		db_close();
		return (-1);
	}
	return (0);
}
