/*
 * cstars - translations via GNU gettext.
 * Catalogs: locale/<lang>/LC_MESSAGES/cstars.mo (from po/).
 */

#define _GNU_SOURCE

#include <sys/types.h>

#include <dirent.h>
#include <errno.h>
#include <libintl.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "app.h"
#include "helpers.h"
#include "i18n.h"
#include "strutil.h"
#include "wbuf.h"
#include "xmalloc.h"

#define I18N_DOMAIN		"cstars"
#define I18N_LOCALES_MAX	8
#define I18N_KEY_MAX		80

/* glibc: bump to invalidate gettext's cached LANGUAGE binding. */
extern int _nl_msg_cat_cntr;

struct i18n_locale {
	char	code[8];
};

static struct i18n_locale	locales[I18N_LOCALES_MAX];
static size_t			locale_count;
static const char		*locale_codes[I18N_LOCALES_MAX];
static char			locale_dir[PATH_MAX_LEN];

static const struct {
	const char	*code;
	const char	*name;
} native_names[] = {
	{ "en", "English" },
	{ "es", "Español" },
	{ "ca", "Català" },
};

static int
cmp_locale_code(const void *a, const void *b)
{
	const struct i18n_locale	*la = a, *lb = b;

	return (strcmp(la->code, lb->code));
}

static struct i18n_locale *
find_locale(const char *code)
{
	size_t	i;

	if (code == NULL)
		return (NULL);

	for (i = 0; i < locale_count; i++) {
		if (!strcmp(locales[i].code, code))
			return (&locales[i]);
	}
	return (NULL);
}

static const char *
lookup_gettext(const char *lang, const char *key)
{
	const char	*val;

	if (setenv("LANGUAGE", lang, 1) != 0)
		return (key);
	++_nl_msg_cat_cntr;
	val = dgettext(I18N_DOMAIN, key);
	return (val);
}

static void
i18n_resolve_dir(const char *dir)
{
	char	resolved[PATH_MAX_LEN];

	str_lcpy(locale_dir, dir, sizeof(locale_dir));
	if (realpath(dir, resolved) != NULL)
		str_lcpy(locale_dir, resolved, sizeof(locale_dir));
}

/*
 * LANGUAGE= is ignored while the process locale is C/POSIX.
 * Pick any installed non-C locale so catalog switching works;
 * the actual UI language is selected per call via LANGUAGE=.
 */
static void
i18n_setup_locale(void)
{
	static const char *candidates[] = {
		"en_US.UTF-8", "en_US.utf8",
		"C.UTF-8", "C.utf8",
		"ca_ES.UTF-8", "ca_ES.utf8",
		"es_ES.UTF-8", "es_ES.utf8",
		NULL
	};
	size_t	ci;

	for (ci = 0; candidates[ci] != NULL; ci++) {
		if (!strncmp(candidates[ci], "C", 1))
			continue;	/* LANGUAGE ignored for C */
		if (setlocale(LC_ALL, candidates[ci]) != NULL)
			break;
	}
	if (candidates[ci] == NULL)
		setlocale(LC_ALL, "");

	bindtextdomain(I18N_DOMAIN, locale_dir);
	bind_textdomain_codeset(I18N_DOMAIN, "UTF-8");
	textdomain(I18N_DOMAIN);
}

static int
i18n_try_add_locale(const char *name)
{
	char	mo[PATH_MAX_LEN];

	if (name[0] == '.')
		return (0);
	if (strlen(name) >= sizeof(locales[0].code))
		return (0);

	if (snprintf(mo, sizeof(mo), "%s/%s/LC_MESSAGES/%s.mo",
	    locale_dir, name, I18N_DOMAIN) >= (int)sizeof(mo))
		return (0);

	if (access(mo, R_OK) != 0)
		return (0);

	if (locale_count == I18N_LOCALES_MAX) {
		app_log(LOG_WARNING, "too many locales, skipping %s", name);
		return (0);
	}

	str_lcpy(locales[locale_count].code, name, sizeof(locales[0].code));
	locale_count++;
	return (1);
}

static int
i18n_scan_catalogs(void)
{
	DIR			*d;
	const struct dirent	*dp;

	if ((d = opendir(locale_dir)) == NULL) {
		app_log(LOG_ERR, "cannot open locale directory %s: %s",
		    locale_dir, strerror(errno));
		return (-1);
	}

	while ((dp = readdir(d)) != NULL)
		(void)i18n_try_add_locale(dp->d_name);
	closedir(d);

	qsort(locales, locale_count, sizeof(locales[0]), cmp_locale_code);

	if (locale_count == 0) {
		app_log(LOG_ERR, "no translation catalogs found");
		return (-1);
	}
	return (0);
}

int
i18n_load(const char *dir)
{
	locale_count = 0;
	i18n_resolve_dir(dir);
	i18n_setup_locale();
	return (i18n_scan_catalogs());
}

const char *
i18n_t(const char *lang, const char *key)
{
	const char	*val;

	if (key == NULL || key[0] == '\0')
		return ("");

	if (lang != NULL && find_locale(lang) != NULL) {
		val = lookup_gettext(lang, key);
		if (val != key)
			return (val);
	}
	if (lang == NULL || strcmp(lang, "en") != 0) {
		if (find_locale("en") != NULL) {
			val = lookup_gettext("en", key);
			if (val != key)
				return (val);
		}
	}
	return (key);
}

int
i18n_supported(const char *lang)
{
	return (find_locale(lang) != NULL);
}

const char *const *
i18n_locales(size_t *count)
{
	size_t	i;

	for (i = 0; i < locale_count; i++)
		locale_codes[i] = locales[i].code;

	if (count != NULL)
		*count = locale_count;

	return (locale_codes);
}

const char *
i18n_native_name(const char *code)
{
	size_t	i;

	for (i = 0; i < sizeof(native_names) / sizeof(native_names[0]); i++) {
		if (!strcmp(native_names[i].code, code))
			return (native_names[i].name);
	}
	return (code);
}

const char *
i18n_negotiate(const char *accept_language)
{
	static char	out[8];
	char		buf[256];
	char		*tags[16];
	char		*tag;
	int		n, i;

	if (accept_language == NULL || accept_language[0] == '\0')
		return (NULL);

	str_lcpy(buf, accept_language, sizeof(buf));
	n = str_split(buf, ",", tags, 16);

	for (i = 0; i < n; i++) {
		char	*semi, *dash;

		tag = tags[i];
		while (*tag == ' ')
			tag++;
		if ((semi = strchr(tag, ';')) != NULL)
			*semi = '\0';
		if ((dash = strchr(tag, '-')) != NULL)
			*dash = '\0';
		str_tolower(tag);

		if (i18n_supported(tag)) {
			str_lcpy(out, tag, sizeof(out));
			return (out);
		}
	}
	return (NULL);
}

/* Returns 1 if buf[*i..] starts with "[[". */
static int
i18n_marker_opens(const struct wbuf *buf, size_t i)
{
	return (i + 1 < buf->offset &&
	    buf->data[i] == '[' && buf->data[i + 1] == '[');
}

/*
 * Scan from after "[[" for "]]". On success *end is the index of the first
 * ']'; returns 1. Returns 0 if the marker is truncated.
 */
static int
i18n_find_marker_end(const struct wbuf *buf, size_t start, size_t *end)
{
	size_t	j = start;

	while (j + 1 < buf->offset &&
	    !(buf->data[j] == ']' && buf->data[j + 1] == ']'))
		j++;

	if (j + 1 >= buf->offset || buf->data[j] != ']' ||
	    buf->data[j + 1] != ']')
		return (0);

	*end = j;
	return (1);
}

/* Returns 1 if a [[key]] was expanded into out and *i advanced past it. */
static int
i18n_try_expand_marker(struct wbuf *out, const struct wbuf *buf, size_t *i,
    const char *lang)
{
	size_t		j, keylen;
	char		key[I18N_KEY_MAX];
	const char	*val;

	if (!i18n_marker_opens(buf, *i))
		return (0);

	if (!i18n_find_marker_end(buf, *i + 2, &j))
		return (0);

	keylen = j - (*i + 2);
	if (keylen >= sizeof(key))
		keylen = sizeof(key) - 1;
	memcpy(key, buf->data + *i + 2, keylen);
	key[keylen] = '\0';

	val = i18n_t(lang, key);
	html_escape(out, val, strlen(val));
	*i = j + 2;
	return (1);
}

void
i18n_translate(struct wbuf *buf, const char *lang)
{
	struct wbuf	out;
	size_t		i;
	int		owner_api;

	if (buf->offset == 0)
		return;

	owner_api = buf->owner_api;
	wbuf_init(&out, buf->offset);

	i = 0;
	while (i < buf->offset) {
		if (i18n_try_expand_marker(&out, buf, &i, lang))
			continue;
		wbuf_append(&out, buf->data + i, 1);
		i++;
	}

	wbuf_cleanup(buf);
	*buf = out;
	buf->owner_api = owner_api;
}
