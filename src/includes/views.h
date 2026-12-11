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

/** Unescaped substitution slot for a template variable. */
struct raw_slot {
	/** Template key without $ delimiters. */
	char	*key;
	/** Raw bytes to inject. */
	uint8_t	*val;
	/** Length of val. */
	size_t	 len;
};

/** In-progress page render before view_render(). */
struct view {
	/** Growing HTML body buffer. */
	struct wbuf	*body;
	/** Document title; may be NULL. */
	char		*title;
	/** Raw (unescaped) substitutions. */
	struct raw_slot	 raw[VIEW_MAX_RAW];
	/** Number of used raw slots. */
	size_t		 nraw;
};

/** Allocate a view seeded from template @p name. */
struct view	*view_new(const char *);

#define view_set_lit(v, k, s)	view_set_raw(v, k, s, sizeof(s) - 1)

/** view_set. */
void	view_set(struct view *, const char *, const char *);
/** view_set_raw. */
void	view_set_raw(struct view *, const char *, const void *, size_t);
#if defined(__GNUC__)
#define VIEW_PRINTF(f, a)	__attribute__((format(__printf__, (f), (a))))
#else
#define VIEW_PRINTF(f, a)
#endif

/** view_setf. */
void	view_setf(struct view *, const char *, const char *, ...)
	    VIEW_PRINTF(3, 4);
/** view_title. */
void	view_title(struct view *, const char *);

/** view_render. */
void	view_render(ecewo_request_t *, ecewo_response_t *, int, struct view *);
/** view_error. */
void	view_error(ecewo_request_t *, ecewo_response_t *, int, const char *);
/** view_redirect. */
void	view_redirect(ecewo_response_t *, const char *);

#endif /* !CSTARS_VIEWS_H */
