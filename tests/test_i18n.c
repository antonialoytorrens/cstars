/* Tests for compiled i18n catalogs */

#include <stdlib.h>
#include <string.h>

#include "unity.h"
#include "i18n.h"
#include "wbuf.h"

void setUp(void)
{
	TEST_ASSERT_EQUAL_INT(0, i18n_load());
}

void tearDown(void) {}

static void
test_load_and_translate(void)
{
	TEST_ASSERT_TRUE(i18n_supported("en"));
	TEST_ASSERT_TRUE(i18n_supported("ca"));
	TEST_ASSERT_TRUE(i18n_supported("es"));
	TEST_ASSERT_EQUAL_STRING("Log in", i18n_t("en", "login.title"));
	TEST_ASSERT_EQUAL_STRING("Inicia la sessió",
	    i18n_t("ca", "login.title"));
	TEST_ASSERT_EQUAL_STRING("Iniciar sesión",
	    i18n_t("es", "login.title"));
}

static void
test_i18n_t_fallbacks(void)
{
	TEST_ASSERT_EQUAL_STRING("", i18n_t("en", NULL));
	TEST_ASSERT_EQUAL_STRING("", i18n_t("en", ""));
	TEST_ASSERT_EQUAL_STRING("Log in", i18n_t(NULL, "login.title"));
	TEST_ASSERT_EQUAL_STRING("Log in", i18n_t("zz", "login.title"));
}

static void
test_i18n_c_locale(void)
{
	TEST_ASSERT_EQUAL_INT(0, setenv("LC_ALL", "C", 1));
	TEST_ASSERT_EQUAL_INT(0, setenv("LANG", "C", 1));
	TEST_ASSERT_EQUAL_INT(0, setenv("LANGUAGE", "C", 1));
	TEST_ASSERT_EQUAL_INT(0, i18n_load());
	TEST_ASSERT_EQUAL_STRING("Log in", i18n_t("en", "login.title"));
	TEST_ASSERT_EQUAL_STRING("Log in", i18n_t("zz", "login.title"));
	TEST_ASSERT_EQUAL_STRING("Inicia la sessió",
	    i18n_t("ca", "login.title"));
}

static void
test_locales_and_native_names(void)
{
	size_t			 n = 0;
	const char *const	*codes;

	codes = i18n_locales(&n);
	TEST_ASSERT_EQUAL_size_t(3, n);
	TEST_ASSERT_NOT_NULL(codes);
	TEST_ASSERT_EQUAL_STRING("ca", codes[0]);
	TEST_ASSERT_EQUAL_STRING("en", codes[1]);
	TEST_ASSERT_EQUAL_STRING("es", codes[2]);
	TEST_ASSERT_TRUE(i18n_supported(codes[0]));
	TEST_ASSERT_EQUAL_STRING("English", i18n_native_name("en"));
	TEST_ASSERT_EQUAL_STRING("xx", i18n_native_name("xx"));
}

static void
test_negotiate(void)
{
	TEST_ASSERT_NULL(i18n_negotiate(NULL));
	TEST_ASSERT_NULL(i18n_negotiate(""));
	TEST_ASSERT_EQUAL_STRING("en", i18n_negotiate("en-US,en;q=0.9"));
	TEST_ASSERT_EQUAL_STRING("en", i18n_negotiate("  en;q=0.8"));
	TEST_ASSERT_EQUAL_STRING("ca",
	    i18n_negotiate("ca-ES,ca;q=0.9,en;q=0.8"));
	TEST_ASSERT_NULL(i18n_negotiate("xx-YY,zz;q=0.1"));
}

static void
test_translate_markers(void)
{
	struct wbuf b;

	wbuf_init(&b, 64);
	buf_lit(&b, "Hello [[login.title]]!");
	i18n_translate(&b, "en");
	TEST_ASSERT_NOT_NULL(strstr(wbuf_stringify(&b, NULL), "Log in"));
	wbuf_cleanup(&b);

	wbuf_init(&b, 8);
	i18n_translate(&b, "en"); /* empty: no-op */
	TEST_ASSERT_EQUAL_size_t(0, b.offset);
	wbuf_cleanup(&b);

	wbuf_init(&b, 32);
	buf_lit(&b, "[[unterminated");
	i18n_translate(&b, "en");
	TEST_ASSERT_EQUAL_STRING("[[unterminated", wbuf_stringify(&b, NULL));
	wbuf_cleanup(&b);

	wbuf_init(&b, 32);
	buf_lit(&b, "[[login.title]]");
	i18n_translate(&b, "en");
	TEST_ASSERT_EQUAL_STRING("Log in", wbuf_stringify(&b, NULL));
	wbuf_cleanup(&b);

	/* Oversized keys are copied through, not looked up. */
	wbuf_init(&b, 256);
	buf_lit(&b, "[[");
	{
		char longkey[200];

		memset(longkey, 'k', sizeof(longkey) - 1);
		longkey[sizeof(longkey) - 1] = '\0';
		wbuf_append(&b, longkey, strlen(longkey));
	}
	buf_lit(&b, "]]");
	i18n_translate(&b, "en");
	TEST_ASSERT_TRUE(b.offset > 0);
	TEST_ASSERT_EQUAL_MEMORY("[[", b.data, 2);
	wbuf_cleanup(&b);
}

int
main(void)
{
	UNITY_BEGIN();
	RUN_TEST(test_load_and_translate);
	RUN_TEST(test_i18n_t_fallbacks);
	RUN_TEST(test_i18n_c_locale);
	RUN_TEST(test_locales_and_native_names);
	RUN_TEST(test_negotiate);
	RUN_TEST(test_translate_markers);
	return UNITY_END();
}
