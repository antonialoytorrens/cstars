/* cstars - login/logout. No /register route: single seeded admin. */

#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "ecewo.h"
#include "ecewo-cookie.h"
#include "ecewo-session.h"

#include "app.h"
#include "controllers.h"
#include "form.h"
#include "helpers.h"
#include "i18n.h"
#include "middleware.h"
#include "models.h"
#include "views.h"

#define LOGIN_RATE_MAX		10
#define LOGIN_RATE_WINDOW_SEC	60

static time_t	login_hits[LOGIN_RATE_MAX];
static size_t	login_hit_count;

static int
login_rate_limited(void)
{
	time_t	now = time(NULL);
	size_t	i, kept = 0;

	for (i = 0; i < login_hit_count; i++) {
		if (now - login_hits[i] < LOGIN_RATE_WINDOW_SEC)
			login_hits[kept++] = login_hits[i];
	}
	login_hit_count = kept;

	if (login_hit_count >= LOGIN_RATE_MAX)
		return (1);

	login_hits[login_hit_count++] = now;
	return (0);
}

/* Guest session so /login can embed and verify a CSRF token. */
static void
ensure_guest_session(ecewo_request_t *req, ecewo_response_t *res)
{
	struct req_ctx		*ctx;
	ecewo_session_t		*sess;
	ecewo_cookie_options_t	*opts;
	char			 csrf[TOKEN_HEX_LEN];

	ctx = ctx_get(req);
	if (ctx->sess != NULL) {
		const char	*existing;

		existing = ecewo_session_get((ecewo_session_t *)ctx->sess,
		    "csrf", ecewo_req_arena(req));
		if (existing != NULL && existing[0] != '\0')
			return;
	}

	sess = ecewo_session_create(ecewo_req_app(req), SESSION_TTL);
	if (sess == NULL)
		return;

	token_generate(csrf, sizeof(csrf));
	ecewo_session_set(sess, "csrf", csrf);
	ctx->sess = (struct ecewo_session_s *)sess;

	if ((opts = ecewo_cookie_options_new()) != NULL) {
		ecewo_cookie_options_set_path(opts, "/");
		ecewo_cookie_options_set_max_age(opts, SESSION_TTL);
		ecewo_cookie_options_set_http_only(opts, 1);
		ecewo_cookie_options_set_same_site(opts,
		    ECEWO_COOKIE_SAMESITE_LAX);
		ecewo_cookie_options_set_secure(opts,
		    app_cfg.tls_enabled ? 1 : 0);
		ecewo_session_send(res, sess, opts);
		ecewo_cookie_options_free(opts);
	}
}

void
route_login_get(ecewo_request_t *req, ecewo_response_t *res)
{
	struct view	*v;

	if (ctx_authed(req)) {
		view_redirect(res, "/");
		return;
	}

	ensure_guest_session(req, res);

	v = view_new("login.html");
	view_title(v, i18n_t(ctx_lang(req), "login.title"));
	view_set(v, "NEXT", ecewo_query(req, "next"));
	view_set(v, "ERROR", "");
	view_render(req, res, ECEWO_OK, v);
}

void
route_login_post(ecewo_request_t *req, ecewo_response_t *res)
{
	struct form	form;
	struct admin	a;
	const char	*name, *password, *next, *lang;

	lang = ctx_lang(req);

	if (login_rate_limited()) {
		view_error(req, res, ECEWO_TOO_MANY_REQUESTS,
		    i18n_t(lang, "login.error_rate_limited"));
		return;
	}

	if (form_parse(&form, ecewo_req_body(req), ecewo_req_body_len(req)) == -1 ||
	    !csrf_verify(req, &form)) {
		form_free(&form);
		view_error(req, res, ECEWO_FORBIDDEN,
		    i18n_t(lang, "errors.bad_request"));
		return;
	}

	name = form_get(&form, "username");
	if (name == NULL)
		name = form_get(&form, "name");
	password = form_get(&form, "password");
	next = form_get(&form, "next");

	if (name == NULL || password == NULL ||
	    admin_verify(name, password, &a) == -1) {
		struct view	*v;

		form_free(&form);
		ensure_guest_session(req, res);
		v = view_new("login.html");
		view_title(v, i18n_t(lang, "login.title"));
		view_set(v, "NEXT", next);
		view_set(v, "ERROR", i18n_t(lang, "login.error_invalid"));
		view_render(req, res, ECEWO_UNAUTHORIZED, v);
		return;
	}

	auth_login(req, res, &a);

	view_redirect(res, url_is_safe_next(next) ? next : "/");
	form_free(&form);
}

void
route_logout(ecewo_request_t *req, ecewo_response_t *res)
{
	auth_logout(req, res);
	view_redirect(res, "/login");
}
