/*
 * cstars - categories (SQLite).
 * "uncategorized" is seeded at schema init, sorted first, never assigned
 * to a source, and cannot be deleted.
 */

#include <sys/types.h>

#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include <sqlite3.h>

#include "app.h"
#include "db.h"
#include "models.h"
#include "strutil.h"
#include "validate.h"
#include "xmalloc.h"

static void
category_from_row(sqlite3_stmt *st, struct category *out)
{
	const unsigned char	*slug, *name, *desc, *color;

	memset(out, 0, sizeof(*out));

	slug = sqlite3_column_text(st, 0);
	name = sqlite3_column_text(st, 1);
	desc = sqlite3_column_text(st, 2);
	color = sqlite3_column_text(st, 3);

	if (slug != NULL)
		str_lcpy(out->slug, (const char *)slug, sizeof(out->slug));
	if (name != NULL)
		str_lcpy(out->name, (const char *)name, sizeof(out->name));
	if (desc != NULL)
		str_lcpy(out->description, (const char *)desc,
		    sizeof(out->description));
	if (color != NULL)
		str_lcpy(out->color, (const char *)color, sizeof(out->color));

	if (!v_color(out->color)) {
		if (!strcmp(out->slug, UNCATEGORIZED_SLUG))
			out->color[0] = '\0';
		else
			str_lcpy(out->color, CATEGORY_DEFAULT_COLOR,
			    sizeof(out->color));
	}
}

int
category_read(const char *slug, struct category *out)
{
	sqlite3		*db;
	sqlite3_stmt	*st = NULL;
	int		 rc, ret = -1;

	if (slug == NULL || (db = db_conn()) == NULL)
		return (-1);

	if (sqlite3_prepare_v2(db,
	    "SELECT slug, name, description, color FROM categories"
	    " WHERE slug = ?",
	    -1, &st, NULL) != SQLITE_OK)
		return (-1);

	sqlite3_bind_text(st, 1, slug, -1, SQLITE_TRANSIENT);
	rc = sqlite3_step(st);
	if (rc == SQLITE_ROW) {
		category_from_row(st, out);
		ret = (out->slug[0] == '\0' ? -1 : 0);
	}

	sqlite3_finalize(st);
	return (ret);
}

int
category_write(const struct category *c)
{
	sqlite3		*db;
	sqlite3_stmt	*st = NULL;
	const char	*color;
	int		 rc;

	if (c == NULL || c->slug[0] == '\0' || (db = db_conn()) == NULL)
		return (-1);

	color = c->color;
	if (color[0] != '\0' && !v_color(color))
		color = CATEGORY_DEFAULT_COLOR;
	if (!strcmp(c->slug, UNCATEGORIZED_SLUG))
		color = "";

	if (sqlite3_prepare_v2(db,
	    "INSERT INTO categories (slug, name, description, color)"
	    " VALUES (?, ?, ?, ?)"
	    " ON CONFLICT(slug) DO UPDATE SET"
	    " name = excluded.name,"
	    " description = excluded.description,"
	    " color = excluded.color",
	    -1, &st, NULL) != SQLITE_OK)
		return (-1);

	sqlite3_bind_text(st, 1, c->slug, -1, SQLITE_TRANSIENT);
	sqlite3_bind_text(st, 2, c->name, -1, SQLITE_TRANSIENT);
	sqlite3_bind_text(st, 3, c->description, -1, SQLITE_TRANSIENT);
	sqlite3_bind_text(st, 4, color, -1, SQLITE_TRANSIENT);

	rc = sqlite3_step(st);
	sqlite3_finalize(st);

	return (rc == SQLITE_DONE ? 0 : -1);
}

int
category_delete(const char *slug)
{
	sqlite3		*db;
	sqlite3_stmt	*st = NULL;
	int		 rc;

	if (slug == NULL || !strcmp(slug, UNCATEGORIZED_SLUG))
		return (-1);
	if ((db = db_conn()) == NULL)
		return (-1);

	/* CASCADE removes source_categories rows. */
	if (sqlite3_prepare_v2(db, "DELETE FROM categories WHERE slug = ?",
	    -1, &st, NULL) != SQLITE_OK)
		return (-1);

	sqlite3_bind_text(st, 1, slug, -1, SQLITE_TRANSIENT);
	rc = sqlite3_step(st);
	sqlite3_finalize(st);

	if (rc != SQLITE_DONE)
		return (-1);
	return (sqlite3_changes(db) > 0 ? 0 : -1);
}

int
category_list(struct category **out, size_t *count)
{
	sqlite3		*db;
	sqlite3_stmt	*st = NULL;
	struct category	*cats = NULL;
	size_t		 n = 0, cap = 0;

	*out = NULL;
	*count = 0;

	if ((db = db_conn()) == NULL)
		return (-1);

	if (sqlite3_prepare_v2(db,
	    "SELECT slug, name, description, color FROM categories",
	    -1, &st, NULL) != SQLITE_OK)
		return (-1);

	while (sqlite3_step(st) == SQLITE_ROW) {
		if (n == cap) {
			size_t		 ncap = cap ? cap * 2 : 8;
			struct category	*tmp = xcalloc(ncap, sizeof(*tmp));

			if (cats != NULL) {
				memcpy(tmp, cats, n * sizeof(*cats));
				free(cats);
			}
			cats = tmp;
			cap = ncap;
		}
		category_from_row(st, &cats[n]);
		if (cats[n].slug[0] != '\0')
			n++;
	}

	sqlite3_finalize(st);

	if (cats == NULL)
		cats = xcalloc(1, sizeof(*cats));

	if (n > 1)
		qsort(cats, n, sizeof(*cats), category_cmp);

	*out = cats;
	*count = n;
	return (0);
}

void
category_list_free(struct category *cats)
{
	free(cats);
}

int
category_cmp(const void *a, const void *b)
{
	const struct category	*ca = a, *cb = b;
	int			 a_sys, b_sys;

	a_sys = !strcmp(ca->slug, UNCATEGORIZED_SLUG);
	b_sys = !strcmp(cb->slug, UNCATEGORIZED_SLUG);
	if (a_sys != b_sys)
		return (a_sys ? -1 : 1);

	return (strcasecmp(ca->name, cb->name));
}

int
category_seed_defaults(void)
{
	/* Seeded in db_init_schema(); keep API for callers. */
	struct category	c;

	if (category_read(UNCATEGORIZED_SLUG, &c) == 0)
		return (0);

	memset(&c, 0, sizeof(c));
	str_lcpy(c.slug, UNCATEGORIZED_SLUG, sizeof(c.slug));
	str_lcpy(c.name, "Uncategorized", sizeof(c.name));
	str_lcpy(c.description, "Sources without a category",
	    sizeof(c.description));

	return (category_write(&c));
}
