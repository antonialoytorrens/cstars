/*
 * cstars - HTML/URL escaping and date formatting.
 *
 * Kept separate from views.h, which pulls in ecewo: the model layer and the
 * checker binary use these and have no business linking the web framework.
 */

#ifndef CSTARS_HELPERS_H
#define CSTARS_HELPERS_H

#include <time.h>

#include "wbuf.h"

/** Append HTML-escaped @p s[0..len) into @p b. */
void	 html_escape(struct wbuf *, const char *, size_t);
/** Append percent-encoded @p s[0..len) into @p b. */
void	 url_encode(struct wbuf *, const char *, size_t);

/** Return a malloc'd HTML-escaped copy of @p s; caller frees. */
char	*html_escape_str(const char *);
/** Return a malloc'd URL-encoded copy of @p s; caller frees. */
char	*url_encode_str(const char *);

/** Format @p t as YYYY-MM-DD into @p buf. */
void	 fmt_date(time_t, char *, size_t);

/** Last non-empty path segment of a URL, as a display name. */
const char	*repo_display_name(const char *);
/** Skip a leading scheme://; returns @p url unchanged if none. */
const char	*url_host_path(const char *);
/** Append the Software Heritage browse-origin URL for a repo URL. */
void		 swh_browse_url(struct wbuf *, const char *);

/**
 * Same-origin only: "/x" is fine, "//evil.com/x" is protocol-relative and
 * would send the browser off-site right after a redirect.
 */
int		 url_is_safe_next(const char *);

#endif /* !CSTARS_HELPERS_H */
