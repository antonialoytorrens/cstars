/*
 * cstars - upstream Git remote probe (libgit2).
 */

#ifndef CSTARS_ORIGIN_H
#define CSTARS_ORIGIN_H

#define ORIGIN_ERROR_LEN	512

struct origin_result {
	int	status;		/* ORIGIN_STATUS_ALIVE or ORIGIN_STATUS_GONE */
	char	error[ORIGIN_ERROR_LEN]; /* libgit2 message; empty on success */
};

/** origin_probe_init. */
int	origin_probe_init(void);
/** origin_probe_cleanup. */
void	origin_probe_cleanup(void);

/**
 * Connect and list refs (ls-remote). Returns 0 on a definitive answer
 * (alive/gone), -1 on transport/ambiguous failure (do not cache as gone).
 * On -1, `error` holds the libgit2 message or a short fallback.
 */
/** origin_probe. */
int	origin_probe(const char *original_url, struct origin_result *out);

#endif /* !CSTARS_ORIGIN_H */
