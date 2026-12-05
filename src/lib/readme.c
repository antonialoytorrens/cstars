/*
 * cstars - cstars.md / cstars.sql rendering and import.
 * SQL dump matches stars' content schema (categories, sources,
 * source_categories, swh_cache; never users) for interchangeable backups.
 */

#include <sys/stat.h>
#include <sys/types.h>

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>

#include <sqlite3.h>

#include "app.h"
#include "db.h"
#include "helpers.h"
#include "models.h"
#include "readme.h"
#include "strutil.h"
#include "wbuf.h"
#include "xmalloc.h"

static int
cmp_source_url(const void *a, const void *b)
{
	const struct source	*sa = a, *sb = b;

	return (strcasecmp(sa->original_url, sb->original_url));
}

static void
append_source(struct wbuf *out, const struct source *s)
{
	char	 checked[32];
	int	 status;
	time_t	 checked_at;

	if (swh_cache_get(s->original_url, &status, &checked_at, NULL) == -1) {
		status = s->swh_status;
		checked_at = s->swh_checked_at;
	}

	wbuf_appendf(out, "- **[%s](%s)**", source_display_name(s),
	    s->original_url);

	if (s->description[0] != '\0')
		wbuf_appendf(out, " - %s", s->description);

	buf_lit(out, "\n  ");

	switch (status) {
	case SWH_STATUS_ARCHIVED:
		buf_lit(out, "✅ [Archived in Software Heritage](");
		swh_browse_url(out, s->original_url);
		buf_lit(out, ")");
		break;
	case SWH_STATUS_NOT_FOUND:
		fmt_date(checked_at, checked, sizeof(checked));
		wbuf_appendf(out,
		    "⚠️ Not found in Software Heritage as of %s", checked);
		break;
	default:
		buf_lit(out, "❔ Not checked yet");
	}

	buf_lit(out, "\n\n");
}

char *
readme_render(void)
{
	struct wbuf		 out;
	struct source		*srcs;
	struct category		*cats;
	size_t			 nsrc, ncat, i, j;
	time_t			 now;
	char			 stamp[64];

	wbuf_init(&out, 8192);

	buf_lit(&out, "# Awesome Mirrors\n\n");

	now = time(NULL);
	strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M UTC", gmtime(&now));
	wbuf_appendf(&out, "_Generated %s_\n\n", stamp);

	if (category_list(&cats, &ncat) == -1 ||
	    source_list(&srcs, &nsrc) == -1) {
		buf_lit(&out, "_(nothing to render)_\n");
		return (wbuf_stringify(&out, NULL));
	}

	qsort(cats, ncat, sizeof(*cats), category_cmp);
	qsort(srcs, nsrc, sizeof(*srcs), cmp_source_url);

	for (i = 0; i < ncat; i++) {
		int	any = 0;

		for (j = 0; j < nsrc; j++) {
			if (source_in_category(&srcs[j], cats[i].slug)) {
				any = 1;
				break;
			}
		}

		if (!any)
			continue;

		wbuf_appendf(&out, "## %s\n\n", cats[i].name);

		for (j = 0; j < nsrc; j++) {
			if (source_in_category(&srcs[j], cats[i].slug))
				append_source(&out, &srcs[j]);
		}
	}

	wbuf_appendf(&out, "_Sources: %zu_\n\n", nsrc);

	category_list_free(cats);
	source_list_free(srcs);

	return (wbuf_stringify(&out, NULL));
}

static void
sql_literal(struct wbuf *out, const char *value)
{
	const char	*p;

	if (value == NULL) {
		buf_lit(out, "NULL");
		return;
	}

	buf_lit(out, "'");
	for (p = value; *p != '\0'; p++) {
		if (*p == '\'')
			buf_lit(out, "''");
		else
			wbuf_append(out, p, 1);
	}
	buf_lit(out, "'");
}

static void
sql_emit_header(struct wbuf *out)
{
	time_t	now;
	char	stamp[64];

	now = time(NULL);
	strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M UTC", gmtime(&now));

	buf_lit(out, "-- stars content export (no users)\n");
	wbuf_appendf(out, "-- Generated %s\n", stamp);
	buf_lit(out, "PRAGMA foreign_keys = OFF;\n");
	buf_lit(out, "BEGIN;\n");
	buf_lit(out, "DELETE FROM source_categories;\n");
	buf_lit(out, "DELETE FROM swh_cache;\n");
	buf_lit(out, "DELETE FROM origin_cache;\n");
	buf_lit(out, "DELETE FROM sources;\n");
	buf_lit(out, "DELETE FROM categories;\n");
}

static void
sql_emit_categories(struct wbuf *out, struct category *cats, size_t ncat)
{
	size_t	i;

	if (cats == NULL)
		return;

	qsort(cats, ncat, sizeof(*cats), category_cmp);
	for (i = 0; i < ncat; i++) {
		buf_lit(out,
		    "INSERT INTO categories (slug, name, description, color) VALUES (");
		sql_literal(out, cats[i].slug);
		buf_lit(out, ", ");
		sql_literal(out, cats[i].name);
		buf_lit(out, ", ");
		sql_literal(out, cats[i].description);
		buf_lit(out, ", ");
		sql_literal(out, cats[i].color);
		buf_lit(out, ");\n");
	}
}

static void
sql_emit_source_categories(struct wbuf *out, const struct source *s)
{
	size_t	j;

	for (j = 0; j < (size_t)s->category_count; j++) {
		buf_lit(out,
		    "INSERT INTO source_categories "
		    "(source_slug, category_slug) VALUES (");
		sql_literal(out, s->slug);
		buf_lit(out, ", ");
		sql_literal(out, s->categories[j]);
		buf_lit(out, ");\n");
	}
}

static void
sql_emit_sources(struct wbuf *out, const struct source *srcs, size_t nsrc)
{
	size_t	i;

	if (srcs == NULL)
		return;

	for (i = 0; i < nsrc; i++) {
		buf_lit(out,
		    "INSERT INTO sources (slug, name, original_url, "
		    "description, notes, created_at, updated_at) VALUES (");
		sql_literal(out, srcs[i].slug);
		buf_lit(out, ", ");
		sql_literal(out, srcs[i].name);
		buf_lit(out, ", ");
		sql_literal(out, srcs[i].original_url);
		buf_lit(out, ", ");
		sql_literal(out, srcs[i].description);
		buf_lit(out, ", ");
		sql_literal(out, srcs[i].notes);
		wbuf_appendf(out, ", %lld, %lld);\n",
		    (long long)srcs[i].created_at,
		    (long long)srcs[i].updated_at);
		sql_emit_source_categories(out, &srcs[i]);
	}
}

static void
sql_emit_swh_cache(struct wbuf *out)
{
	sqlite3		*db;
	sqlite3_stmt	*st = NULL;

	if ((db = db_conn()) == NULL)
		return;
	if (sqlite3_prepare_v2(db,
	    "SELECT original_url, status, checked_at, check_count"
	    " FROM swh_cache ORDER BY original_url",
	    -1, &st, NULL) != SQLITE_OK)
		return;

	while (sqlite3_step(st) == SQLITE_ROW) {
		const unsigned char	*url = sqlite3_column_text(st, 0);
		int			 status = sqlite3_column_int(st, 1);
		long long		 checked_at =
		    sqlite3_column_int64(st, 2);
		unsigned		 check_count =
		    (unsigned)sqlite3_column_int64(st, 3);

		if (url == NULL)
			continue;
		buf_lit(out,
		    "INSERT INTO swh_cache (original_url, status, "
		    "checked_at, check_count) VALUES (");
		sql_literal(out, (const char *)url);
		wbuf_appendf(out, ", %d, %lld, %u);\n",
		    status, checked_at, check_count);
	}
	sqlite3_finalize(st);
}

static void
sql_emit_origin_cache(struct wbuf *out)
{
	sqlite3		*db;
	sqlite3_stmt	*st = NULL;

	if ((db = db_conn()) == NULL)
		return;
	if (sqlite3_prepare_v2(db,
	    "SELECT original_url, status, checked_at, check_count"
	    " FROM origin_cache ORDER BY original_url",
	    -1, &st, NULL) != SQLITE_OK)
		return;

	while (sqlite3_step(st) == SQLITE_ROW) {
		const unsigned char	*url = sqlite3_column_text(st, 0);
		int			 status = sqlite3_column_int(st, 1);
		long long		 checked_at =
		    sqlite3_column_int64(st, 2);
		unsigned		 check_count =
		    (unsigned)sqlite3_column_int64(st, 3);

		if (url == NULL)
			continue;
		buf_lit(out,
		    "INSERT INTO origin_cache (original_url, status, "
		    "checked_at, check_count) VALUES (");
		sql_literal(out, (const char *)url);
		wbuf_appendf(out, ", %d, %lld, %u);\n",
		    status, checked_at, check_count);
	}
	sqlite3_finalize(st);
}

char *
readme_render_sql(void)
{
	struct wbuf		 out;
	struct source		*srcs = NULL;
	struct category		*cats = NULL;
	size_t			 nsrc = 0, ncat = 0;

	wbuf_init(&out, 8192);
	sql_emit_header(&out);

	(void)category_list(&cats, &ncat);
	(void)source_list(&srcs, &nsrc);

	sql_emit_categories(&out, cats, ncat);
	sql_emit_sources(&out, srcs, nsrc);
	sql_emit_swh_cache(&out);
	sql_emit_origin_cache(&out);

	buf_lit(&out, "COMMIT;\n");
	buf_lit(&out, "PRAGMA foreign_keys = ON;\n");

	if (cats != NULL)
		category_list_free(cats);
	if (srcs != NULL)
		source_list_free(srcs);

	return (wbuf_stringify(&out, NULL));
}

int
readme_write_exports(const char *export_dir)
{
	char	 md_path[PATH_MAX_LEN];
	char	 sql_path[PATH_MAX_LEN];
	char	*md, *sql;
	int	 ret = 0;

	if (export_dir == NULL || export_dir[0] == '\0')
		export_dir = PUBLIC_DIR;

	if (mkdir(export_dir, 0755) == -1 && errno != EEXIST)
		return (-1);

	if (snprintf(md_path, sizeof(md_path), "%s/%s",
	    export_dir, EXPORT_MD_NAME) >= (int)sizeof(md_path))
		return (-1);
	if (snprintf(sql_path, sizeof(sql_path), "%s/%s",
	    export_dir, EXPORT_SQL_NAME) >= (int)sizeof(sql_path))
		return (-1);

	md = readme_render();
	sql = readme_render_sql();

	if (store_write(md_path, md, strlen(md)) == -1 ||
	    store_write(sql_path, sql, strlen(sql)) == -1)
		ret = -1;

	free(md);
	free(sql);
	return (ret);
}

int
readme_import_sql(const char *path)
{
	sqlite3		*db;
	struct wbuf	 buf;
	char		*errmsg = NULL;
	int		 rc;

	if (path == NULL || (db = db_conn()) == NULL)
		return (-1);

	wbuf_init(&buf, 8192);
	if (store_read(path, &buf) == -1) {
		wbuf_cleanup(&buf);
		return (-1);
	}

	/* Ensure NUL-terminated for sqlite3_exec. */
	wbuf_append(&buf, "", 1);

	rc = sqlite3_exec(db, (const char *)buf.data, NULL, NULL, &errmsg);
	wbuf_cleanup(&buf);

	if (rc != SQLITE_OK) {
		app_log(LOG_ERR, "import-sql: %s", errmsg ? errmsg : "?");
		sqlite3_free(errmsg);
		return (-1);
	}

	/* Re-seed uncategorized if a dump wiped it without reinserting. */
	(void)category_seed_defaults();
	return (0);
}
