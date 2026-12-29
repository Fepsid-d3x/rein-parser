#include "test_util.h"

TEST(async_parsing__parse_in_background_then_wait)
{
    loaded_t c = load_config("\n"
                             "@set NAME = \"Async\"\n"
                             "\n"
                             "[App]\n"
                             "name = ${NAME}\n"
                             "port = 9000\n"
                             "\n"
                             "[Base]\n"
                             "shared = 1\n"
                             "\n"
                             "[Derived : [Base]]\n"
                             "own = 2\n",
                             /*usage_async=*/true);

    TEST_ASSERT(c.ok);
    ASSERT_STR("Async", rein_get(c.cfg, "App", "name", ""));
    ASSERT_INT(9000, rein_get_int(c.cfg, "App", "port", 0));
    ASSERT_INT(1, rein_get_int(c.cfg, "Derived", "shared", 0));
}

TEST(async_parsing__rein_wait_is_safe_on_sync_parses_and_called_twice)
{
    loaded_t c = load("[A]\nx = 1\n");

    rein_wait(c.cfg);
    rein_wait(c.cfg);
    ASSERT_INT(1, rein_get_int(c.cfg, "A", "x", 0));
}

void run_async(void)
{
    SUITE_START();
    RUN(async_parsing__parse_in_background_then_wait);
    RUN(async_parsing__rein_wait_is_safe_on_sync_parses_and_called_twice);
    SUITE_END();
}
