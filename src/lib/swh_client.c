/*
 * cstars - Software Heritage API client.
 */

#include <curl/curl.h>

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

#include "app.h"
#include "helpers.h"
#include "strutil.h"
#include "swh.h"
#include "wbuf.h"
#include "xmalloc.h"

#define SWH_API_BASE	"https://archive.softwareheritage.org/api/1"

static size_t
curl_discard(char *ptr, size_t size, size_t nmemb, void *userdata)
{
	(void)ptr;
	(void)userdata;
	return (size * nmemb);
}

static const char *
header_skip_ws(const char *s)
{
	while (*s == ' ' || *s == '\t')
		s++;
	return (s);
}

static int
header_long_valid(const char *start, const char *end, long long v,
    long long lo, long long hi)
{
	if (end == start || errno == ERANGE || v < lo || v > hi ||
	    v > LONG_MAX)
		return (0);

	while (*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n')
		end++;
	return (*end == '\0');
}

/* Header values arrive with optional whitespace and a trailing CRLF. */
static int
header_long(const char *s, long long lo, long long hi, long *out)
{
	char		*end;
	long long	 v;

	s = header_skip_ws(s);
	errno = 0;
	v = strtoll(s, &end, 10);
	if (!header_long_valid(s, end, v, lo, hi))
		return (-1);

	*out = (long)v;
	return (0);
}

static const char *
header_value(const char *line, const char *name)
{
	size_t	n = strlen(name);

	if (strncasecmp(line, name, n) != 0)
		return (NULL);
	return (line + n);
}

/* Retry-After in delta-seconds. Ignored when X-RateLimit-Reset is already set. */
static void
apply_retry_after(struct swh_result *out, long secs)
{
	time_t	now;

	if (out->rate_reset != 0)
		return;

	now = time(NULL);
	if (now <= 0)
		return;
	if ((long long)secs > (long long)LONG_MAX - (long long)now)
		return;

	out->rate_reset = (long)now + secs;
}

static size_t
curl_header_cb(const char *buffer, size_t size, size_t nitems, void *userdata)
{
	struct swh_result	*out = userdata;
	size_t			 len = size * nitems;
	char			 line[256];
	const char		*value;
	long			 n;

	if (len >= sizeof(line))
		return (len);

	memcpy(line, buffer, len);
	line[len] = '\0';

	if ((value = header_value(line, "x-ratelimit-remaining:")) != NULL) {
		if (header_long(value, 0, 1000000LL, &n) == 0)
			out->rate_remaining = n;
	} else if ((value = header_value(line, "x-ratelimit-reset:")) != NULL) {
		if (header_long(value, 0, 4102444800LL, &n) == 0)
			out->rate_reset = n;
	} else if ((value = header_value(line, "retry-after:")) != NULL) {
		if (header_long(value, 0, 86400LL, &n) == 0)
			apply_retry_after(out, n);
	}

	return (len);
}

/* Reused across every call: a fresh handle per request would mean a fresh
 * TCP+TLS handshake to the same SWH host every time. */
static CURL *swh_curl;

int
swh_init(void)
{
	if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK)
		return (-1);

	return ((swh_curl = curl_easy_init()) != NULL ? 0 : -1);
}

void
swh_cleanup(void)
{
	if (swh_curl != NULL)
		curl_easy_cleanup(swh_curl);
	swh_curl = NULL;
	curl_global_cleanup();
}

static int
swh_build_request_url(const char *original_url, char *url, size_t url_sz,
    char *err, size_t err_sz)
{
	char	*encoded;

	encoded = curl_easy_escape(swh_curl, original_url, 0);
	if (encoded == NULL) {
		str_lcpy(err, "request setup failed", err_sz);
		return (-1);
	}

	if (snprintf(url, url_sz, "%s/origin/%s/get/", SWH_API_BASE,
	    encoded) >= (int)url_sz) {
		curl_free(encoded);
		str_lcpy(err, "request setup failed", err_sz);
		return (-1);
	}
	curl_free(encoded);
	return (0);
}

static int
swh_interpret_http(long http_status, struct swh_result *out)
{
	out->http_status = http_status;

	if (http_status == 200) {
		out->status = SWH_STATUS_ARCHIVED;
		return (0);
	}

	if (http_status == 404) {
		out->status = SWH_STATUS_NOT_FOUND;
		return (0);
	}

	if (http_status == 0)
		str_lcpy(out->error, "empty response", sizeof(out->error));
	else if (http_status == 403)
		str_lcpy(out->error, "forbidden", sizeof(out->error));
	else if (http_status == 429)
		str_lcpy(out->error, "rate limited", sizeof(out->error));
	else if (http_status >= 500)
		str_lcpy(out->error, "server error", sizeof(out->error));
	else
		str_lcpy(out->error, "unexpected status", sizeof(out->error));

	/* 429, 5xx, etc: no definitive answer, caller retries later. */
	return (-1);
}

int
swh_check_origin(const char *original_url, const char *bearer_token,
    struct swh_result *out)
{
	struct curl_slist	*headers = NULL;
	char			 url[URL_MAX_LEN * 3];
	long			 http_status = 0;
	CURLcode		 rc;

	out->status = SWH_STATUS_UNKNOWN;
	out->http_status = 0;
	out->rate_remaining = -1;
	out->rate_reset = 0;
	out->error[0] = '\0';

	if (swh_build_request_url(original_url, url, sizeof(url),
	    out->error, sizeof(out->error)) == -1)
		return (-1);

	if (bearer_token != NULL && bearer_token[0] != '\0') {
		char	authhdr[SWH_TOKEN_LEN + 32];

		snprintf(authhdr, sizeof(authhdr), "Authorization: Bearer %s",
		    bearer_token);
		headers = curl_slist_append(headers, authhdr);
	}

	curl_easy_setopt(swh_curl, CURLOPT_URL, url);
	curl_easy_setopt(swh_curl, CURLOPT_HTTPHEADER, headers);
	curl_easy_setopt(swh_curl, CURLOPT_WRITEFUNCTION, curl_discard);
	curl_easy_setopt(swh_curl, CURLOPT_HEADERFUNCTION,
	    (curl_write_callback)curl_header_cb);
	curl_easy_setopt(swh_curl, CURLOPT_HEADERDATA, out);
	curl_easy_setopt(swh_curl, CURLOPT_USERAGENT, APP_NAME "/" APP_VERSION);
	curl_easy_setopt(swh_curl, CURLOPT_TIMEOUT, 30L);
	curl_easy_setopt(swh_curl, CURLOPT_FOLLOWLOCATION, 1L);

	rc = curl_easy_perform(swh_curl);

	if (rc == CURLE_OK)
		curl_easy_getinfo(swh_curl, CURLINFO_RESPONSE_CODE, &http_status);

	curl_slist_free_all(headers);

	if (rc != CURLE_OK) {
		str_lcpy(out->error, curl_easy_strerror(rc), sizeof(out->error));
		return (-1);
	}

	return (swh_interpret_http(http_status, out));
}
