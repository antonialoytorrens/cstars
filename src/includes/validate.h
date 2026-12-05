/* cstars - input validation for form fields. */

#ifndef CSTARS_VALIDATE_H
#define CSTARS_VALIDATE_H

#include <stddef.h>

/** v_url. */
int	v_url(const char *);
/** v_slug. */
int	v_slug(const char *);
/** v_text. */
int	v_text(const char *, size_t maxlen);
/** v_category_name. */
int	v_category_name(const char *);
/** v_admin_name. */
int	v_admin_name(const char *);
/** "#rrggbb", case-insensitive hex. */
int	v_color(const char *);

#endif /* !CSTARS_VALIDATE_H */
