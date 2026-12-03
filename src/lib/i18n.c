/*
 * cstars - translations.
 *
 * ENABLE_GETTEXT=1 (default): GNU gettext (.mo under locale/<lang>/LC_MESSAGES/).
 * ENABLE_GETTEXT=0: load po/<lang>.po with a tiny parser (no libintl) for
 * UNIX systems without gettext. Build with: make ENABLE_GETTEXT=0
 */

#ifndef ENABLE_GETTEXT
#define ENABLE_GETTEXT 1
#endif

#if ENABLE_GETTEXT
#define _GNU_SOURCE
#endif

#include <sys/types.h>

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#if ENABLE_GETTEXT
#include <libintl.h>
#include <locale.h>
#endif

#include "app.h"
#include "helpers.h"
#include "i18n.h"
#include "strutil.h"
#include "wbuf.h"
#include "xmalloc.h"

#define I18N_DOMAIN		"cstars"
#define I18N_LOCALES_MAX	8
#define I18N_KEY_MAX		80
#define I18N_ENTRIES_MAX	400

#if ENABLE_GETTEXT
/* glibc: bump to invalidate gettext's cached LANGUAGE binding. */
extern int _nl_msg_cat_cntr;
#endif

struct i18n_locale {
	char			code[8];
#if !ENABLE_GETTEXT
	struct i18n_entry {
		char	 key[I18N_KEY_MAX];
		char	*value;
	}			entries[I18N_ENTRIES_MAX];
	size_t			count;
#endif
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

#if !ENABLE_GETTEXT

static int
cmp_entry_key(const void *a, const void *b)
{
	const struct i18n_entry	*ea = a, *eb = b;

	return (strcmp(ea->key, eb->key));
}

static int
cmp_key_entry(const void *keyp, const void *elemp)
{
	const char		*key = keyp;
	const struct i18n_entry	*e = elemp;

	return (strcmp(key, e->key));
}

static void
po_unescape(char *s)
{
	char	*r, *w;

	for (r = w = s; *r != '\0'; r++) {
		if (*r == '\\' && r[1] != '\0') {
			r++;
			switch (*r) {
			case 'n': *w++ = '\n'; break;
			case 't': *w++ = '\t'; break;
			case '"': *w++ = '"'; break;
			case '\\': *w++ = '\\'; break;
			default: *w++ = *r; break;
			}
		} else {
			*w++ = *r;
		}
	}
	*w = '\0';
}

/* Minimal .po reader for our msgid/msgstr pairs (no plurals/contexts). */
static int
load_po_file(const char *path, struct i18n_locale *loc)
{
	FILE	*fp;
	char	 line[4096];
	char	 msgid[I18N_KEY_MAX];
	char	 msgstr[TEXT_MAX_LEN];
	int	 state = 0;	/* 0 none, 1 msgid, 2 msgstr */

	msgid[0] = msgstr[0] = '\0';
	loc->count = 0;

	if ((fp = fopen(path, "r")) == NULL)
		return (-1);

	while (fgets(line, sizeof(line), fp) != NULL) {
		char	*p = line;

		while (*p == ' ' || *p == '\t')
			p++;
		if (*p == '#')
			continue;

		if (!strncmp(p, "msgid \"", 7)) {
			if (state == 2 && msgid[0] != '\0' &&
			    loc->count < I18N_ENTRIES_MAX) {
				po_unescape(msgstr);
				str_lcpy(loc->entries[loc->count].key, msgid,
				    sizeof(loc->entries[0].key));
				loc->entries[loc->count].value =
				    xstrdup(msgstr);
				loc->count++;
			}
			state = 1;
			p += 7;
			{
				char	*end = strrchr(p, '"');

				if (end != NULL)
					*end = '\0';
				str_lcpy(msgid, p, sizeof(msgid));
			}
			msgstr[0] = '\0';
		} else if (!strncmp(p, "msgstr \"", 8)) {
			state = 2;
			p += 8;
			{
				char	*end = strrchr(p, '"');

				if (end != NULL)
					*end = '\0';
				str_lcpy(msgstr, p, sizeof(msgstr));
			}
		} else if (*p == '"' && (state == 1 || state == 2)) {
			char	*end = strrchr(p + 1, '"');
			char	 chunk[TEXT_MAX_LEN];

			p++;
			if (end != NULL)
				*end = '\0';
			str_lcpy(chunk, p, sizeof(chunk));
			if (state == 1) {
				size_t	n = strlen(msgid);

				str_lcpy(msgid + n, chunk, sizeof(msgid) - n);
			} else {
				size_t	n = strlen(msgstr);

				str_lcpy(msgstr + n, chunk, sizeof(msgstr) - n);
			}
		} else if (*p == '\0' || *p == '\n') {
			if (state == 2 && msgid[0] != '\0' &&
			    loc->count < I18N_ENTRIES_MAX) {
				po_unescape(msgstr);
				str_lcpy(loc->entries[loc->count].key, msgid,
				    sizeof(loc->entries[0].key));
				loc->entries[loc->count].value =
				    xstrdup(msgstr);
				loc->count++;
			}
			state = 0;
			msgid[0] = msgstr[0] = '\0';
		}
	}

	if (state == 2 && msgid[0] != '\0' && loc->count < I18N_ENTRIES_MAX) {
		po_unescape(msgstr);
		str_lcpy(loc->entries[loc->count].key, msgid,
		    sizeof(loc->entries[0].key));
		loc->entries[loc->count].value = xstrdup(msgstr);
		loc->count++;
	}

	fclose(fp);
	qsort(loc->entries, loc->count, sizeof(loc->entries[0]),
	    cmp_entry_key);
	return (0);
}

#endif /* !ENABLE_GETTEXT */

#if ENABLE_GETTEXT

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

#endif

int
i18n_load(const char *dir)
{
#if ENABLE_GETTEXT
	DIR		*d;
	struct dirent	*dp;
	char		 mo[PATH_MAX_LEN];
#else
	static const char *langs[] = { "en", "ca", "es" };
	size_t		 i;
	char		 path[PATH_MAX_LEN];
#endif

	locale_count = 0;
	str_lcpy(locale_dir, dir, sizeof(locale_dir));

#if ENABLE_GETTEXT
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
#else
	(void)dir;
	for (i = 0; i < sizeof(langs) / sizeof(langs[0]); i++) {
		if (locale_count == I18N_LOCALES_MAX)
			break;
		if (snprintf(path, sizeof(path), "po/%s.po",
		    langs[i]) >= (int)sizeof(path))
			continue;
		if (access(path, R_OK) != 0)
			continue;
		str_lcpy(locales[locale_count].code, langs[i],
		    sizeof(locales[0].code));
		if (load_po_file(path, &locales[locale_count]) == -1) {
			app_log(LOG_WARNING, "cannot parse %s", path);
			continue;
		}
		locale_count++;
	}
#endif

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
#if ENABLE_GETTEXT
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
#else
	const struct i18n_locale	*loc;
	struct i18n_entry		*found;

	if (key == NULL || key[0] == '\0')
		return ("");

	if ((loc = find_locale(lang)) != NULL) {
		found = bsearch(key, loc->entries, loc->count,
		    sizeof(loc->entries[0]), cmp_key_entry);
		if (found != NULL)
			return (found->value);
	}
	if (loc == NULL || strcmp(lang, "en") != 0) {
		if ((loc = find_locale("en")) != NULL) {
			found = bsearch(key, loc->entries, loc->count,
			    sizeof(loc->entries[0]), cmp_key_entry);
			if (found != NULL)
				return (found->value);
		}
	}
	return (key);
#endif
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
