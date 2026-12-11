/* cstars - application bootstrap and CLI. */

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

#include "ecewo.h"
#include "ecewo-helmet.h"
#include "ecewo-session.h"
#include "ecewo-static.h"

#include "app.h"
#include "controllers.h"
#include "db.h"
#include "envfile.h"
#include "i18n.h"
#include "middleware.h"
#include "models.h"
#include "readme.h"
#include "strutil.h"
#include "origin_checker.h"
#include "swh.h"
#include "swh_checker.h"
#include "validate.h"
#include "views.h"
#include "xmalloc.h"

#define OPTPARSE_IMPLEMENTATION
#include "optparse.h"

struct app_config	app_cfg = {
	.tls_enabled = 0,
	.bind = "127.0.0.1",
	.port = 48889,
	.views_dir = VIEWS_DIR,
	.public_dir = PUBLIC_DIR,
	.export_dir = PUBLIC_DIR,
	.public_export = 1,
	.database = DEFAULT_DATABASE,
};

static void
cfg_copy_env(const char *name, char *dst, size_t dstsize)
{
	const char	*env;

	if ((env = getenv(name)) != NULL)
		str_lcpy(dst, env, dstsize);
}

static void
cfg_load_public_export(void)
{
	const char	*env;
	int		 err, flag;

	if ((env = getenv("CSTARS_PUBLIC_EXPORT")) == NULL)
		return;

	flag = (int)str_tonum(env, 10, 0, 1, &err);
	if (err == STR_OK)
		app_cfg.public_export = flag;
}

static void
cfg_load_port(void)
{
	const char	*env;
	int		 err;
	long		 port;

	if ((env = getenv("CSTARS_PORT")) == NULL)
		return;

	port = (long)str_tonum(env, 10, 1, 65535, &err);
	if (err == STR_OK)
		app_cfg.port = (unsigned short)port;
}

static void
load_config(void)
{
	/* Local .env (relative to cwd) wins; the system-wide file fills in
	 * anything it doesn't set. Both are optional -- real env vars beat
	 * either. NO_DOTENV=true compiles the cwd file out. */
#ifndef CSTARS_NO_DOTENV
	load_env_file(".env");
#endif
	load_env_file(SYSTEM_CONFIG_FILE);

	cfg_copy_env("SWH_API_TOKEN", app_cfg.swh_token,
	    sizeof(app_cfg.swh_token));
	cfg_copy_env("EXPORT_DIR", app_cfg.export_dir,
	    sizeof(app_cfg.export_dir));
	cfg_load_public_export();
	cfg_copy_env("CSTARS_DATABASE", app_cfg.database,
	    sizeof(app_cfg.database));
	cfg_copy_env("CSTARS_BIND", app_cfg.bind, sizeof(app_cfg.bind));
	cfg_load_port();
}

static void
register_routes(ecewo_app_t *app)
{
	ECEWO_GET  (app, "/",               route_home);

	ECEWO_GET  (app, "/login",          route_login_get);
	ECEWO_POST (app, "/login",          route_login_post);
	ECEWO_POST (app, "/logout",         route_logout);

	ECEWO_GET  (app, "/profile",        route_profile_get);
	ECEWO_POST (app, "/profile",        route_profile_post);
	ECEWO_POST (app, "/lang",           route_lang_set);

	ECEWO_GET  (app, "/sources",        route_sources_list);
	ECEWO_POST (app, "/sources",        route_sources_bulk);
	ECEWO_GET  (app, "/sources/new",    route_source_new_get);
	ECEWO_POST (app, "/sources/new",    route_source_new_post);
	ECEWO_GET  (app, "/sources/:slug",  route_source_get);
	ECEWO_POST (app, "/sources/:slug",  route_source_post);

	ECEWO_GET  (app, "/categories",       route_categories_list);
	ECEWO_POST (app, "/categories",       route_category_create);
	ECEWO_GET  (app, "/categories/:slug", route_category_get);
	ECEWO_POST (app, "/categories/:slug", route_category_post);
	ECEWO_GET  (app, "/categories.css",   route_categories_css);

	ECEWO_GET  (app, "/cstars.md",      route_readme);
	ECEWO_GET  (app, "/cstars.sql",     route_readme_sql);
}

static int
install_helmet(ecewo_app_t *app)
{
	ecewo_helmet_config_t	*h;

	if ((h = ecewo_helmet_config_new()) == NULL)
		return (-1);

	/* The app ships no JavaScript at all -- every interaction is plain
	 * HTML forms plus CSS. script-src 'none' makes that enforced rather
	 * than merely conventional. */
	ecewo_helmet_config_set_csp(h, "default-src 'self'; script-src 'none'");
	ecewo_helmet_config_set_frame_options(h, "SAMEORIGIN");
	ecewo_helmet_config_set_referrer_policy(h, "same-origin");
	ecewo_helmet_config_set_nosniff(h, true);
	ecewo_helmet_config_set_hsts(h,
	    app_cfg.tls_enabled ? "31536000" : NULL, false, false);

	return (ecewo_helmet_install(app, h));
}

static void
on_shutdown(void *user_data)
{
	(void)user_data;
	ecewo_static_cleanup();
	db_close();
}

static void
usage(const char *prog)
{
	fprintf(stderr,
	    "Usage: %s --serve|-s\n"
	    "       %s --create-admin|-c [username]\n"
	    "       %s --swh-check\n"
	    "       %s --origin-check\n"
	    "       %s --export|-e [dir]\n"
	    "       %s --import-sql|-i <path>\n"
	    "       %s --init-db\n"
	    "       %s --help|-h\n"
	    "\n"
	    "  --serve, -s              start the web server\n"
	    "  --create-admin, -c       create the single admin (interactive)\n"
	    "  --swh-check              one Software Heritage sweep\n"
	    "  --origin-check           probe whether upstream origins still exist\n"
	    "  --export, -e [dir]       write cstars.md + cstars.sql\n"
	    "  --import-sql, -i <path>  restore content from a SQL dump\n"
	    "  --init-db                create empty DB if missing (no wipe)\n"
	    "  --help, -h               show this help\n"
	    "\n"
	    "Database path: CSTARS_DATABASE (default: data/cstars.db).\n"
	    "Example: CSTARS_DATABASE=/var/lib/cstars/cstars.db %s --init-db\n",
	    prog, prog, prog, prog, prog, prog, prog, prog, prog);
}

/* `cstars --init-db` creates schema only when the DB file is absent. */
static int
run_init_db(void)
{
	const char	*path;
	int		 fd;

	path = app_cfg.database[0] != '\0' ? app_cfg.database : DEFAULT_DATABASE;
	fd = open(path, O_RDONLY | O_NOFOLLOW);
	if (fd >= 0) {
		close(fd);
		app_log(LOG_ERR, "init-db: database already exists: %s", path);
		return (1);
	}
	if (errno != ENOENT) {
		app_log(LOG_ERR, "init-db: %s: %s", path, strerror(errno));
		return (1);
	}
	if (db_setup() == -1)
		fatal("database setup failed");
	app_log(LOG_INFO, "init-db: created empty database at %s", path);
	db_close();
	return (0);
}

/* `cstars --export [dir]` writes cstars.md + cstars.sql. */
static int
run_export(const char *dir)
{
	if (db_setup() == -1)
		fatal("database setup failed");

	if (dir == NULL || dir[0] == '\0')
		dir = app_cfg.export_dir;

	if (readme_write_exports(dir) == -1) {
		app_log(LOG_ERR, "export: could not write under %s", dir);
		db_close();
		return (1);
	}

	app_log(LOG_INFO, "exported %s and %s under %s",
	    EXPORT_MD_NAME, EXPORT_SQL_NAME, dir);
	db_close();
	return (0);
}

/* `cstars --import-sql <path>` restores curated content. */
static int
run_import_sql(const char *path)
{
	if (db_setup() == -1)
		fatal("database setup failed");

	if (readme_import_sql(path) == -1) {
		app_log(LOG_ERR, "import-sql: could not import %s", path);
		db_close();
		return (1);
	}

	app_log(LOG_INFO, "imported content from %s", path);
	db_close();
	return (0);
}

static int
tty_disable_echo(int fd, struct termios *old)
{
	struct termios	neo;

	if (!isatty(fd) || tcgetattr(fd, old) != 0)
		return (0);
	neo = *old;
	neo.c_lflag &= ~(tcflag_t)(ECHO | ECHOE | ECHOK | ECHONL);
	if (tcsetattr(fd, TCSAFLUSH, &neo) != 0)
		return (0);
	return (1);
}

static int
read_secret(const char *prompt, char *buf, size_t buflen)
{
	struct termios	old;
	FILE		*owned = NULL;
	FILE		*tty = stdin;
	FILE		*out = stderr;
	int		fd, restore = 0;
	int		ok = -1;

	if (buflen < 2)
		return (-1);

	owned = fopen("/dev/tty", "r+");
	if (owned != NULL) {
		tty = owned;
		out = owned;
	}

	fd = fileno(tty);
	restore = tty_disable_echo(fd, &old);

	fputs(prompt, out);
	fflush(out);

	/* cppcheck-suppress nullPointerOutOfResources */
	if (fgets(buf, (int)buflen, tty) != NULL) {
		buf[strcspn(buf, "\r\n")] = '\0';
		ok = 0;
	}

	if (restore) {
		tcsetattr(fd, TCSAFLUSH, &old);
		if (ok == 0)
			fputc('\n', out);
	}
	if (owned != NULL)
		fclose(owned);
	return (ok);
}

static int
read_line(const char *prompt, char *buf, size_t buflen)
{
	fputs(prompt, stdout);
	fflush(stdout);
	if (fgets(buf, (int)buflen, stdin) == NULL)
		return (-1);
	buf[strcspn(buf, "\r\n")] = '\0';
	return (0);
}

static int
create_admin_prompt_username(const char *username_arg, char *username,
    size_t len)
{
	if (username_arg != NULL && username_arg[0] != '\0') {
		str_lcpy(username, username_arg, len);
		return (0);
	}
	return (read_line("Username: ", username, len));
}

static int
create_admin_read_passwords(char *password, size_t plen, char *confirm,
    size_t clen)
{
	if (read_secret("Password: ", password, plen) == -1 ||
	    read_secret("Confirm: ", confirm, clen) == -1) {
		fprintf(stderr, "could not read password\n");
		return (-1);
	}
	if (strcmp(password, confirm) != 0) {
		fprintf(stderr, "passwords do not match\n");
		return (-1);
	}
	if (strlen(password) < 8) {
		fprintf(stderr, "password must be at least 8 characters\n");
		return (-1);
	}
	return (0);
}

/* `cstars --create-admin [username]` - single admin bootstrap. */
static int
run_create_admin(const char *username_arg)
{
	char	username[NAME_MAX_LEN];
	char	password[256];
	char	confirm[256];
	int	rc;

	if (db_setup() == -1)
		fatal("database setup failed");

	if (admin_exists()) {
		fprintf(stderr, "admin account already exists\n");
		db_close();
		return (1);
	}

	if (create_admin_prompt_username(username_arg, username,
	    sizeof(username)) == -1) {
		db_close();
		return (1);
	}

	if (!v_admin_name(username)) {
		fprintf(stderr, "invalid username\n");
		db_close();
		return (1);
	}

	if (create_admin_read_passwords(password, sizeof(password), confirm,
	    sizeof(confirm)) == -1) {
		db_close();
		return (1);
	}

	rc = admin_create(username, password);
	if (rc == -2) {
		fprintf(stderr, "admin account already exists\n");
		db_close();
		return (1);
	}
	if (rc != 0) {
		fprintf(stderr, "could not create admin account\n");
		db_close();
		return (1);
	}

	printf("created user '%s'\n", username);
	db_close();
	return (0);
}

static int
run_swh_check(void)
{
	int	rc;

	if (db_setup() == -1)
		fatal("database setup failed");
	rc = swh_checker_run();
	db_close();
	return (rc);
}

static int
run_origin_check(void)
{
	int	rc;

	if (db_setup() == -1)
		fatal("database setup failed");
	rc = origin_checker_run();
	db_close();
	return (rc);
}

static ecewo_app_t *
serve_create_app(void)
{
	ecewo_app_t	*app;

	if (swh_init() == -1)
		fatal("curl_global_init failed");

	if ((app = ecewo_create()) == NULL)
		fatal("ecewo_create failed");

	if (ecewo_session_init(app) != 0)
		fatal("ecewo_session_init failed");

	if (ecewo_static_init() != 0)
		fatal("ecewo_static_init failed");

	if (templates_load(app, app_cfg.views_dir) == -1)
		fatal("could not load templates from %s", app_cfg.views_dir);

	if (i18n_load() == -1)
		fatal("could not load translations");

	if (install_helmet(app) != 0)
		fatal("ecewo_helmet_install failed");

	if (ecewo_use(app, NULL, ctx_middleware) != 0)
		fatal("could not register the session middleware");

	return (app);
}

static void
serve_mount_and_listen(ecewo_app_t *app)
{
	register_routes(app);

	/* After the routes: a mount also registers a wildcard beneath itself,
	 * and routes match in registration order. CSS/JS only -- no auth
	 * needed, so this isn't behind require_auth(). */
	if (ecewo_serve_static(app, "/public", app_cfg.public_dir, NULL) != 0)
		fatal("could not mount %s", app_cfg.public_dir);

	if (ecewo_atexit(app, on_shutdown, NULL) != 0)
		fatal("could not register the shutdown hook");

	ecewo_set_listen_address(app, app_cfg.bind);

	app_log(LOG_INFO, "%s %s listening on %s:%u", APP_NAME, APP_VERSION,
	    app_cfg.bind, app_cfg.port);

	if (ecewo_listen(app, app_cfg.port) != 0)
		fatal("could not listen on %s:%u", app_cfg.bind, app_cfg.port);
}

static int
run_serve(const char *prog)
{
	ecewo_app_t	*app;

	if (db_setup() == -1)
		fatal("database setup failed");

	category_seed_defaults();

	if (!admin_exists())
		app_log(LOG_WARNING,
		    "no admin yet - run: %s --create-admin", prog);

	app = serve_create_app();
	serve_mount_and_listen(app);
	return (0);
}

static int
cli_take_action(int *action, int option, const char *prog)
{
	if (*action != 0) {
		usage(prog);
		return (-1);
	}
	*action = option;
	return (0);
}

static int
cli_is_short_action(int option)
{
	return (option == 's' || option == 'c' || option == 'e' ||
	    option == 'i' || option == 'n');
}

/* Returns -2 to keep parsing, else an exit status for main(). */
static int
cli_handle_option(int option, struct optparse *options, const char *prog,
    int *action, const char **import_path)
{
	if (option == 'h') {
		usage(prog);
		return (0);
	}

	if (cli_is_short_action(option)) {
		if (cli_take_action(action, option, prog) == -1)
			return (1);
		if (option == 'i')
			*import_path = options->optarg;
		return (-2);
	}

	if (option == 0) {
		/* --swh-check (long-only; shortname 0). */
		if (cli_take_action(action, 'w', prog) == -1)
			return (1);
		return (-2);
	}

	if (option == 1) {
		/* --origin-check (long-only; shortname 1). */
		if (cli_take_action(action, 'o', prog) == -1)
			return (1);
		return (-2);
	}

	if (option == '?')
		fprintf(stderr, "%s\n", options->errmsg);
	usage(prog);
	return (1);
}

static int
cli_parse_options(struct optparse *options, const char *prog,
    int *action, const char **import_path)
{
	static const struct optparse_long longopts[] = {
		{"help",         'h', OPTPARSE_NONE},
		{"serve",        's', OPTPARSE_NONE},
		{"create-admin", 'c', OPTPARSE_NONE},
		{"swh-check",     0,  OPTPARSE_NONE},
		{"origin-check",  1,  OPTPARSE_NONE},
		{"export",       'e', OPTPARSE_NONE},
		{"import-sql",   'i', OPTPARSE_REQUIRED},
		{"init-db",      'n', OPTPARSE_NONE},
		{0, 0, 0},
	};
	int	option;

	while ((option = optparse_long(options, longopts, NULL)) != -1) {
		int	rc = cli_handle_option(option, options, prog, action,
		    import_path);

		if (rc != -2)
			return (rc);
	}
	return (-2);	/* continue to dispatch */
}

static int
cli_reject_extra_args(struct optparse *options, const char *prog)
{
	if (optparse_arg(options) != NULL) {
		usage(prog);
		return (1);
	}
	return (0);
}

/* Reject leftover argv, then run. Cognitive load lives in the helpers. */
static int
cli_run_after_reject(struct optparse *options, const char *prog,
    int (*fn)(void))
{
	if (cli_reject_extra_args(options, prog))
		return (1);
	return (fn());
}

static int
cli_run_serve(struct optparse *options, const char *prog)
{
	if (cli_reject_extra_args(options, prog))
		return (1);
	return (run_serve(prog));
}

static int
cli_run_create_admin(struct optparse *options, const char *prog)
{
	const char	*user = optparse_arg(options);

	if (cli_reject_extra_args(options, prog))
		return (1);
	return (run_create_admin(user));
}

static int
cli_run_export(struct optparse *options, const char *prog)
{
	const char	*dir = optparse_arg(options);

	if (cli_reject_extra_args(options, prog))
		return (1);
	return (run_export(dir != NULL ? dir : app_cfg.export_dir));
}

static int
cli_run_import(struct optparse *options, const char *prog,
    const char *import_path)
{
	if (import_path == NULL) {
		usage(prog);
		return (1);
	}
	if (cli_reject_extra_args(options, prog))
		return (1);
	return (run_import_sql(import_path));
}

static int
cli_dispatch(int action, struct optparse *options, const char *prog,
    const char *import_path)
{
	switch (action) {
	case 's':
		return (cli_run_serve(options, prog));
	case 'c':
		return (cli_run_create_admin(options, prog));
	case 'w':
		return (cli_run_after_reject(options, prog, run_swh_check));
	case 'o':
		return (cli_run_after_reject(options, prog, run_origin_check));
	case 'e':
		return (cli_run_export(options, prog));
	case 'i':
		return (cli_run_import(options, prog, import_path));
	case 'n':
		return (cli_run_after_reject(options, prog, run_init_db));
	default:
		usage(prog);
		return (1);
	}
}

int
main(int argc, char **argv)
{
	struct optparse	 options;
	const char	*prog = argv[0];
	const char	*import_path = NULL;
	int		 action = 0;
	int		 parse_rc;

	(void)argc;
	load_config();

	if (argv[1] == NULL) {
		usage(prog);
		return (1);
	}

	optparse_init(&options, argv);
	parse_rc = cli_parse_options(&options, prog, &action, &import_path);
	if (parse_rc != -2)
		return (parse_rc);

	return (cli_dispatch(action, &options, prog, import_path));
}
