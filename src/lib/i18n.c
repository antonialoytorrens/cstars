/*
 * cstars - compiled translations from po/ properties files.
 * Catalogs and locale list: src/includes/locales/catalogs.h (make locales).
 */

#include <stdlib.h>
#include <string.h>

#include "helpers.h"
#include "i18n.h"
#include "strutil.h"
#include "wbuf.h"
#include "xmalloc.h"

#define I18N_KEY_MAX		80
#define I18N_LEN(a)		(sizeof(a) / sizeof((a)[0]))

struct i18n_pair {
	const char	*key;
	const char	*val;
};

struct i18n_catalog {
	const char		*code;
	const struct i18n_pair	*pairs;
	size_t			 n;
};

#include "locales/catalogs.h"

static const struct {
	const char	*code;
	const char	*name;
} native_names[] = {
	{ "en", "English" },
	{ "es", "Español" },
	{ "ca", "Català" },
};

static const struct i18n_catalog *
find_catalog(const char *code)
{
	size_t	i;

	if (code == NULL)
		return (NULL);

	for (i = 0; i < I18N_LEN(catalogs); i++) {
		if (!strcmp(catalogs[i].code, code))
			return (&catalogs[i]);
	}
	return (NULL);
}

static int
cmp_pair_key(const void *ka, const void *kb)
{
	const char		*key = ka;
	const struct i18n_pair	*pair = kb;

	return (strcmp(key, pair->key));
}

static const char *
lookup_pair(const struct i18n_catalog *cat, const char *key)
{
	const struct i18n_pair	*p;

	if (cat == NULL)
		return (NULL);

	p = bsearch(key, cat->pairs, cat->n, sizeof(*cat->pairs),
	    cmp_pair_key);
	return (p != NULL ? p->val : NULL);
}

int
i18n_load(void)
{
	return (0);
}

const char *
i18n_t(const char *lang, const char *key)
{
	const char	*val;

	if (key == NULL || key[0] == '\0')
		return ("");

	val = lookup_pair(find_catalog(lang), key);
	if (val != NULL)
		return (val);

	if (lang == NULL || strcmp(lang, I18N_FALLBACK) != 0) {
		val = lookup_pair(find_catalog(I18N_FALLBACK), key);
		if (val != NULL)
			return (val);
	}
	fatal("missing translation: %s", key);
}

int
i18n_supported(const char *lang)
{
	return (find_catalog(lang) != NULL);
}

const char *const *
i18n_locales(size_t *count)
{
	if (count != NULL)
		*count = I18N_LEN(locale_codes);

	return (locale_codes);
}

const char *
i18n_native_name(const char *code)
{
	size_t	i;

	for (i = 0; i < I18N_LEN(native_names); i++) {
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
	if (keylen >= sizeof(key)) {
		/* Too long to be a catalog key; copy the marker through. */
		wbuf_append(out, buf->data + *i, (j + 2) - *i);
		*i = j + 2;
		return (1);
	}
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
