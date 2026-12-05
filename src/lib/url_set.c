/*
 * cstars - growing set of unique URL strings (checker sweeps).
 */

#include <stdlib.h>
#include <string.h>

#include "models.h"
#include "url_set.h"
#include "xmalloc.h"

void
url_set_add(struct url_set *set, const char *url)
{
	size_t	i;

	for (i = 0; i < set->count; i++) {
		if (!strcmp(set->urls[i], url))
			return;
	}

	if (set->count == set->cap) {
		set->cap = set->cap ? set->cap * 2 : 256;
		set->urls = xrealloc(set->urls, set->cap * sizeof(*set->urls));
	}

	set->urls[set->count++] = xstrdup(url);
}

void
url_set_collect_sources(struct url_set *set)
{
	struct source	*srcs;
	size_t		 n, i;

	if (source_list(&srcs, &n) != 0)
		return;
	for (i = 0; i < n; i++)
		url_set_add(set, srcs[i].original_url);
	source_list_free(srcs);
}

void
url_set_free(struct url_set *set)
{
	size_t	i;

	for (i = 0; i < set->count; i++)
		free(set->urls[i]);
	free(set->urls);
	set->urls = NULL;
	set->count = 0;
	set->cap = 0;
}
