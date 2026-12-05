/*
 * cstars - filesystem helpers (slugify, atomic file write for exports).
 * Curated content lives in SQLite; this module no longer owns JSON/TSV records.
 */

#include <sys/types.h>
#include <sys/stat.h>

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "app.h"
#include "models.h"
#include "strutil.h"
#include "translit.h"
#include "xmalloc.h"

static int
slug_char_ok(unsigned char c)
{
	return (isalnum(c) || c == '.' || c == '_' || c == '-');
}

/*
 * Slugs are single path components: no separators, no traversal, no
 * dotfiles.
 */
int
store_valid_slug(const char *name)
{
	size_t		len, i;

	if (name == NULL)
		return (0);

	len = strlen(name);
	if (len == 0 || len >= NAME_MAX_LEN)
		return (0);

	if (name[0] == '.' || name[0] == '-')
		return (0);

	for (i = 0; i < len; i++) {
		if (!slug_char_ok((unsigned char)name[i]))
			return (0);
	}

	if (strstr(name, "..") != NULL)
		return (0);

	return (1);
}

int
store_read(const char *path, struct wbuf *out)
{
	int		fd;
	uint8_t		tmp[8192];

	if ((fd = open(path, O_RDONLY | O_NOFOLLOW)) == -1)
		return (-1);

	for (;;) {
		ssize_t	r = read(fd, tmp, sizeof(tmp));

		if (r == -1) {
			if (errno == EINTR)
				continue;
			close(fd);
			return (-1);
		}
		if (r == 0)
			break;
		wbuf_append(out, tmp, (size_t)r);
	}

	close(fd);
	return (0);
}

static int
write_all(int fd, const void *data, size_t len)
{
	size_t	off = 0;

	while (off < len) {
		ssize_t	w = write(fd, (const uint8_t *)data + off, len - off);

		if (w == -1) {
			if (errno == EINTR)
				continue;
			return (-1);
		}
		off += (size_t)w;
	}
	return (0);
}

/*
 * Write via a temp file plus rename so a reader never sees a half-written
 * record, and a crash mid-save leaves the previous version intact.
 */
int
store_write(const char *path, const void *data, size_t len)
{
	int		fd, ret;
	char		tmp[PATH_MAX_LEN];

	ret = snprintf(tmp, sizeof(tmp), "%s.tmp.%d", path, (int)getpid());
	if (ret < 0 || (size_t)ret >= sizeof(tmp))
		return (-1);

	fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW, 0640);
	if (fd == -1)
		return (-1);

	if (write_all(fd, data, len) == -1)
		goto fail;

	if (fsync(fd) == -1)
		goto fail;
	if (close(fd) == -1) {
		fd = -1;
		goto fail;
	}

	if (rename(tmp, path) == -1) {
		fd = -1;
		goto fail;
	}

	return (0);

fail:
	if (fd != -1)
		close(fd);
	unlink(tmp);
	return (-1);
}

static int
slugify_append_ascii(char *out, size_t *o, int *dash, unsigned char c)
{
	if (isalnum(c)) {
		out[(*o)++] = (char)tolower(c);
		*dash = 0;
		return (1);
	}
	return (0);
}

static int
slugify_append_translit(char *out, size_t len, size_t *o, int *dash,
    unsigned int cp)
{
	const char	*rep = translit_ascii(cp);

	if (rep == NULL)
		return (0);

	for (; *rep != '\0' && *o < len - 1; rep++)
		out[(*o)++] = *rep;
	*dash = 0;
	return (1);
}

static void
slugify_append_dash(char *out, size_t len, size_t *o, int *dash)
{
	if (*o > 0 && !*dash && *o < len - 1) {
		out[(*o)++] = '-';
		*dash = 1;
	}
}

static const char *
slugify_strip_scheme(const char *url)
{
	if (str_hasprefix(url, "https://"))
		return (url + 8);
	if (str_hasprefix(url, "http://"))
		return (url + 7);
	return (url);
}

static void
slugify_consume_cp(char *out, size_t len, size_t *o, int *dash,
    unsigned int cp)
{
	if (cp < 0x80) {
		if (slugify_append_ascii(out, o, dash, (unsigned char)cp))
			return;
	} else if (slugify_append_translit(out, len, o, dash, cp)) {
		return;
	}

	slugify_append_dash(out, len, o, dash);
}

int
store_slugify_url(const char *url, char *out, size_t len)
{
	const char	*p;
	size_t		 o;
	int		 dash;

	if (url == NULL || len < 2)
		return (-1);

	p = slugify_strip_scheme(url);
	o = 0;
	dash = 0;

	for (; *p != '\0' && o < len - 1; )
		slugify_consume_cp(out, len, &o, &dash, utf8_decode(&p));

	while (o > 0 && out[o - 1] == '-')
		o--;

	out[o] = '\0';

	return (o == 0 ? -1 : 0);
}
