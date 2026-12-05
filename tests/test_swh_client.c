/* Smoke tests for src/lib/swh_client.c (no live network assertions). */

#include "unity.h"
#include "app.h"
#include "swh.h"

struct app_config app_cfg;

void setUp(void) {}
void tearDown(void) {}

static void
test_swh_init_cleanup(void)
{
	TEST_ASSERT_EQUAL_INT(0, swh_init());
	swh_cleanup();
	/* second cleanup is safe after nulling handle */
	TEST_ASSERT_EQUAL_INT(0, swh_init());
	swh_cleanup();
}

int
main(void)
{
	UNITY_BEGIN();
	RUN_TEST(test_swh_init_cleanup);
	return UNITY_END();
}
