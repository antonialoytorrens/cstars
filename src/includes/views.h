/* cstars - view layer: $VAR$ template engine standing in for res.render(). */

#ifndef CSTARS_VIEWS_H
#define CSTARS_VIEWS_H

#include "ecewo.h"

#include "app.h"
#include "helpers.h"
#include "wbuf.h"

/** templates_load. */
int		 templates_load(const ecewo_app_t *, const char *);
/** template_get. */
const char	*template_get(const char *, size_t *);

#define VIEW_MAX_RAW	8

struct raw_slot {
	char	*key;
	uint8_t	*val;
	size_t	 len;
};

struct view {
	struct wbuf	*body;
	char		*title;
	struct raw_slot	 raw[VIEW_MAX_RAW];
	size_t		 nraw;
};

struct view	*view_new(const char *);

#define view_set_lit(v, k, s)	view_set_raw(v, k, s, sizeof(s) - 1)

/** view_set. */
void	view_set(struct view *, const char *, const char *);
/** view_set_raw. */
void	view_set_raw(struct view *, const char *, const void *, size_t);
/** view_setf. */
void	view_setf(struct view *, const char *, const char *, ...)
	    __attribute__((format (printf, 3, 4)));
/** view_title. */
void	view_title(struct view *, const char *);

/** view_render. */
void	view_render(ecewo_request_t *, ecewo_response_t *, int, struct view *);
/** view_error. */
void	view_error(ecewo_request_t *, ecewo_response_t *, int, const char *);
/** view_redirect. */
void	view_redirect(ecewo_response_t *, const char *);

#endif /* !CSTARS_VIEWS_H */
