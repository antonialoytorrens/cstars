/*
 * cstars - a personal, curated "awesome list" of upstream projects,
 * checked against Software Heritage.
 *
 * Application-wide configuration and shared types. SQLite under data/,
 * ecewo for HTTP.
 */

#ifndef CSTARS_APP_H
#define CSTARS_APP_H

#include <sys/types.h>
#include <time.h>

#define APP_NAME		"cstars"
#define APP_VERSION		"0.1.0"

/* ---------------------------------------------------------- data layout */

#define DATA_DIR		"data"
#define DEFAULT_DATABASE	DATA_DIR "/cstars.db"
#define BODY_TMP_DIR		DATA_DIR "/tmp"

#define VIEWS_DIR		"src/templates"
#define PUBLIC_DIR		"public"
#define LOCALE_DIR		"locale"

#define EXPORT_MD_NAME		"cstars.md"
#define EXPORT_SQL_NAME		"cstars.sql"

/*
 * Optional KEY=VALUE config, loaded into the environment at startup without
 * overwriting anything already set (so a real env var, or .env sourced by
 * `make run`, still wins).
 */
#define SYSTEM_CONFIG_FILE	"/etc/cstars/cstars.conf"

#define UNCATEGORIZED_SLUG	"uncategorized"

#define NAME_MAX_LEN		128
#define URL_MAX_LEN		1024
#define TEXT_MAX_LEN		4096
#define PATH_MAX_LEN		1024

/* ecewo-session names the cookie "session" itself; not configurable. */
#define SESSION_TTL		(60 * 60)	/* seconds; 1 hour */
#define TOKEN_BYTES		32
#define TOKEN_HEX_LEN		((TOKEN_BYTES * 2) + 1)

/*
 * argon2id parameters. Encoded into users.password_hash with salt+hash so
 * parameters can be raised later without a schema change.
 */
#define ARGON2_MEMORY_KIB	65536		/* 64 MiB */
#define ARGON2_ITERATIONS	3
#define ARGON2_PARALLELISM	1
#define ARGON2_HASH_LEN		32
#define ARGON2_TAG_MAX		64

/** ----------------------------------------------------------- data model */

/* unknown: never checked. not_found: checked, not (yet) in the archive. */
#define SWH_STATUS_UNKNOWN	0
#define SWH_STATUS_ARCHIVED	1
#define SWH_STATUS_NOT_FOUND	2

/* Upstream origin reachability (HTTP HEAD probe). */
#define ORIGIN_STATUS_UNKNOWN	0
#define ORIGIN_STATUS_ALIVE	1
#define ORIGIN_STATUS_GONE	2

#define CATEGORY_DEFAULT_COLOR	"#8b949e"

/** Curated category row. */
struct category {
	char		slug[NAME_MAX_LEN];
	char		name[NAME_MAX_LEN];
	char		description[TEXT_MAX_LEN];
	char		color[8];		/* "#rrggbb" */
};

/* A source can belong to several categories. */
#define SOURCE_MAX_CATEGORIES	8

/** Curated upstream source row. */
struct source {
	char		slug[NAME_MAX_LEN];		/* derived from original_url */
	char		name[NAME_MAX_LEN];		/* optional display-name override */
	char		original_url[URL_MAX_LEN];
	char		description[TEXT_MAX_LEN];
	char		categories[SOURCE_MAX_CATEGORIES][NAME_MAX_LEN];
	int		category_count;
	char		notes[TEXT_MAX_LEN];
	int		swh_status;
	time_t		swh_checked_at;
	time_t		created_at;
	time_t		updated_at;
};

/** Single admin account. */
struct admin {
	char		name[NAME_MAX_LEN];
	char		algo[ARGON2_TAG_MAX];
	char		salt[TOKEN_HEX_LEN];
	char		hash[(ARGON2_HASH_LEN * 2) + 1];
	time_t		created;
	char		language[8];
};

/** Opaque; defined in ecewo-session.h. Avoids pulling ecewo into every model. */
struct ecewo_session_s;

/** Per-request auth/session/lang state. */
struct req_ctx {
	int			 authed;
	struct admin		 user;
	struct ecewo_session_s	*sess;
	char			 lang[8];	/* resolved for this request */
};

/** Runtime configuration; see load_config() in main.c. */
struct app_config {
	int		tls_enabled;
	char		bind[64];
	unsigned short	port;
	char		views_dir[PATH_MAX_LEN];
	char		public_dir[PATH_MAX_LEN];

	/** Optional; Software Heritage authenticated rate limit. */
	char		swh_token[256];

	/** Export directory for cstars.md + cstars.sql (default: public). */
	char		export_dir[PATH_MAX_LEN];

	/** SQLite database path (default: data/cstars.db). */
	char		database[PATH_MAX_LEN];
};

/** Process-wide runtime configuration. */
extern struct app_config	app_cfg;

#endif /* !CSTARS_APP_H */
