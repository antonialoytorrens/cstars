/* Tests for src/lib/url_set.c */

#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "unity.h"
#include "app.h"
#include "db.h"
#include "models.h"
#include "strutil.h"
#include "url_set.h"

static char g_orig_cwd[4096];
static char g_tmpdir[64];

struct app_config app_cfg = {
	.database = DEFAULT_DATABASE,
};

void setUp(void)
{
	getcwd(g_orig_cwd, sizeof(g_orig_cwd));
	strcpy(g_tmpdir, "/tmp/ms-urlset-XXXXXX");
	TEST_ASSERT_NOT_NULL(mkdtemp(g_tmpdir));
	chdir(g_tmpdir);
	if (db_setup() != 0)
		TEST_FAIL_MESSAGE("db_setup failed");
}

void tearDown(void)
{
	char cmd[128];

	db_close();
	chdir(g_orig_cwd);
	snprintf(cmd, sizeof(cmd), "rm -rf %s", g_tmpdir);
	system(cmd);
}

static void
test_add_unique_and_dedupe(void)
{
	struct url_set set;

	memset(&set, 0, sizeof(set));
	url_set_add(&set, "https://a.example/x");
	url_set_add(&set, "https://b.example/y");
	url_set_add(&set, "https://a.example/x");
	TEST_ASSERT_EQUAL_size_t(2, set.count);
	TEST_ASSERT_EQUAL_STRING("https://a.example/x", set.urls[0]);
	TEST_ASSERT_EQUAL_STRING("https://b.example/y", set.urls[1]);
	url_set_free(&set);
	TEST_ASSERT_NULL(set.urls);
	TEST_ASSERT_EQUAL_size_t(0, set.count);
}

static void
test_collect_sources(void)
{
	struct url_set set;
	struct source s;

	memset(&s, 0, sizeof(s));
	str_lcpy(s.slug, "demo", sizeof(s.slug));
	str_lcpy(s.original_url, "https://example.com/demo.git",
	    sizeof(s.original_url));
	s.created_at = s.updated_at = 1;
	TEST_ASSERT_EQUAL_INT(0, source_write(&s));

	memset(&s, 0, sizeof(s));
	str_lcpy(s.slug, "other", sizeof(s.slug));
	str_lcpy(s.original_url, "https://example.com/other.git",
	    sizeof(s.original_url));
	s.created_at = s.updated_at = 1;
	TEST_ASSERT_EQUAL_INT(0, source_write(&s));

	memset(&set, 0, sizeof(set));
	url_set_collect_sources(&set);
	TEST_ASSERT_EQUAL_size_t(2, set.count);
	url_set_free(&set);
}

int
main(void)
{
	UNITY_BEGIN();
	RUN_TEST(test_add_unique_and_dedupe);
	RUN_TEST(test_collect_sources);
	return UNITY_END();
}
