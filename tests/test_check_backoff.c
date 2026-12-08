/* Tests for src/lib/check_backoff.c */

#include <time.h>

#include "unity.h"
#include "check_backoff.h"

void setUp(void) {}
void tearDown(void) {}

static void test_interval_base(void)
{
	TEST_ASSERT_EQUAL_INT64(CHECK_BACKOFF_BASE_SEC,
	    (long long)check_backoff_interval(0));
}

static void test_interval_doubles(void)
{
	TEST_ASSERT_EQUAL_INT64(2 * CHECK_BACKOFF_BASE_SEC,
	    (long long)check_backoff_interval(1));
	TEST_ASSERT_EQUAL_INT64(4 * CHECK_BACKOFF_BASE_SEC,
	    (long long)check_backoff_interval(2));
	TEST_ASSERT_EQUAL_INT64(8 * CHECK_BACKOFF_BASE_SEC,
	    (long long)check_backoff_interval(3));
}

static void test_interval_caps_at_max(void)
{
	TEST_ASSERT_EQUAL_INT64(CHECK_BACKOFF_MAX_SEC,
	    (long long)check_backoff_interval(20));
	TEST_ASSERT_EQUAL_INT64(CHECK_BACKOFF_MAX_SEC,
	    (long long)check_backoff_interval(100));
}

static void test_due_never_checked(void)
{
	TEST_ASSERT_TRUE(check_backoff_due(0, 0, 1000));
	TEST_ASSERT_TRUE(check_backoff_due(0, 5, 1000));
}

static void test_due_before_interval(void)
{
	time_t checked = 1000;

	TEST_ASSERT_FALSE(check_backoff_due(checked, 0,
	    checked + CHECK_BACKOFF_BASE_SEC - 1));
}

static void test_due_at_interval(void)
{
	time_t checked = 1000;

	TEST_ASSERT_TRUE(check_backoff_due(checked, 0,
	    checked + CHECK_BACKOFF_BASE_SEC));
}

static void test_rate_limit_ignores_other_status(void)
{
	int	wait = 99;
	time_t	now = 1000;

	TEST_ASSERT_EQUAL_INT(SWH_LIMIT_CONTINUE,
	    swh_rate_limit_action(500, now + 10, now, 0, &wait));
	TEST_ASSERT_EQUAL_INT(0, wait);

	wait = 99;
	TEST_ASSERT_EQUAL_INT(SWH_LIMIT_CONTINUE,
	    swh_rate_limit_action(0, 0, now, 0, &wait));
	TEST_ASSERT_EQUAL_INT(0, wait);
}

static void test_rate_limit_stops_on_403(void)
{
	int	wait = 99;
	time_t	now = 1000;

	TEST_ASSERT_EQUAL_INT(SWH_LIMIT_STOP,
	    swh_rate_limit_action(403, now + 10, now, 0, &wait));
	TEST_ASSERT_EQUAL_INT(0, wait);

	wait = 99;
	TEST_ASSERT_EQUAL_INT(SWH_LIMIT_STOP,
	    swh_rate_limit_action(403, 0, now, 0, &wait));
	TEST_ASSERT_EQUAL_INT(0, wait);
}

static void test_rate_limit_sleeps_until_reset(void)
{
	int	wait = -1;
	time_t	now = 1000;

	TEST_ASSERT_EQUAL_INT(SWH_LIMIT_RETRY,
	    swh_rate_limit_action(429, now + 30, now, 0, &wait));
	TEST_ASSERT_EQUAL_INT(30, wait);

	TEST_ASSERT_EQUAL_INT(SWH_LIMIT_RETRY,
	    swh_rate_limit_action(429, now + SWH_RATE_LIMIT_MAX_SLEEP_SEC,
	    now, 0, &wait));
	TEST_ASSERT_EQUAL_INT(SWH_RATE_LIMIT_MAX_SLEEP_SEC, wait);

	TEST_ASSERT_EQUAL_INT(SWH_LIMIT_RETRY,
	    swh_rate_limit_action(429, now, now, 0, &wait));
	TEST_ASSERT_EQUAL_INT(0, wait);
}

static void test_rate_limit_stops_when_reset_is_far(void)
{
	int	wait = 99;
	time_t	now = 1000;

	TEST_ASSERT_EQUAL_INT(SWH_LIMIT_STOP,
	    swh_rate_limit_action(429, now + SWH_RATE_LIMIT_MAX_SLEEP_SEC + 1,
	    now, 0, &wait));
	TEST_ASSERT_EQUAL_INT(0, wait);
}

static void test_rate_limit_exponential_without_reset(void)
{
	int	wait = -1;
	time_t	now = 1000;

	TEST_ASSERT_EQUAL_INT(SWH_LIMIT_RETRY,
	    swh_rate_limit_action(429, 0, now, 0, &wait));
	TEST_ASSERT_EQUAL_INT(SWH_RATE_LIMIT_BASE_SLEEP_SEC, wait);

	TEST_ASSERT_EQUAL_INT(SWH_LIMIT_RETRY,
	    swh_rate_limit_action(429, 0, now, 1, &wait));
	TEST_ASSERT_EQUAL_INT(2 * SWH_RATE_LIMIT_BASE_SLEEP_SEC, wait);

	TEST_ASSERT_EQUAL_INT(SWH_LIMIT_RETRY,
	    swh_rate_limit_action(429, 0, now, 2, &wait));
	TEST_ASSERT_EQUAL_INT(4 * SWH_RATE_LIMIT_BASE_SLEEP_SEC, wait);

	/* A reset already in the past is not usable. */
	TEST_ASSERT_EQUAL_INT(SWH_LIMIT_RETRY,
	    swh_rate_limit_action(429, now - 5, now, 0, &wait));
	TEST_ASSERT_EQUAL_INT(SWH_RATE_LIMIT_BASE_SLEEP_SEC, wait);
}

static void test_rate_limit_stops_after_retries(void)
{
	int	wait = 99;
	time_t	now = 1000;

	TEST_ASSERT_EQUAL_INT(SWH_LIMIT_STOP,
	    swh_rate_limit_action(429, now + 10, now,
	    SWH_RATE_LIMIT_MAX_RETRIES, &wait));
	TEST_ASSERT_EQUAL_INT(0, wait);

	TEST_ASSERT_EQUAL_INT(SWH_LIMIT_STOP,
	    swh_rate_limit_action(429, 0, now,
	    SWH_RATE_LIMIT_MAX_RETRIES, &wait));
}

static void test_rate_limit_reset_beats_exponential(void)
{
	int	wait = -1;
	time_t	now = 1000;

	TEST_ASSERT_EQUAL_INT(SWH_LIMIT_RETRY,
	    swh_rate_limit_action(429, now + 50, now, 2, &wait));
	TEST_ASSERT_EQUAL_INT(50, wait);
}

int main(void)
{
	UNITY_BEGIN();

	RUN_TEST(test_interval_base);
	RUN_TEST(test_interval_doubles);
	RUN_TEST(test_interval_caps_at_max);
	RUN_TEST(test_due_never_checked);
	RUN_TEST(test_due_before_interval);
	RUN_TEST(test_due_at_interval);
	RUN_TEST(test_rate_limit_ignores_other_status);
	RUN_TEST(test_rate_limit_stops_on_403);
	RUN_TEST(test_rate_limit_sleeps_until_reset);
	RUN_TEST(test_rate_limit_stops_when_reset_is_far);
	RUN_TEST(test_rate_limit_exponential_without_reset);
	RUN_TEST(test_rate_limit_stops_after_retries);
	RUN_TEST(test_rate_limit_reset_beats_exponential);

	return UNITY_END();
}
