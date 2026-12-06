/*
 * cstars - compiled translation catalogs.
 *
 * Strings live in src/includes/locales, generated from po/ properties files.
 * No gettext and no system locales: every language is in the binary.
 * Unknown langs fall back to English; a key missing from English is fatal.
 */

#ifndef CSTARS_I18N_H
#define CSTARS_I18N_H

#include <stddef.h>

#include "wbuf.h"

/** Registers compiled catalogs. Always returns 0. */
int		 i18n_load(void);

/**
 * Looks up @p key in @p lang, then English. NULL or empty @p key returns "".
 * A key missing from English aborts.
 */
const char	*i18n_t(const char *lang, const char *key);

/** 1 if @p lang is a compiled catalog code. */
int		 i18n_supported(const char *lang);

/** Sorted list of compiled locale codes, for building the <select>. */
const char	*const *i18n_locales(size_t *count);

/** Native display name for @p code, or @p code itself if unknown. */
const char	*i18n_native_name(const char *code);

/** First Accept-Language subtag that matches a compiled locale, else NULL. */
const char	*i18n_negotiate(const char *accept_language);

/** Rewrites every [[key]] marker in buf with i18n_t(lang, key), HTML-escaped. */
void		 i18n_translate(struct wbuf *buf, const char *lang);

#endif /* !CSTARS_I18N_H */
