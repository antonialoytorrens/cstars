/* Smoke tests for src/lib/origin_client.c (no live network assertions). */

#include "unity.h"
#include "app.h"
#include "origin.h"

struct app_config app_cfg;

void setUp(void) {}
void tearDown(void) {}

static void
test_origin_probe_init_cleanup(void)
{
	TEST_ASSERT_EQUAL_INT(0, origin_probe_init());
	origin_probe_cleanup();
}

static void
test_origin_probe_bad_url(void)
{
	struct origin_result out;

	TEST_ASSERT_EQUAL_INT(0, origin_probe_init());
	TEST_ASSERT_EQUAL_INT(-1, origin_probe("not-a-url", &out));
	origin_probe_cleanup();
}

int
main(void)
{
	UNITY_BEGIN();
	RUN_TEST(test_origin_probe_init_cleanup);
	RUN_TEST(test_origin_probe_bad_url);
	return UNITY_END();
}
