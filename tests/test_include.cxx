#include "doctest.h"
#include "test_util.h"

TEST_SUITE("include")
{
    TEST_CASE("Include with variables")
    {
        rein_fixture fx;
        fx.copy_in("colors.rein", REIN_TEST_DIR "/colors.rein");
        std::string main = fx.write("main.rein", R"(
            @include "colors.rein"

            [Interface]
            background = ${BG}
            accent = ${ACCENT}
        )");

        rein_config_t *cfg = rein_alloc();
        CHECK(rein_parse(cfg, main.c_str(), false));

        CHECK(std::string(rein_get(cfg, "Interface", "background", "")) == "#1e1e2e");
        CHECK(std::string(rein_get(cfg, "Interface", "accent", "")) == "#89b4faff");

        rein_destroy(cfg);
    }

    TEST_CASE("Included sections are merged")
    {
        rein_fixture fx;
        fx.write("extra.rein", "[Extra]\nvalue = 5\n");
        std::string main = fx.write("main.rein", "@include \"extra.rein\"\n[Main]\nvalue = 1\n");

        rein_config_t *cfg = rein_alloc();
        CHECK(rein_parse(cfg, main.c_str(), false));
        CHECK(rein_get_int(cfg, "Extra", "value", 0) == 5);
        CHECK(rein_get_int(cfg, "Main", "value", 0) == 1);
        rein_destroy(cfg);
    }

    TEST_CASE("Self-including file stops at the depth limit")
    {
        rein_fixture fx;
        std::string main = fx.write("loop.rein", "@include \"loop.rein\"\n[A]\nx = 1\n");

        rein_config_t *cfg = rein_alloc();
        CHECK(rein_parse(cfg, main.c_str(), false)); // must terminate //
        CHECK(rein_get_int(cfg, "A", "x", 0) == 1);
        rein_destroy(cfg);
    }
}
