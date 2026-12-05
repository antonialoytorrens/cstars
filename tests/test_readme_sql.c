/* README/SQL render, export, and import tests */
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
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
	TEST_ASSERT_NOT_NULL(mkdtemp(g_tmpdir));
	chdir(g_tmpdir);
	str_lcpy(app_cfg.export_dir, g_tmpdir, sizeof(app_cfg.export_dir));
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
seed_sample(void)
{
	struct source s;
	struct category c;

	memset(&c, 0, sizeof(c));
	str_lcpy(c.slug, "tools", sizeof(c.slug));
	str_lcpy(c.name, "Tools", sizeof(c.name));
	str_lcpy(c.color, "#112233", sizeof(c.color));
	TEST_ASSERT_EQUAL_INT(0, category_write(&c));

	memset(&s, 0, sizeof(s));
	str_lcpy(s.original_url, "https://github.com/u/r", sizeof(s.original_url));
	store_slugify_url(s.original_url, s.slug, sizeof(s.slug));
	s.created_at = s.updated_at = 1000;
	source_add_category(&s, "tools");
	TEST_ASSERT_EQUAL_INT(0, source_write(&s));
	TEST_ASSERT_EQUAL_INT(0,
	    swh_cache_set(s.original_url, SWH_STATUS_ARCHIVED, 1000, 1));
	TEST_ASSERT_EQUAL_INT(0,
	    origin_cache_set(s.original_url, ORIGIN_STATUS_ALIVE, 1000, 1));
}

static void
test_sql_contains_tables(void)
{
	char *sql;

	seed_sample();
	sql = readme_render_sql();
	TEST_ASSERT_NOT_NULL(sql);
	TEST_ASSERT_NOT_NULL(strstr(sql, "INSERT INTO categories"));
	TEST_ASSERT_NOT_NULL(strstr(sql, "INSERT INTO sources"));
	TEST_ASSERT_NOT_NULL(strstr(sql, "INSERT INTO source_categories"));
	TEST_ASSERT_NOT_NULL(strstr(sql, "INSERT INTO swh_cache"));
	TEST_ASSERT_NOT_NULL(strstr(sql, "INSERT INTO origin_cache"));
	free(sql);
}

static void
test_readme_render_markdown(void)
{
	char *md;
	struct source s;

	seed_sample();

	memset(&s, 0, sizeof(s));
	str_lcpy(s.original_url, "https://github.com/u/missing",
	    sizeof(s.original_url));
	store_slugify_url(s.original_url, s.slug, sizeof(s.slug));
	str_lcpy(s.description, "desc", sizeof(s.description));
	s.created_at = s.updated_at = 1000;
	source_add_category(&s, "tools");
	TEST_ASSERT_EQUAL_INT(0, source_write(&s));
	TEST_ASSERT_EQUAL_INT(0,
	    swh_cache_set(s.original_url, SWH_STATUS_NOT_FOUND, 1000, 2));

	memset(&s, 0, sizeof(s));
	str_lcpy(s.original_url, "https://github.com/u/unchecked",
	    sizeof(s.original_url));
	store_slugify_url(s.original_url, s.slug, sizeof(s.slug));
	s.created_at = s.updated_at = 1000;
	source_add_category(&s, "tools");
	TEST_ASSERT_EQUAL_INT(0, source_write(&s));

	md = readme_render();
	TEST_ASSERT_NOT_NULL(md);
	TEST_ASSERT_NOT_NULL(strstr(md, "# Awesome Mirrors"));
	TEST_ASSERT_NOT_NULL(strstr(md, "Tools"));
	TEST_ASSERT_NOT_NULL(strstr(md, "github.com/u/r"));
	TEST_ASSERT_NOT_NULL(strstr(md, "Archived in Software Heritage"));
	TEST_ASSERT_NOT_NULL(strstr(md, "Not found in Software Heritage"));
	TEST_ASSERT_NOT_NULL(strstr(md, "Not checked yet"));
	free(md);
}

static void
test_readme_write_and_import(void)
{
	char path[256];
	char *sql;
	struct source s;

	seed_sample();
	TEST_ASSERT_EQUAL_INT(0, readme_write_exports(g_tmpdir));
	snprintf(path, sizeof(path), "%s/%s", g_tmpdir, EXPORT_MD_NAME);
	TEST_ASSERT_EQUAL_INT(0, access(path, R_OK));
	snprintf(path, sizeof(path), "%s/%s", g_tmpdir, EXPORT_SQL_NAME);
	TEST_ASSERT_EQUAL_INT(0, access(path, R_OK));

	sql = readme_render_sql();
	TEST_ASSERT_NOT_NULL(sql);
	{
		FILE *fp = fopen("roundtrip.sql", "w");

		TEST_ASSERT_NOT_NULL(fp);
		fputs(sql, fp);
		fclose(fp);
	}
	free(sql);

	TEST_ASSERT_EQUAL_INT(0, source_delete("github-com-u-r"));
	TEST_ASSERT_EQUAL_INT(-1, source_read("github-com-u-r", &s));
	TEST_ASSERT_EQUAL_INT(0, readme_import_sql("roundtrip.sql"));
	TEST_ASSERT_EQUAL_INT(0, source_read("github-com-u-r", &s));
}

int
main(void)
{
	UNITY_BEGIN();
	RUN_TEST(test_sql_contains_tables);
	RUN_TEST(test_readme_render_markdown);
	RUN_TEST(test_readme_write_and_import);
	return UNITY_END();
}
