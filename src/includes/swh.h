/*
 * cstars - Software Heritage API client (libcurl).
 * A single per-origin check: GET /api/1/origin/<url>/get/. There is no bulk
 * "is this known" endpoint. Rate limit is read back from the response
 * headers rather than assumed, so the caller can throttle adaptively
 * whether it is authenticated or not.
 */

#ifndef CSTARS_SWH_H
#define CSTARS_SWH_H

#define SWH_ERROR_LEN	160

struct swh_result {
	int	status;		/* SWH_STATUS_ARCHIVED or SWH_STATUS_NOT_FOUND */
	long	http_status;	/* 0 if the server sent no status line */
	long	rate_remaining;	/* -1 if the header was absent */
	long	rate_reset;	/* unix time; 0 if the header was absent */
	char	error[SWH_ERROR_LEN]; /* curl/setup message; empty on HTTP */
};

/** swh_init. */
int	swh_init(void);
/** swh_cleanup. */
void	swh_cleanup(void);

/**
 * `bearer_token` may be NULL for an unauthenticated request. Returns 0 on
 * any definitive answer (archived or not), -1 otherwise. On -1, `http_status`
 * is the API code (0 if none) and `error` is set for curl/setup failures.
 * The caller should retry later and must not record a result.
 */
/** swh_check_origin. */
int	swh_check_origin(const char *original_url, const char *bearer_token,
	    struct swh_result *out);

#endif /* !CSTARS_SWH_H */
