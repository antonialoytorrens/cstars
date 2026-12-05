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

/** ---------------------------------------------------------------- store */

/** store_valid_slug. */
int	store_valid_slug(const char *);
/** store_read. */
int	store_read(const char *, struct wbuf *);
/** store_write. */
int	store_write(const char *, const void *, size_t);

/** Lowercases, strips scheme/host punctuation into a safe slug. */
int	store_slugify_url(const char *, char *, size_t);

/** -------------------------------------------------------------- sources */

/** source_read. */
int	source_read(const char *slug, struct source *);
/** source_write. */
int	source_write(const struct source *);
/** source_delete. */
int	source_delete(const char *slug);
/** source_list. */
int	source_list(struct source **, size_t *);
/** source_list_free. */
void	source_list_free(struct source *);
/** O(1) slug lookup from URL. -1 if absent. */
int	source_exists_for_url(const char *url, struct source *);
/** The owner's name override if set, else derived from original_url. */
const char *source_display_name(const struct source *);

/** source_has_category. */
int	source_has_category(const struct source *, const char *slug);
/** source_add_category. */
void	source_add_category(struct source *, const char *slug);
/** source_remove_category. */
int	source_remove_category(struct source *, const char *slug);

/** slug == UNCATEGORIZED_SLUG matches sources with no category at all. */
int	source_in_category(const struct source *, const char *slug);
/** source_matches_query. */
int	source_matches_query(const struct source *, const char *q);
/** source_matches_filter. */
int	source_matches_filter(const struct source *, const char *filter,
	    const char *q);

/** ------------------------------------------------------------ categories */

/** category_read. */
int	category_read(const char *slug, struct category *);
/** category_write. */
int	category_write(const struct category *);
/** CASCADE via FK unassigns sources; refuses UNCATEGORIZED_SLUG. */
int	category_delete(const char *slug);
/** category_list. */
int	category_list(struct category **, size_t *);
/** category_list_free. */
void	category_list_free(struct category *);
/** category_seed_defaults. */
int	category_seed_defaults(void);
/** category_cmp. */
int	category_cmp(const void *, const void *);

/** ----------------------------------------------------------------- admin */

/** admin_exists. */
int	admin_exists(void);
/** admin_lookup. */
int	admin_lookup(const char *name, struct admin *);
/** admin_create. */
int	admin_create(const char *name, const char *password);
/** admin_verify. */
int	admin_verify(const char *name, const char *password, struct admin *);
/** admin_update_language. */
int	admin_update_language(const char *name, const char *lang);
/** admin_update_name. */
int	admin_update_name(const char *old_name, const char *new_name);
/** admin_update_password. */
int	admin_update_password(const char *name, const char *password);

/** token_generate. */
void	token_generate(char *, size_t);

/** --------------------------------------------------------------- swh_cache */

/** swh_cache_get. */
int	swh_cache_get(const char *original_url, int *status, time_t *checked_at,
	    unsigned *check_count);
/** swh_cache_set. */
int	swh_cache_set(const char *original_url, int status, time_t checked_at,
	    unsigned check_count);

/** ------------------------------------------------------------ origin_cache */

/** origin_cache_get. */
int	origin_cache_get(const char *original_url, int *status,
	    time_t *checked_at, unsigned *check_count);
/** origin_cache_set. */
int	origin_cache_set(const char *original_url, int status,
	    time_t checked_at, unsigned check_count);

#endif /* !CSTARS_MODELS_H */
