/*
 * cstars - the single admin account in users (SQLite).
 * password_hash stores "algo\\tsalt\\thash" (argon2id params + hex digests).
 * Create with `cstars --create-admin` (or `make create-admin`).
 */

#include <sys/types.h>

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <argon2.h>
#include <sqlite3.h>

#include "app.h"
#include "db.h"
#include "models.h"
#include "strutil.h"
#include "xmalloc.h"

struct argon2_params {
	uint32_t	m_cost;
	uint32_t	t_cost;
	uint32_t	parallelism;
};

static const struct argon2_params argon2_current = {
	.m_cost = ARGON2_MEMORY_KIB,
	.t_cost = ARGON2_ITERATIONS,
	.parallelism = ARGON2_PARALLELISM,
};

static void
random_bytes(uint8_t *buf, size_t len)
{
	int	fd;
	size_t	off = 0;

	if ((fd = open("/dev/urandom", O_RDONLY)) == -1)
		fatal("open(/dev/urandom): %s", strerror(errno));

	while (off < len) {
		ssize_t	r = read(fd, buf + off, len - off);

		if (r <= 0) {
			if (r == -1 && errno == EINTR)
				continue;
			fatal("read(/dev/urandom): %s", strerror(errno));
		}
		off += (size_t)r;
	}

	close(fd);
}

void
token_generate(char *out, size_t len)
{
	uint8_t	raw[TOKEN_BYTES];

	if (len < TOKEN_HEX_LEN)
		fatal("token_generate: buffer too small");

	random_bytes(raw, sizeof(raw));
	str_hex(raw, sizeof(raw), out, len);
}

static void
admin_algo_tag(const struct argon2_params *p, char *out, size_t len)
{
	if ((size_t)snprintf(out, len, "argon2id$v=%d$m=%u,t=%u,p=%u",
	    ARGON2_VERSION_NUMBER, p->m_cost, p->t_cost, p->parallelism) >= len)
		fatal("admin_algo_tag: buffer too small");
}

static int
admin_algo_parse(const char *tag, struct argon2_params *out)
{
	unsigned int	v, m, t, p;

	if (tag == NULL)
		return (-1);

	if (sscanf(tag, "argon2id$v=%u$m=%u,t=%u,p=%u", &v, &m, &t, &p) != 4)
		return (-1);

	if (v != ARGON2_VERSION_NUMBER)
		return (-1);

	if (m < 8 || m > (1024 * 1024) || t < 1 || t > 64 || p < 1 || p > 16)
		return (-1);

	out->m_cost = m;
	out->t_cost = t;
	out->parallelism = p;

	return (0);
}

static int
admin_hash(const struct argon2_params *p, const char *salt,
    const char *password, char *out, size_t len)
{
	uint8_t	raw[ARGON2_HASH_LEN];
	int	rc;

	if (len < (ARGON2_HASH_LEN * 2) + 1)
		fatal("admin_hash: buffer too small");

	rc = argon2id_hash_raw(p->t_cost, p->m_cost, p->parallelism,
	    password, strlen(password), salt, strlen(salt), raw, sizeof(raw));

	if (rc != ARGON2_OK) {
		app_log(LOG_ERR, "argon2id_hash_raw: %s",
		    argon2_error_message(rc));
		return (-1);
	}

	str_hex(raw, sizeof(raw), out, len);

	return (0);
}

static int
password_hash_encode(const struct admin *a, char *out, size_t len)
{
	int	n;

	n = snprintf(out, len, "%s\t%s\t%s", a->algo, a->salt, a->hash);
	if (n < 0 || (size_t)n >= len)
		return (-1);
	return (0);
}

static int
password_hash_decode(const char *blob, struct admin *out)
{
	char	 buf[512];
	char	*fields[3];
	int	 count;

	if (blob == NULL)
		return (-1);
	if (str_lcpy(buf, blob, sizeof(buf)) >= sizeof(buf))
		return (-1);

	count = str_split(buf, "\t", fields, 3);
	if (count != 3)
		return (-1);

	if (str_lcpy(out->algo, fields[0], sizeof(out->algo)) >=
	    sizeof(out->algo))
		return (-1);
	if (str_lcpy(out->salt, fields[1], sizeof(out->salt)) >=
	    sizeof(out->salt))
		return (-1);
	if (str_lcpy(out->hash, fields[2], sizeof(out->hash)) >=
	    sizeof(out->hash))
		return (-1);

	return (0);
}

static int
admin_from_row(sqlite3_stmt *st, struct admin *out)
{
	const unsigned char	*username, *ph, *lang;

	memset(out, 0, sizeof(*out));

	username = sqlite3_column_text(st, 0);
	ph = sqlite3_column_text(st, 1);
	if (username == NULL || ph == NULL)
		return (-1);

	if (str_lcpy(out->name, (const char *)username, sizeof(out->name)) >=
	    sizeof(out->name))
		return (-1);
	if (password_hash_decode((const char *)ph, out) == -1)
		return (-1);

	out->created = (time_t)sqlite3_column_int64(st, 2);

	lang = sqlite3_column_text(st, 3);
	if (lang == NULL || lang[0] == '\0' ||
	    str_lcpy(out->language, (const char *)lang,
	    sizeof(out->language)) >= sizeof(out->language))
		str_lcpy(out->language, "en", sizeof(out->language));

	return (0);
}

int
admin_exists(void)
{
	struct admin	a;

	return (admin_lookup(NULL, &a) == 0);
}

int
admin_lookup(const char *name, struct admin *out)
{
	sqlite3		*db;
	sqlite3_stmt	*st = NULL;
	const char	*sql;
	int		 rc, found = -1;

	if ((db = db_conn()) == NULL)
		return (-1);

	if (name == NULL) {
		sql = "SELECT username, password_hash, created_at, language"
		    " FROM users LIMIT 1";
	} else {
		sql = "SELECT username, password_hash, created_at, language"
		    " FROM users WHERE username = ?";
	}

	if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK)
		return (-1);

	if (name != NULL)
		sqlite3_bind_text(st, 1, name, -1, SQLITE_TRANSIENT);

	rc = sqlite3_step(st);
	if (rc == SQLITE_ROW) {
		struct admin	a;

		if (admin_from_row(st, &a) == 0) {
			if (out != NULL)
				*out = a;
			found = 0;
		}
	}

	sqlite3_finalize(st);
	return (found);
}

static int
admin_validate_new(const char *name, const char *password)
{
	if (name == NULL || *name == '\0')
		return (-1);
	if (strchr(name, '/') != NULL || strlen(name) > 64)
		return (-1);
	if (password == NULL || strlen(password) < 8)
		return (-1);
	return (0);
}

static int
admin_build_record(struct admin *a, const char *name, const char *password,
    char *ph, size_t phlen)
{
	memset(a, 0, sizeof(*a));
	str_lcpy(a->name, name, sizeof(a->name));
	admin_algo_tag(&argon2_current, a->algo, sizeof(a->algo));
	token_generate(a->salt, sizeof(a->salt));

	if (admin_hash(&argon2_current, a->salt, password, a->hash,
	    sizeof(a->hash)) == -1)
		return (-1);

	a->created = time(NULL);
	str_lcpy(a->language, "en", sizeof(a->language));

	return (password_hash_encode(a, ph, phlen));
}

int
admin_create(const char *name, const char *password)
{
	sqlite3		*db;
	sqlite3_stmt	*st = NULL;
	struct admin	 a;
	char		 ph[512];
	int		 rc;

	if (admin_validate_new(name, password) == -1)
		return (-1);

	if (admin_exists())
		return (-2);

	if ((db = db_conn()) == NULL)
		return (-1);

	if (admin_build_record(&a, name, password, ph, sizeof(ph)) == -1)
		return (-1);

	rc = sqlite3_prepare_v2(db,
	    "INSERT INTO users (username, password_hash, created_at, language)"
	    " VALUES (?, ?, ?, ?)", -1, &st, NULL);
	if (rc != SQLITE_OK)
		return (-1);

	sqlite3_bind_text(st, 1, a.name, -1, SQLITE_TRANSIENT);
	sqlite3_bind_text(st, 2, ph, -1, SQLITE_TRANSIENT);
	sqlite3_bind_int64(st, 3, (sqlite3_int64)a.created);
	sqlite3_bind_text(st, 4, a.language, -1, SQLITE_TRANSIENT);

	rc = sqlite3_step(st);
	sqlite3_finalize(st);

	return (rc == SQLITE_DONE ? 0 : -1);
}

int
admin_update_language(const char *name, const char *lang)
{
	sqlite3		*db;
	sqlite3_stmt	*st = NULL;
	int		 rc;

	if (name == NULL || lang == NULL)
		return (-1);
	if ((db = db_conn()) == NULL)
		return (-1);

	if (sqlite3_prepare_v2(db,
	    "UPDATE users SET language = ? WHERE username = ?",
	    -1, &st, NULL) != SQLITE_OK)
		return (-1);

	sqlite3_bind_text(st, 1, lang, -1, SQLITE_TRANSIENT);
	sqlite3_bind_text(st, 2, name, -1, SQLITE_TRANSIENT);
	rc = sqlite3_step(st);
	sqlite3_finalize(st);

	if (rc != SQLITE_DONE)
		return (-1);
	return (sqlite3_changes(db) > 0 ? 0 : -1);
}

static int
admin_name_available(const char *old_name, const char *new_name)
{
	struct admin	tmp;

	if (strcmp(old_name, new_name) == 0)
		return (1);
	return (admin_lookup(new_name, &tmp) != 0);
}

static int
admin_validate_new_name(const char *old_name, const char *new_name)
{
	if (old_name == NULL || new_name == NULL || *new_name == '\0')
		return (-1);
	if (strchr(new_name, '/') != NULL || strlen(new_name) > 64)
		return (-1);
	return (0);
}

int
admin_update_name(const char *old_name, const char *new_name)
{
	sqlite3		*db;
	sqlite3_stmt	*st = NULL;
	int		 rc;

	if (admin_validate_new_name(old_name, new_name) == -1)
		return (-1);
	if ((db = db_conn()) == NULL)
		return (-1);

	if (!admin_name_available(old_name, new_name))
		return (-1);

	if (sqlite3_prepare_v2(db,
	    "UPDATE users SET username = ? WHERE username = ?",
	    -1, &st, NULL) != SQLITE_OK)
		return (-1);

	sqlite3_bind_text(st, 1, new_name, -1, SQLITE_TRANSIENT);
	sqlite3_bind_text(st, 2, old_name, -1, SQLITE_TRANSIENT);
	rc = sqlite3_step(st);
	sqlite3_finalize(st);

	if (rc != SQLITE_DONE)
		return (-1);
	return (sqlite3_changes(db) > 0 ? 0 : -1);
}

int
admin_update_password(const char *name, const char *password)
{
	sqlite3		*db;
	sqlite3_stmt	*st = NULL;
	struct admin	 a;
	char		 ph[512];
	int		 rc;

	if (password == NULL || strlen(password) < 8)
		return (-1);
	if (admin_lookup(name, &a) == -1)
		return (-1);
	if ((db = db_conn()) == NULL)
		return (-1);

	admin_algo_tag(&argon2_current, a.algo, sizeof(a.algo));
	token_generate(a.salt, sizeof(a.salt));
	if (admin_hash(&argon2_current, a.salt, password, a.hash,
	    sizeof(a.hash)) == -1)
		return (-1);
	if (password_hash_encode(&a, ph, sizeof(ph)) == -1)
		return (-1);

	if (sqlite3_prepare_v2(db,
	    "UPDATE users SET password_hash = ? WHERE username = ?",
	    -1, &st, NULL) != SQLITE_OK)
		return (-1);

	sqlite3_bind_text(st, 1, ph, -1, SQLITE_TRANSIENT);
	sqlite3_bind_text(st, 2, a.name, -1, SQLITE_TRANSIENT);
	rc = sqlite3_step(st);
	sqlite3_finalize(st);

	return (rc == SQLITE_DONE ? 0 : -1);
}

int
admin_verify(const char *name, const char *password, struct admin *out)
{
	struct admin		a;
	struct argon2_params	p;
	char			hash[(ARGON2_HASH_LEN * 2) + 1];

	if (password == NULL || admin_lookup(name, &a) == -1)
		return (-1);

	if (admin_algo_parse(a.algo, &p) == -1)
		return (-1);

	if (admin_hash(&p, a.salt, password, hash, sizeof(hash)) == -1)
		return (-1);

	if (!str_timingsafe_equal(a.hash, hash))
		return (-1);

	if (out != NULL)
		*out = a;

	return (0);
}
