/*
 * cstars - storage layer over SQLite.
 * Nothing here knows about HTTP. Single-threaded caller, so no locking.
 */

#ifndef CSTARS_MODELS_H
#define CSTARS_MODELS_H

#include <sys/types.h>
#include <time.h>

#include "app.h"
#include "wbuf.h"

/* ---------------------------------------------------------------- store */

int	store_valid_slug(const char *);
int	store_read(const char *, struct wbuf *);
int	store_write(const char *, const void *, size_t);

/* Lowercases, strips scheme/host punctuation into a safe slug. */
int	store_slugify_url(const char *, char *, size_t);

/* -------------------------------------------------------------- sources */

int	source_read(const char *slug, struct source *);
int	source_write(const struct source *);
int	source_delete(const char *slug);
int	source_list(struct source **, size_t *);
void	source_list_free(struct source *);
/* O(1) slug lookup from URL. -1 if absent. */
int	source_exists_for_url(const char *url, struct source *);
/* The owner's name override if set, else derived from original_url. */
const char *source_display_name(const struct source *);

int	source_has_category(const struct source *, const char *slug);
void	source_add_category(struct source *, const char *slug);
int	source_remove_category(struct source *, const char *slug);

/* slug == UNCATEGORIZED_SLUG matches sources with no category at all. */
int	source_in_category(const struct source *, const char *slug);
int	source_matches_query(const struct source *, const char *q);
int	source_matches_filter(const struct source *, const char *filter,
	    const char *q);

/* ------------------------------------------------------------ categories */

int	category_read(const char *slug, struct category *);
int	category_write(const struct category *);
/* CASCADE via FK unassigns sources; refuses UNCATEGORIZED_SLUG. */
int	category_delete(const char *slug);
int	category_list(struct category **, size_t *);
void	category_list_free(struct category *);
int	category_seed_defaults(void);
int	category_cmp(const void *, const void *);

/* ----------------------------------------------------------------- admin */

int	admin_exists(void);
int	admin_lookup(const char *name, struct admin *);
int	admin_create(const char *name, const char *password);
int	admin_verify(const char *name, const char *password, struct admin *);
int	admin_update_language(const char *name, const char *lang);
int	admin_update_name(const char *old_name, const char *new_name);
int	admin_update_password(const char *name, const char *password);

void	token_generate(char *, size_t);

/* --------------------------------------------------------------- swh_cache */

int	swh_cache_get(const char *original_url, int *status, time_t *checked_at,
	    unsigned *check_count);
int	swh_cache_set(const char *original_url, int status, time_t checked_at,
	    unsigned check_count);

/* ------------------------------------------------------------ origin_cache */

int	origin_cache_get(const char *original_url, int *status,
	    time_t *checked_at, unsigned *check_count);
int	origin_cache_set(const char *original_url, int status,
	    time_t checked_at, unsigned check_count);

#endif /* !CSTARS_MODELS_H */
