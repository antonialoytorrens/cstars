/*
 * cstars - session/auth and CSRF middleware.
 */

#ifndef CSTARS_MIDDLEWARE_H
#define CSTARS_MIDDLEWARE_H

#include "ecewo.h"

#include "app.h"
#include "form.h"

/** Global middleware: resolves the session cookie once per request. */
void		 ctx_middleware(ecewo_request_t *, ecewo_response_t *,
		    ecewo_next_t);

/** Return per-request context, creating it if needed. */
struct req_ctx	*ctx_get(ecewo_request_t *);
/** ctx_authed. */
int		 ctx_authed(ecewo_request_t *);
/** ctx_user. */
const char	*ctx_user(ecewo_request_t *);
/** ctx_lang. */
const char	*ctx_lang(ecewo_request_t *);

/**
 * Redirect to /login unless the request is authenticated.
 * GET /cstars.md and GET /cstars.sql skip this when CSTARS_PUBLIC_EXPORT
 * is on (the default); /public stays static and unauthenticated.
 */
int		 require_auth(ecewo_request_t *, ecewo_response_t *);

/** auth_login. */
void		 auth_login(ecewo_request_t *, ecewo_response_t *,
		    const struct admin *);
/** auth_logout. */
void		 auth_logout(ecewo_request_t *, ecewo_response_t *);

/** ----------------------------------------------------------------- csrf */

/** csrf_token. */
const char	*csrf_token(ecewo_request_t *);
/** csrf_verify. */
int		 csrf_verify(ecewo_request_t *, const struct form *);

/**
 * Parse the request body into @p form and verify CSRF.
 * On failure frees @p form, sends 403, and returns -1.
 * @return 0 on success.
 */
/** form_parse_csrf. */
int		 form_parse_csrf(ecewo_request_t *, ecewo_response_t *,
		    struct form *, const char *lang);

#endif /* !CSTARS_MIDDLEWARE_H */
