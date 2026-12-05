/* Tests for src/lib/xmalloc.c success paths and app_log. */

#include <stdlib.h>
#include <string.h>

#include "unity.h"
#include "xmalloc.h"

void setUp(void) {}
void tearDown(void) {}

static void
test_xmalloc_zero_size(void)
{
	void *p = xmalloc(0);

	TEST_ASSERT_NOT_NULL(p);
	free(p);
}

static void
test_xcalloc_and_xstrdup(void)
{
	char *p = xcalloc(4, 1);
	char *s;

	TEST_ASSERT_NOT_NULL(p);
	TEST_ASSERT_EQUAL_UINT8(0, p[0]);
	free(p);

	s = xstrdup("cstars");
	TEST_ASSERT_EQUAL_STRING("cstars", s);
	free(s);
}

static void
test_xrealloc_grows(void)
{
	char *p = xmalloc(4);

	strcpy(p, "ab");
	p = xrealloc(p, 16);
	TEST_ASSERT_EQUAL_STRING("ab", p);
	free(p);
}

static void
test_app_log_levels(void)
{
	app_log(LOG_ERR, "err %d", 1);
	app_log(LOG_WARNING, "warn %d", 2);
	app_log(LOG_INFO, "info %d", 3);
	TEST_PASS();
}

int
main(void)
{
	UNITY_BEGIN();
	RUN_TEST(test_xmalloc_zero_size);
	RUN_TEST(test_xcalloc_and_xstrdup);
	RUN_TEST(test_xrealloc_grows);
	RUN_TEST(test_app_log_levels);
	return UNITY_END();
}
