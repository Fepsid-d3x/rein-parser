#include "doctest.h"
#include "test_util.h"

TEST_SUITE("async parsing")
{
    TEST_CASE("parse in background, then wait")
    {
        loaded_config c(R"(
            @set NAME = "Async"

            [App]
            name = ${NAME}
            port = 9000

            [Base]
            shared = 1

            [Derived : [Base]]
            own = 2
        )",
                        /*usage_async=*/true);

        CHECK(c.ok);
        CHECK(c.str("App", "name") == "Async");
        CHECK(rein_get_int(c.cfg, "App", "port", 0) == 9000);
        CHECK(rein_get_int(c.cfg, "Derived", "shared", 0) == 1);
    }

    TEST_CASE("rein_wait is safe on sync parses and called twice")
    {
        loaded_config c("[A]\nx = 1\n");

        rein_wait(c.cfg);
        rein_wait(c.cfg);
        CHECK(rein_get_int(c.cfg, "A", "x", 0) == 1);
    }
}
