/*
 * cstars - gettext translation catalogs.
 * Built .mo files under locale/<lang>/LC_MESSAGES/cstars.mo
 * (from po/ catalogs). Same load-once-at-startup model as templates.
 */

#ifndef CSTARS_I18N_H
#define CSTARS_I18N_H

#include <stddef.h>

#include "wbuf.h"

/** i18n_load. */
int		 i18n_load(const char *dir);

/** Falls back to "en", then to the bare key, so a missing translation is
 * visibly broken rather than silently blank. */
/** i18n_t. */
const char	*i18n_t(const char *lang, const char *key);
/** i18n_supported. */
int		 i18n_supported(const char *lang);

/** Sorted list of loaded locale codes, for building the <select>. */
const char	*const *i18n_locales(size_t *count);
/** i18n_native_name. */
const char	*i18n_native_name(const char *code);

/** First Accept-Language subtag that matches a loaded locale, else NULL. */
const char	*i18n_negotiate(const char *accept_language);

/** Rewrites every [[key]] marker in buf with i18n_t(lang, key), HTML-escaped. */
void		 i18n_translate(struct wbuf *buf, const char *lang);

#endif /* !CSTARS_I18N_H */
