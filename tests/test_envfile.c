/* Tests for src/lib/envfile.c */

#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "unity.h"
#include "envfile.h"

static char g_orig_cwd[4096];
static char g_tmpdir[64];
static char g_path[128];

void setUp(void)
{
	getcwd(g_orig_cwd, sizeof(g_orig_cwd));
	strcpy(g_tmpdir, "/tmp/ms-env-XXXXXX");
	TEST_ASSERT_NOT_NULL(mkdtemp(g_tmpdir));
	chdir(g_tmpdir);
	snprintf(g_path, sizeof(g_path), "%s/env.conf", g_tmpdir);
	unsetenv("CSTARS_ENVFILE_TEST_A");
	unsetenv("CSTARS_ENVFILE_TEST_B");
	unsetenv("CSTARS_ENVFILE_TEST_KEEP");
}

void tearDown(void)
{
	char cmd[128];

	chdir(g_orig_cwd);
	snprintf(cmd, sizeof(cmd), "rm -rf %s", g_tmpdir);
	system(cmd);
}

static void
write_file(const char *contents)
{
	FILE	*fp = fopen(g_path, "w");

	TEST_ASSERT_NOT_NULL(fp);
	fputs(contents, fp);
	fclose(fp);
}

static void
test_missing_file_is_ok(void)
{
	load_env_file("/tmp/definitely-missing-cstars-env-12345");
	TEST_PASS();
}

static void
test_loads_key_value(void)
{
	write_file("CSTARS_ENVFILE_TEST_A=hello\nCSTARS_ENVFILE_TEST_B=world\n");
	load_env_file(g_path);
	TEST_ASSERT_EQUAL_STRING("hello", getenv("CSTARS_ENVFILE_TEST_A"));
	TEST_ASSERT_EQUAL_STRING("world", getenv("CSTARS_ENVFILE_TEST_B"));
}

static void
test_skips_comments_and_blanks(void)
{
	write_file("\n# comment\nCSTARS_ENVFILE_TEST_A=x\n\n");
	load_env_file(g_path);
	TEST_ASSERT_EQUAL_STRING("x", getenv("CSTARS_ENVFILE_TEST_A"));
}

static void
test_skips_invalid_lines(void)
{
	write_file("NOEQUALS\n=leading\nCSTARS_ENVFILE_TEST_A=ok\n");
	load_env_file(g_path);
	TEST_ASSERT_EQUAL_STRING("ok", getenv("CSTARS_ENVFILE_TEST_A"));
}

static void
test_does_not_clobber_existing(void)
{
	setenv("CSTARS_ENVFILE_TEST_KEEP", "original", 1);
	write_file("CSTARS_ENVFILE_TEST_KEEP=newvalue\n");
	load_env_file(g_path);
	TEST_ASSERT_EQUAL_STRING("original", getenv("CSTARS_ENVFILE_TEST_KEEP"));
}

static void
test_loads_long_value(void)
{
	char	val[4097];
	FILE	*fp;

	memset(val, 'a', 4096);
	val[4096] = '\0';
	fp = fopen(g_path, "w");
	TEST_ASSERT_NOT_NULL(fp);
	fputs("CSTARS_ENVFILE_TEST_A=", fp);
	fputs(val, fp);
	fputc('\n', fp);
	fclose(fp);
	load_env_file(g_path);
	TEST_ASSERT_EQUAL_STRING(val, getenv("CSTARS_ENVFILE_TEST_A"));
}

int
main(void)
{
	UNITY_BEGIN();
	RUN_TEST(test_missing_file_is_ok);
	RUN_TEST(test_loads_key_value);
	RUN_TEST(test_skips_comments_and_blanks);
	RUN_TEST(test_skips_invalid_lines);
	RUN_TEST(test_does_not_clobber_existing);
	RUN_TEST(test_loads_long_value);
	return UNITY_END();
}
