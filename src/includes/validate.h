/* cstars - input validation for form fields. */

#ifndef CSTARS_VALIDATE_H
#define CSTARS_VALIDATE_H

#include <stddef.h>

int	v_url(const char *);
int	v_slug(const char *);
int	v_text(const char *, size_t maxlen);
int	v_category_name(const char *);
int	v_admin_name(const char *);
/* "#rrggbb", case-insensitive hex. */
int	v_color(const char *);

#endif /* !CSTARS_VALIDATE_H */
