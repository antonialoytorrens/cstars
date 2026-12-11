/*
 * cstars - growable byte buffer.
 *
 * Deliberately malloc-backed rather than built on ecewo's arena string
 * builder: the models and the checker binary also run with no request arena
 * to borrow from.
 */

#ifndef CSTARS_WBUF_H
#define CSTARS_WBUF_H

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

#if defined(__GNUC__)
#define WBUF_PRINTF(f, a)	__attribute__((format(__printf__, (f), (a))))
#else
#define WBUF_PRINTF(f, a)
#endif

/** Growable byte buffer. */
struct wbuf {
	/** Backing storage. */
	uint8_t		*data;
	/** Allocated capacity in bytes. */
	size_t		 length;
	/** Bytes currently in use. */
	size_t		 offset;
	/** Non-zero if allocated by wbuf_alloc(); free with wbuf_free(). */
	int		 owner_api;
};

/** wbuf_init. */
void		 wbuf_init(struct wbuf *, size_t);
/** Heap-allocate a wbuf; free with wbuf_free(). */
struct wbuf	*wbuf_alloc(size_t);
/** wbuf_append. */
void		 wbuf_append(struct wbuf *, const void *, size_t);
/** wbuf_appendv. */
void		 wbuf_appendv(struct wbuf *, const char *, va_list);
/** wbuf_appendf. */
void		 wbuf_appendf(struct wbuf *, const char *, ...) WBUF_PRINTF(2, 3);
/** wbuf_reset. */
void		 wbuf_reset(struct wbuf *);
/** wbuf_cleanup. */
void		 wbuf_cleanup(struct wbuf *);
/** wbuf_free. */
void		 wbuf_free(struct wbuf *);

/** wbuf_stringify. */
char		*wbuf_stringify(struct wbuf *, size_t *);

/** wbuf_replace_string. */
void		 wbuf_replace_string(struct wbuf *, const char *,
		    const void *, size_t);

#define buf_lit(b, s)	wbuf_append(b, s, sizeof(s) - 1)

#endif /* !CSTARS_WBUF_H */
