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

/** Result of one Software Heritage origin lookup. */
struct swh_result {
	/** SWH_STATUS_ARCHIVED or SWH_STATUS_NOT_FOUND. */
	int	status;
	/** HTTP status; 0 if the server sent no status line. */
	long	http_status;
	/** Remaining requests; -1 if the header was absent. */
	long	rate_remaining;
	/** Unix reset time; 0 if the header was absent. */
	long	rate_reset;
	/** curl/setup message; empty on a normal HTTP answer. */
	char	error[SWH_ERROR_LEN];
};

/** Initialize libcurl for SWH requests. */
int	swh_init(void);
/** Tear down the shared curl handle and global curl state. */
void	swh_cleanup(void);

/**
 * `bearer_token` may be NULL for an unauthenticated request. Returns 0 on
 * any definitive answer (archived or not), -1 otherwise. On -1, `http_status`
 * is the API code (0 if none) and `error` is set for curl/setup failures.
 * The caller should retry later and must not record a result.
 */
int	swh_check_origin(const char *original_url, const char *bearer_token,
	    struct swh_result *out);

#endif /* !CSTARS_SWH_H */
