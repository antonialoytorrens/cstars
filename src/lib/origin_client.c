/*
 * cstars - upstream Git remote probe via libgit2 (ls-remote equivalent).
 */

#include <git2.h>

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "origin.h"
#include "strutil.h"

#define ORIGIN_TIMEOUT_MS	30000

/*
 * Hosting sites often answer missing public repos with 401 and a
 * generic auth error (anti-enumeration). For anonymous probes of
 * curated public upstreams, treat that like gone.
 */
static const char *const gone_substrings[] = {
	"404",
	"not found",
	"does not exist",
	"couldn't find",
	"could not find",
	"no such",
	"repository not found",
	"authentication required but no callback set",
	"authentication failed",
	"unauthorized",
};

static int
error_looks_gone(void)
{
	const git_error	*err = git_error_last();
	const char	*m;
	size_t		 i;
	char		 lower[512];

	if (err == NULL || err->message == NULL)
		return (0);

	m = err->message;
	for (i = 0; i < sizeof(lower) - 1 && m[i] != '\0'; i++)
		lower[i] = (char)tolower((unsigned char)m[i]);
	lower[i] = '\0';

	for (i = 0; i < sizeof(gone_substrings) / sizeof(gone_substrings[0]);
	    i++) {
		if (strstr(lower, gone_substrings[i]) != NULL)
			return (1);
	}

	return (0);
}

static void
origin_set_error(struct origin_result *out, int rc)
{
	const git_error	*err = git_error_last();

	if (err != NULL && err->message != NULL && err->message[0] != '\0') {
		size_t	i;

		str_lcpy(out->error, err->message, sizeof(out->error));
		for (i = 0; out->error[i] != '\0'; i++) {
			if (out->error[i] == '\n' || out->error[i] == '\r')
				out->error[i] = ' ';
		}
		return;
	}

	snprintf(out->error, sizeof(out->error), "libgit2 error %d", rc);
}

/* Shared gone/error path for create/connect/ls failures. */
static int
origin_handle_git_error(git_remote *remote, int disconnect, int rc,
    struct origin_result *out)
{
	int	gone = error_looks_gone();

	if (!gone)
		origin_set_error(out, rc);
	if (disconnect)
		git_remote_disconnect(remote);
	if (remote != NULL)
		git_remote_free(remote);
	if (gone) {
		out->status = ORIGIN_STATUS_GONE;
		return (0);
	}
	return (-1);
}

int
origin_probe_init(void)
{
	if (git_libgit2_init() < 0)
		return (-1);

	git_libgit2_opts(GIT_OPT_SET_SERVER_CONNECT_TIMEOUT, ORIGIN_TIMEOUT_MS);
	git_libgit2_opts(GIT_OPT_SET_SERVER_TIMEOUT, ORIGIN_TIMEOUT_MS);
	return (0);
}

void
origin_probe_cleanup(void)
{
	git_libgit2_shutdown();
}

int
origin_probe(const char *original_url, struct origin_result *out)
{
	git_remote			*remote = NULL;
	const git_remote_head		**heads = NULL;
	size_t				 nheads = 0;
	int				 rc;

	out->status = ORIGIN_STATUS_UNKNOWN;
	out->error[0] = '\0';

	if (original_url == NULL || original_url[0] == '\0') {
		str_lcpy(out->error, "empty url", sizeof(out->error));
		return (-1);
	}

	rc = git_remote_create_detached(&remote, original_url);
	if (rc < 0)
		return (origin_handle_git_error(NULL, 0, rc, out));

	rc = git_remote_connect(remote, GIT_DIRECTION_FETCH, NULL, NULL, NULL);
	if (rc < 0)
		return (origin_handle_git_error(remote, 0, rc, out));

	rc = git_remote_ls(&heads, &nheads, remote);
	if (rc < 0)
		return (origin_handle_git_error(remote, 1, rc, out));

	git_remote_disconnect(remote);
	git_remote_free(remote);

	/* Reachable remote (may have zero refs if empty). */
	(void)nheads;
	out->status = ORIGIN_STATUS_ALIVE;
	return (0);
}
