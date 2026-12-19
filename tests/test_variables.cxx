#include "doctest.h"
#include "test_util.h"

TEST_SUITE("Variables @set and ${}")
{
    TEST_CASE("Basic @set and substitution")
    {
        loaded_config c(R"(
            @set PROJECT_NAME = "My Game"
            @set VERSION = 1.3.7
            @set MAX_PLAYERS = 32

            [App]
            title = ${PROJECT_NAME} v${VERSION}
            max_players = ${MAX_PLAYERS}
        )");

        CHECK(c.ok);
        CHECK(c.str("App", "title") == "My Game v1.3.7");
        CHECK(rein_get_int(c.cfg, "App", "max_players", 0) == 32);
    }

    TEST_CASE("Hex colors must be quoted - # starts a comment")
    {
        loaded_config c(R"(
            @set accent_color = "#ffaa00"
            @set broken_color = #ffaa00

            [UI]
            button_color = ${accent_color}
            broken = ${broken_color}
        )");

        CHECK(c.str("UI", "button_color") == "#ffaa00");
        CHECK(c.str("UI", "broken") == "");
    }

    TEST_CASE("Reference to another section's key")
    {
        loaded_config c(R"(
            [Colors]
            red = 225; 0; 0; 1

            [App]
            color_name = ${Colors.red}
        )");

        CHECK(c.str("App", "color_name") == "225; 0; 0; 1");
    }

    TEST_CASE("SYSENV reads the OS environment, never @set")
    {
        setenv("REIN_TEST_ENV", "from_os", 1);

        loaded_config c(R"(
            @set REIN_TEST_ENV = "from_set"

            [Env]
            via_sysenv = ${SYSENV:REIN_TEST_ENV}
            via_set    = ${REIN_TEST_ENV}
        )");

        CHECK(c.str("Env", "via_sysenv") == "from_os");
        CHECK(c.str("Env", "via_set") == "from_set"); // @set has priority over the OS //

        unsetenv("REIN_TEST_ENV");
    }
}
