/*
 * cstars - growing set of unique URL strings (checker sweeps).
 */

#ifndef CSTARS_URL_SET_H
#define CSTARS_URL_SET_H

#include <stddef.h>

/** Growing set of unique URL strings. */
struct url_set {
	char	**urls;
	size_t	  count;
	size_t	  cap;
};

/** Append @p url if not already present. */
void	url_set_add(struct url_set *, const char *url);

/** Load every source original_url into @p set (no-op on list failure). */
void	url_set_collect_sources(struct url_set *);

/** Free URL strings and the backing array; leaves @p set zeroed. */
void	url_set_free(struct url_set *);

#endif /* !CSTARS_URL_SET_H */
