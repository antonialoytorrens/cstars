/*
 * cstars - upstream Git remote probe (libgit2).
 */

#ifndef CSTARS_ORIGIN_H
#define CSTARS_ORIGIN_H

struct origin_result {
	int	status;		/* ORIGIN_STATUS_ALIVE or ORIGIN_STATUS_GONE */
};

int	origin_probe_init(void);
void	origin_probe_cleanup(void);

/*
 * Connect and list refs (ls-remote). Returns 0 on a definitive answer
 * (alive/gone), -1 on transport/ambiguous failure (do not cache as gone).
 */
int	origin_probe(const char *original_url, struct origin_result *out);

#endif /* !CSTARS_ORIGIN_H */
