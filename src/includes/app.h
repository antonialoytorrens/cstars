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
#define APP_VERSION		"0.1.2"

/* ---------------------------------------------------------- data layout */

#define DATA_DIR		"data"
#define DEFAULT_DATABASE	DATA_DIR "/cstars.db"
#define BODY_TMP_DIR		DATA_DIR "/tmp"

#define SWH_TOKEN_LEN		4096

#define VIEWS_DIR		"src/templates"
#define PUBLIC_DIR		"public"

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
	/** URL-safe identifier. */
	char		slug[NAME_MAX_LEN];
	/** Display name. */
	char		name[NAME_MAX_LEN];
	/** Optional longer blurb. */
	char		description[TEXT_MAX_LEN];
	/** Hex color "#rrggbb". */
	char		color[8];
};

/* A source can belong to several categories. */
#define SOURCE_MAX_CATEGORIES	8

/** Curated upstream source row. */
struct source {
	/** Derived from original_url. */
	char		slug[NAME_MAX_LEN];
	/** Optional display-name override. */
	char		name[NAME_MAX_LEN];
	/** Canonical upstream Git URL. */
	char		original_url[URL_MAX_LEN];
	/** Short summary shown in lists. */
	char		description[TEXT_MAX_LEN];
	/** Assigned category slugs. */
	char		categories[SOURCE_MAX_CATEGORIES][NAME_MAX_LEN];
	/** Number of entries in categories. */
	int		category_count;
	/** Free-form curator notes. */
	char		notes[TEXT_MAX_LEN];
	/** Cached SWH_STATUS_* value. */
	int		swh_status;
	/** Unix time of last SWH check. */
	time_t		swh_checked_at;
	/** Row creation time. */
	time_t		created_at;
	/** Row last-update time. */
	time_t		updated_at;
};

/** Single admin account. */
struct admin {
	/** Login username. */
	char		name[NAME_MAX_LEN];
	/** Argon2 algorithm tag. */
	char		algo[ARGON2_TAG_MAX];
	/** Hex-encoded salt. */
	char		salt[TOKEN_HEX_LEN];
	/** Hex-encoded password hash. */
	char		hash[(ARGON2_HASH_LEN * 2) + 1];
	/** Account creation time. */
	time_t		created;
	/** Preferred UI language code. */
	char		language[8];
};

/** Opaque; defined in ecewo-session.h. Avoids pulling ecewo into every model. */
struct ecewo_session_s;

/** Per-request auth/session/lang state. */
struct req_ctx {
	/** Non-zero when the request is authenticated. */
	int			 authed;
	/** Loaded admin row when authed. */
	struct admin		 user;
	/** ecewo session handle; may be NULL. */
	struct ecewo_session_s	*sess;
	/** Resolved language for this request. */
	char			 lang[8];
};

/** Runtime configuration; see load_config() in main.c. */
struct app_config {
	/** Non-zero to enable TLS in the server. */
	int		tls_enabled;
	/** Bind address (e.g. 127.0.0.1). */
	char		bind[64];
	/** Listen port. */
	unsigned short	port;
	/** Directory of HTML templates. */
	char		views_dir[PATH_MAX_LEN];
	/** Static assets directory. */
	char		public_dir[PATH_MAX_LEN];

	/** Optional; Software Heritage authenticated rate limit. */
	char		swh_token[SWH_TOKEN_LEN];

	/** Export directory for cstars.md + cstars.sql (default: public). */
	char		export_dir[PATH_MAX_LEN];

	/**
	 * Non-zero if GET /cstars.md and GET /cstars.sql skip login
	 * (CSTARS_PUBLIC_EXPORT, default: 1).
	 */
	int		public_export;

	/** SQLite database path (default: data/cstars.db). */
	char		database[PATH_MAX_LEN];
};

/** Process-wide runtime configuration. */
extern struct app_config	app_cfg;

#endif /* !CSTARS_APP_H */
