/*
 * cstars - upstream Git remote probe (libgit2).
 */

#ifndef CSTARS_ORIGIN_H
#define CSTARS_ORIGIN_H

#define ORIGIN_ERROR_LEN	512

/** Result of one upstream origin probe. */
struct origin_result {
	/** ORIGIN_STATUS_ALIVE or ORIGIN_STATUS_GONE. */
	int	status;
	/** libgit2 message; empty on success. */
	char	error[ORIGIN_ERROR_LEN];
};

/** Initialize libgit2 for origin probes. */
int	origin_probe_init(void);
/** Shut down libgit2 after origin probes. */
void	origin_probe_cleanup(void);

/**
 * Connect and list refs (ls-remote). Returns 0 on a definitive answer
 * (alive/gone), -1 on transport/ambiguous failure (do not cache as gone).
 * On -1, `error` holds the libgit2 message or a short fallback.
 */
int	origin_probe(const char *original_url, struct origin_result *out);

#endif /* !CSTARS_ORIGIN_H */
