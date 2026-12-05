/*
 * cstars - curated sources (SQLite sources + source_categories).
 * SWH fields on struct source are filled from swh_cache by callers;
 * they are not persisted on the sources row.
 */

#include <sys/types.h>

#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <sqlite3.h>

#include "app.h"
#include "db.h"
#include "helpers.h"
#include "models.h"
#include "strutil.h"
#include "xmalloc.h"

static int
source_load_categories(sqlite3 *db, struct source *s)
{
	sqlite3_stmt	*st = NULL;
	int		 rc;

	s->category_count = 0;

	if (sqlite3_prepare_v2(db,
	    "SELECT category_slug FROM source_categories"
	    " WHERE source_slug = ? ORDER BY category_slug",
	    -1, &st, NULL) != SQLITE_OK)
		return (-1);

	sqlite3_bind_text(st, 1, s->slug, -1, SQLITE_TRANSIENT);

	while ((rc = sqlite3_step(st)) == SQLITE_ROW) {
		const unsigned char	*cat = sqlite3_column_text(st, 0);

		if (cat == NULL || cat[0] == '\0')
			continue;
		if (!strcmp((const char *)cat, UNCATEGORIZED_SLUG))
			continue;
		if (s->category_count == SOURCE_MAX_CATEGORIES)
			break;
		str_lcpy(s->categories[s->category_count],
		    (const char *)cat, NAME_MAX_LEN);
		s->category_count++;
	}

	sqlite3_finalize(st);
	return (rc == SQLITE_DONE ? 0 : -1);
}

static void
source_from_row(sqlite3_stmt *st, struct source *out)
{
	const unsigned char	*slug, *name, *url, *desc, *notes;

	memset(out, 0, sizeof(*out));

	slug = sqlite3_column_text(st, 0);
	name = sqlite3_column_text(st, 1);
	url = sqlite3_column_text(st, 2);
	desc = sqlite3_column_text(st, 3);
	notes = sqlite3_column_text(st, 4);

	if (slug != NULL)
		str_lcpy(out->slug, (const char *)slug, sizeof(out->slug));
	if (name != NULL)
		str_lcpy(out->name, (const char *)name, sizeof(out->name));
	if (url != NULL)
		str_lcpy(out->original_url, (const char *)url,
		    sizeof(out->original_url));
	if (desc != NULL)
		str_lcpy(out->description, (const char *)desc,
		    sizeof(out->description));
	if (notes != NULL)
		str_lcpy(out->notes, (const char *)notes, sizeof(out->notes));

	out->created_at = (time_t)sqlite3_column_int64(st, 5);
	out->updated_at = (time_t)sqlite3_column_int64(st, 6);
	out->swh_status = SWH_STATUS_UNKNOWN;
	out->swh_checked_at = 0;
}

static int
source_category_exists(sqlite3 *db, const char *cat)
{
	sqlite3_stmt	*chk = NULL;
	int		 rc;

	if (sqlite3_prepare_v2(db,
	    "SELECT 1 FROM categories WHERE slug = ?",
	    -1, &chk, NULL) != SQLITE_OK)
		return (-1);
	sqlite3_bind_text(chk, 1, cat, -1, SQLITE_TRANSIENT);
	rc = sqlite3_step(chk);
	sqlite3_finalize(chk);
	return (rc == SQLITE_ROW ? 1 : 0);
}

static int
source_insert_category(sqlite3 *db, const char *slug, const char *cat)
{
	sqlite3_stmt	*ins = NULL;
	int		 rc, exists;

	if (cat[0] == '\0' || !strcmp(cat, UNCATEGORIZED_SLUG))
		return (0);
	if (!store_valid_slug(cat))
		return (0);

	exists = source_category_exists(db, cat);
	if (exists < 0)
		return (-1);
	if (exists == 0)
		return (0);

	if (sqlite3_prepare_v2(db,
	    "INSERT OR IGNORE INTO source_categories"
	    " (source_slug, category_slug) VALUES (?, ?)",
	    -1, &ins, NULL) != SQLITE_OK)
		return (-1);
	sqlite3_bind_text(ins, 1, slug, -1, SQLITE_TRANSIENT);
	sqlite3_bind_text(ins, 2, cat, -1, SQLITE_TRANSIENT);
	rc = sqlite3_step(ins);
	sqlite3_finalize(ins);
	return (rc == SQLITE_DONE ? 0 : -1);
}

static int
source_set_categories(sqlite3 *db, const char *slug,
    const struct source *s)
{
	sqlite3_stmt	*st = NULL;
	int		 i, rc;

	if (sqlite3_prepare_v2(db,
	    "DELETE FROM source_categories WHERE source_slug = ?",
	    -1, &st, NULL) != SQLITE_OK)
		return (-1);
	sqlite3_bind_text(st, 1, slug, -1, SQLITE_TRANSIENT);
	rc = sqlite3_step(st);
	sqlite3_finalize(st);
	if (rc != SQLITE_DONE)
		return (-1);

	for (i = 0; i < s->category_count; i++) {
		if (source_insert_category(db, slug, s->categories[i]) == -1)
			return (-1);
	}

	return (0);
}

int
source_read(const char *slug, struct source *out)
{
	sqlite3		*db;
	sqlite3_stmt	*st = NULL;
	int		 rc, ret = -1;

	if (slug == NULL || (db = db_conn()) == NULL)
		return (-1);

	if (sqlite3_prepare_v2(db,
	    "SELECT slug, name, original_url, description, notes,"
	    " created_at, updated_at FROM sources WHERE slug = ?",
	    -1, &st, NULL) != SQLITE_OK)
		return (-1);

	sqlite3_bind_text(st, 1, slug, -1, SQLITE_TRANSIENT);
	rc = sqlite3_step(st);
	if (rc == SQLITE_ROW) {
		source_from_row(st, out);
		if (out->slug[0] != '\0' && out->original_url[0] != '\0' &&
		    source_load_categories(db, out) == 0)
			ret = 0;
	}

	sqlite3_finalize(st);
	return (ret);
}

static int
source_prepare_update(sqlite3 *db, const struct source *s, sqlite3_stmt **st)
{
	if (sqlite3_prepare_v2(db,
	    "UPDATE sources SET name = ?, original_url = ?,"
	    " description = ?, notes = ?, updated_at = ?"
	    " WHERE slug = ?",
	    -1, st, NULL) != SQLITE_OK)
		return (-1);

	sqlite3_bind_text(*st, 1, s->name, -1, SQLITE_TRANSIENT);
	sqlite3_bind_text(*st, 2, s->original_url, -1, SQLITE_TRANSIENT);
	sqlite3_bind_text(*st, 3, s->description, -1, SQLITE_TRANSIENT);
	sqlite3_bind_text(*st, 4, s->notes, -1, SQLITE_TRANSIENT);
	sqlite3_bind_int64(*st, 5, (sqlite3_int64)s->updated_at);
	sqlite3_bind_text(*st, 6, s->slug, -1, SQLITE_TRANSIENT);
	return (0);
}

static int
source_prepare_insert(sqlite3 *db, const struct source *s, sqlite3_stmt **st)
{
	if (sqlite3_prepare_v2(db,
	    "INSERT INTO sources"
	    " (slug, name, original_url, description, notes,"
	    "  created_at, updated_at)"
	    " VALUES (?, ?, ?, ?, ?, ?, ?)",
	    -1, st, NULL) != SQLITE_OK)
		return (-1);

	sqlite3_bind_text(*st, 1, s->slug, -1, SQLITE_TRANSIENT);
	sqlite3_bind_text(*st, 2, s->name, -1, SQLITE_TRANSIENT);
	sqlite3_bind_text(*st, 3, s->original_url, -1, SQLITE_TRANSIENT);
	sqlite3_bind_text(*st, 4, s->description, -1, SQLITE_TRANSIENT);
	sqlite3_bind_text(*st, 5, s->notes, -1, SQLITE_TRANSIENT);
	sqlite3_bind_int64(*st, 6, (sqlite3_int64)s->created_at);
	sqlite3_bind_int64(*st, 7, (sqlite3_int64)s->updated_at);
	return (0);
}

/* Prepare + step insert/update. Leaves *st NULL on success or after fail. */
static int
source_write_upsert(sqlite3 *db, const struct source *s, int exists,
    sqlite3_stmt **st)
{
	int	rc;

	if (exists) {
		if (source_prepare_update(db, s, st) == -1)
			return (-1);
	} else if (source_prepare_insert(db, s, st) == -1) {
		return (-1);
	}

	rc = sqlite3_step(*st);
	sqlite3_finalize(*st);
	*st = NULL;
	return (rc == SQLITE_DONE ? 0 : -1);
}

static int
source_write_commit_categories(sqlite3 *db, const struct source *s)
{
	if (source_set_categories(db, s->slug, s) == -1)
		return (-1);
	if (sqlite3_exec(db, "COMMIT", NULL, NULL, NULL) != SQLITE_OK)
		return (-1);
	return (0);
}

int
source_write(const struct source *s)
{
	sqlite3		*db;
	sqlite3_stmt	*st = NULL;
	struct source	 existing;
	int		 exists;

	if (s == NULL || s->slug[0] == '\0' || s->original_url[0] == '\0')
		return (-1);
	if ((db = db_conn()) == NULL)
		return (-1);

	exists = (source_read(s->slug, &existing) == 0);
	(void)existing;

	if (sqlite3_exec(db, "BEGIN", NULL, NULL, NULL) != SQLITE_OK)
		return (-1);

	if (source_write_upsert(db, s, exists, &st) == -1)
		goto fail;

	if (source_write_commit_categories(db, s) == -1)
		goto fail;

	return (0);

fail:
	if (st != NULL)
		sqlite3_finalize(st);
	sqlite3_exec(db, "ROLLBACK", NULL, NULL, NULL);
	return (-1);
}

int
source_delete(const char *slug)
{
	sqlite3		*db;
	sqlite3_stmt	*st = NULL;
	int		 rc;

	if (slug == NULL || (db = db_conn()) == NULL)
		return (-1);

	if (sqlite3_prepare_v2(db, "DELETE FROM sources WHERE slug = ?",
	    -1, &st, NULL) != SQLITE_OK)
		return (-1);

	sqlite3_bind_text(st, 1, slug, -1, SQLITE_TRANSIENT);
	rc = sqlite3_step(st);
	sqlite3_finalize(st);

	if (rc != SQLITE_DONE)
		return (-1);
	return (sqlite3_changes(db) > 0 ? 0 : -1);
}

static struct source *
source_list_grow(struct source *srcs, size_t n, size_t *cap)
{
	size_t		 ncap = *cap ? *cap * 2 : 8;
	struct source	*tmp = xcalloc(ncap, sizeof(*tmp));

	if (srcs != NULL) {
		memcpy(tmp, srcs, n * sizeof(*srcs));
		free(srcs);
	}
	*cap = ncap;
	return (tmp);
}

static int
source_list_append_row(sqlite3 *db, sqlite3_stmt *st, struct source **srcs,
    size_t *n, size_t *cap)
{
	if (*n == *cap)
		*srcs = source_list_grow(*srcs, *n, cap);

	source_from_row(st, &(*srcs)[*n]);
	if ((*srcs)[*n].slug[0] == '\0' ||
	    (*srcs)[*n].original_url[0] == '\0')
		return (0);
	if (source_load_categories(db, &(*srcs)[*n]) == -1)
		return (0);
	(*n)++;
	return (1);
}

int
source_list(struct source **out, size_t *count)
{
	sqlite3		*db;
	sqlite3_stmt	*st = NULL;
	struct source	*srcs = NULL;
	size_t		 n = 0, cap = 0;

	*out = NULL;
	*count = 0;

	if ((db = db_conn()) == NULL)
		return (-1);

	if (sqlite3_prepare_v2(db,
	    "SELECT slug, name, original_url, description, notes,"
	    " created_at, updated_at FROM sources"
	    " ORDER BY original_url COLLATE NOCASE",
	    -1, &st, NULL) != SQLITE_OK)
		return (-1);

	while (sqlite3_step(st) == SQLITE_ROW)
		(void)source_list_append_row(db, st, &srcs, &n, &cap);

	sqlite3_finalize(st);

	if (srcs == NULL)
		srcs = xcalloc(1, sizeof(*srcs));

	*out = srcs;
	*count = n;
	return (0);
}

void
source_list_free(struct source *srcs)
{
	free(srcs);
}

static int
source_exists_by_slugified_url(const char *url, struct source *out)
{
	struct source	s;
	char		slug[NAME_MAX_LEN];

	if (store_slugify_url(url, slug, sizeof(slug)) != 0)
		return (-1);
	if (source_read(slug, &s) != 0)
		return (-1);
	if (strcmp(s.original_url, url) != 0)
		return (-1);
	if (out != NULL)
		*out = s;
	return (0);
}

static int
source_exists_by_exact_url(const char *url, struct source *out)
{
	sqlite3		*db;
	sqlite3_stmt	*st = NULL;
	struct source	 s;
	int		 rc, ret = -1;

	if ((db = db_conn()) == NULL)
		return (-1);

	if (sqlite3_prepare_v2(db,
	    "SELECT slug FROM sources WHERE original_url = ?",
	    -1, &st, NULL) != SQLITE_OK)
		return (-1);

	sqlite3_bind_text(st, 1, url, -1, SQLITE_TRANSIENT);
	rc = sqlite3_step(st);
	if (rc == SQLITE_ROW) {
		const unsigned char	*rowslug = sqlite3_column_text(st, 0);

		if (rowslug != NULL)
			ret = source_read((const char *)rowslug, out ? out : &s);
	}
	sqlite3_finalize(st);
	return (ret);
}

int
source_exists_for_url(const char *url, struct source *out)
{
	if (url == NULL)
		return (-1);

	if (source_exists_by_slugified_url(url, out) == 0)
		return (0);

	return (source_exists_by_exact_url(url, out));
}

const char *
source_display_name(const struct source *s)
{
	return (s->name[0] != '\0' ? s->name : repo_display_name(s->original_url));
}

int
source_has_category(const struct source *s, const char *slug)
{
	int	i;

	for (i = 0; i < s->category_count; i++) {
		if (!strcmp(s->categories[i], slug))
			return (1);
	}
	return (0);
}

void
source_add_category(struct source *s, const char *slug)
{
	if (!strcmp(slug, UNCATEGORIZED_SLUG))
		return;
	if (source_has_category(s, slug))
		return;
	if (s->category_count == SOURCE_MAX_CATEGORIES)
		return;

	str_lcpy(s->categories[s->category_count], slug, NAME_MAX_LEN);
	s->category_count++;
}

int
source_remove_category(struct source *s, const char *slug)
{
	int	i;

	for (i = 0; i < s->category_count; i++) {
		if (!strcmp(s->categories[i], slug)) {
			for (; i < s->category_count - 1; i++) {
				str_lcpy(s->categories[i],
				    s->categories[i + 1], NAME_MAX_LEN);
			}
			s->category_count--;
			return (1);
		}
	}
	return (0);
}

int
source_in_category(const struct source *s, const char *slug)
{
	if (!strcmp(slug, UNCATEGORIZED_SLUG))
		return (s->category_count == 0);
	return (source_has_category(s, slug));
}

int
source_matches_query(const struct source *s, const char *q)
{
	const char	*name = source_display_name(s);

	return (str_casestr(s->original_url, q) != NULL ||
	    str_casestr(name, q) != NULL ||
	    str_casestr(s->description, q) != NULL ||
	    str_casestr(s->notes, q) != NULL);
}

int
source_matches_filter(const struct source *s, const char *filter,
    const char *q)
{
	if (filter[0] != '\0' && !source_in_category(s, filter))
		return (0);
	if (q[0] != '\0' && !source_matches_query(s, q))
		return (0);
	return (1);
}
