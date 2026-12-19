#include "doctest.h"
#include "test_util.h"

TEST_SUITE("REIN basic")
{
    TEST_CASE("load from file")
    {
        loaded_config c(R"(
            [App]
            name = "My Game"
            version = 1.2.3
        )");

        CHECK(c.ok);
        CHECK(c.str("App", "name") == "My Game");
        CHECK(rein_get_int(c.cfg, "App", "version", -1) == 1);
    }

    TEST_CASE("fallbacks for missing keys and sections")
    {
        loaded_config c("[App]\nname = x\n");

        CHECK(c.ok);
        CHECK(c.str("App", "missing", "fb") == "fb");
        CHECK(c.str("Nope", "name", "fb") == "fb");
        CHECK(rein_get_int(c.cfg, "App", "missing", 7) == 7);
        CHECK(rein_get_float(c.cfg, "App", "missing", 1.5f) == 1.5f);
        CHECK(rein_get_bool(c.cfg, "App", "missing", 1) == 1);
    }

    TEST_CASE("keys before any section go to Default")
    {
        loaded_config c("lonely = 1\n");

        CHECK(c.ok);
        CHECK(rein_get_int(c.cfg, "Default", "lonely", 0) == 1);
    }

    TEST_CASE("comments")
    {
        loaded_config c(R"(
            # full line comment
            [App]
            a = 1   # trailing comment
            b = "x # not a comment"
        )");

        CHECK(rein_get_int(c.cfg, "App", "a", 0) == 1);
        CHECK(c.str("App", "b") == "x # not a comment");
    }

    TEST_CASE("missing file fails")
    {
        rein_config_t *cfg = rein_alloc();
        CHECK(rein_parse(cfg, "/nonexistent/file.rein", false) == 0);
        rein_destroy(cfg);
    }
}
