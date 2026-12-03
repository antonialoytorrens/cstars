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

int
i18n_load(const char *dir)
{
	DIR		*d;
	struct dirent	*dp;
	char		 mo[PATH_MAX_LEN];

	locale_count = 0;
	str_lcpy(locale_dir, dir, sizeof(locale_dir));

	{
		char	abs[PATH_MAX_LEN];

		if (realpath(dir, abs) != NULL)
			str_lcpy(locale_dir, abs, sizeof(locale_dir));
	}

	/*
	 * LANGUAGE= is ignored while the process locale is C/POSIX.
	 * Pick any installed non-C locale so catalog switching works;
	 * the actual UI language is selected per call via LANGUAGE=.
	 */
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
	}
	bindtextdomain(I18N_DOMAIN, locale_dir);
	bind_textdomain_codeset(I18N_DOMAIN, "UTF-8");
	textdomain(I18N_DOMAIN);

	if ((d = opendir(locale_dir)) == NULL) {
		app_log(LOG_ERR, "cannot open locale directory %s: %s",
		    locale_dir, strerror(errno));
		return (-1);
	}

	while ((dp = readdir(d)) != NULL) {
		if (dp->d_name[0] == '.')
			continue;
		if (strlen(dp->d_name) >= sizeof(locales[0].code))
			continue;

		if (snprintf(mo, sizeof(mo),
		    "%s/%s/LC_MESSAGES/%s.mo", locale_dir, dp->d_name,
		    I18N_DOMAIN) >= (int)sizeof(mo))
			continue;

		if (access(mo, R_OK) != 0)
			continue;

		if (locale_count == I18N_LOCALES_MAX) {
			app_log(LOG_WARNING, "too many locales, skipping %s",
			    dp->d_name);
			continue;
		}

		str_lcpy(locales[locale_count].code, dp->d_name,
		    sizeof(locales[0].code));
		locale_count++;
	}
	closedir(d);

	qsort(locales, locale_count, sizeof(locales[0]), cmp_locale_code);

	if (locale_count == 0) {
		app_log(LOG_ERR, "no translation catalogs found");
		return (-1);
	}

	return (0);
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

void
i18n_translate(struct wbuf *buf, const char *lang)
{
	struct wbuf	out;
	size_t		i, j, keylen;
	int		owner_api;
	char		key[I18N_KEY_MAX];
	const char	*val;

	if (buf->offset == 0)
		return;

	owner_api = buf->owner_api;
	wbuf_init(&out, buf->offset);

	i = 0;
	while (i < buf->offset) {
		if (i + 1 < buf->offset && buf->data[i] == '[' &&
		    buf->data[i + 1] == '[') {
			j = i + 2;
			while (j + 1 < buf->offset &&
			    !(buf->data[j] == ']' && buf->data[j + 1] == ']'))
				j++;

			if (j + 1 < buf->offset && buf->data[j] == ']' &&
			    buf->data[j + 1] == ']') {
				keylen = j - (i + 2);
				if (keylen >= sizeof(key))
					keylen = sizeof(key) - 1;
				memcpy(key, buf->data + i + 2, keylen);
				key[keylen] = '\0';

				val = i18n_t(lang, key);
				html_escape(&out, val, strlen(val));

				i = j + 2;
				continue;
			}
		}

		wbuf_append(&out, buf->data + i, 1);
		i++;
	}

	wbuf_cleanup(buf);
	*buf = out;
	buf->owner_api = owner_api;
}
