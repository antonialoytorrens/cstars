/* Roundtrip smoke: render SQL contains expected tables */
#define _POSIX_C_SOURCE 200809L
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "unity.h"
#include "app.h"
#include "db.h"
#include "models.h"
#include "readme.h"
#include "strutil.h"

static char g_orig_cwd[4096];
static char g_tmpdir[64];

struct app_config app_cfg = {
	.database = DEFAULT_DATABASE,
};

void setUp(void)
{
	getcwd(g_orig_cwd, sizeof(g_orig_cwd));
	strcpy(g_tmpdir, "/tmp/ms-sql-XXXXXX");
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

static void test_sql_contains_tables(void)
{
	struct source s;
	struct category c;
	char *sql;

	memset(&c, 0, sizeof(c));
	str_lcpy(c.slug, "tools", sizeof(c.slug));
	str_lcpy(c.name, "Tools", sizeof(c.name));
	str_lcpy(c.color, "#112233", sizeof(c.color));
	category_write(&c);

	memset(&s, 0, sizeof(s));
	str_lcpy(s.original_url, "https://github.com/u/r", sizeof(s.original_url));
	store_slugify_url(s.original_url, s.slug, sizeof(s.slug));
	s.created_at = s.updated_at = 1000;
	source_add_category(&s, "tools");
	source_write(&s);

	sql = readme_render_sql();
	TEST_ASSERT_NOT_NULL(sql);
	TEST_ASSERT_NOT_NULL(strstr(sql, "INSERT INTO categories"));
	TEST_ASSERT_NOT_NULL(strstr(sql, "INSERT INTO sources"));
	TEST_ASSERT_NOT_NULL(strstr(sql, "INSERT INTO source_categories"));
	free(sql);
}

int main(void)
{
	UNITY_BEGIN();
	RUN_TEST(test_sql_contains_tables);
	return UNITY_END();
}
