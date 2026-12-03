/* Smoke test for gettext-backed i18n_t */
#include <string.h>
#include "unity.h"
#include "i18n.h"

void setUp(void) {}
void tearDown(void) {}

static void test_load_and_translate(void)
{
	TEST_ASSERT_EQUAL_INT(0, i18n_load("locale"));
	TEST_ASSERT_TRUE(i18n_supported("en"));
	TEST_ASSERT_EQUAL_STRING("Log in", i18n_t("en", "login.title"));
	if (i18n_supported("ca"))
		TEST_ASSERT_TRUE(strcmp(i18n_t("ca", "login.title"), "login.title") != 0);
}

int main(void)
{
	UNITY_BEGIN();
	RUN_TEST(test_load_and_translate);
	return UNITY_END();
}
