/* Tests for src/models/origin_cache.c (requires tmpdir fixture) */

#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "unity.h"
#include "app.h"
#include "db.h"
#include "models.h"

static char g_orig_cwd[4096];
static char g_tmpdir[64];

struct app_config app_cfg = {
	.database = DEFAULT_DATABASE,
};

void setUp(void)
{
	getcwd(g_orig_cwd, sizeof(g_orig_cwd));
	strcpy(g_tmpdir, "/tmp/ms-origin-XXXXXX");
	mkdtemp(g_tmpdir);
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

static void test_origin_get_missing(void)
{
	int status = ORIGIN_STATUS_ALIVE;
	time_t checked_at = 99;
	unsigned check_count = 7;

	TEST_ASSERT_EQUAL_INT(-1,
	    origin_cache_get("https://example.com", &status, &checked_at,
	    &check_count));
	TEST_ASSERT_EQUAL_INT(ORIGIN_STATUS_UNKNOWN, status);
	TEST_ASSERT_EQUAL_INT64(0, (long long)checked_at);
	TEST_ASSERT_EQUAL_UINT(0, check_count);
}

static void test_origin_set_then_get(void)
{
	int status;
	time_t checked_at;
	unsigned check_count;
	const char *url = "https://github.com/user/repo";
	time_t ts = 1700000000;

	TEST_ASSERT_EQUAL_INT(0,
	    origin_cache_set(url, ORIGIN_STATUS_ALIVE, ts, 3));
	TEST_ASSERT_EQUAL_INT(0,
	    origin_cache_get(url, &status, &checked_at, &check_count));
	TEST_ASSERT_EQUAL_INT(ORIGIN_STATUS_ALIVE, status);
	TEST_ASSERT_EQUAL_INT64((long long)ts, (long long)checked_at);
	TEST_ASSERT_EQUAL_UINT(3, check_count);
}

static void test_origin_set_updates(void)
{
	int status;
	time_t checked_at;
	unsigned check_count;
	const char *url = "https://github.com/user/repo";

	origin_cache_set(url, ORIGIN_STATUS_ALIVE, 1000, 2);
	origin_cache_set(url, ORIGIN_STATUS_GONE, 2000, 0);

	TEST_ASSERT_EQUAL_INT(0,
	    origin_cache_get(url, &status, &checked_at, &check_count));
	TEST_ASSERT_EQUAL_INT(ORIGIN_STATUS_GONE, status);
	TEST_ASSERT_EQUAL_INT64(2000, (long long)checked_at);
	TEST_ASSERT_EQUAL_UINT(0, check_count);
}

int main(void)
{
	UNITY_BEGIN();
	RUN_TEST(test_origin_get_missing);
	RUN_TEST(test_origin_set_then_get);
	RUN_TEST(test_origin_set_updates);
	return UNITY_END();
}
