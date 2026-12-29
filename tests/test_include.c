#include "test_util.h"

TEST(include__include_with_variables)
{
    fx_copy_in("colors.rein", REIN_TEST_DIR "/colors.rein");
    const char *main = fx_write("main.rein",
                                "\n"
                                "@include \"colors.rein\"\n"
                                "\n"
                                "[Interface]\n"
                                "background = ${BG}\n"
                                "accent = ${ACCENT}\n");

    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT(rein_parse(cfg, main, false));

    ASSERT_STR("#1e1e2e", rein_get(cfg, "Interface", "background", ""));
    ASSERT_STR("#89b4faff", rein_get(cfg, "Interface", "accent", ""));

    rein_destroy(cfg);
}

TEST(include__included_sections_are_merged)
{
    fx_write("extra.rein", "[Extra]\nvalue = 5\n");
    const char *main = fx_write("main.rein", "@include \"extra.rein\"\n[Main]\nvalue = 1\n");

    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT(rein_parse(cfg, main, false));
    ASSERT_INT(5, rein_get_int(cfg, "Extra", "value", 0));
    ASSERT_INT(1, rein_get_int(cfg, "Main", "value", 0));
    rein_destroy(cfg);
}

TEST(include__self_including_file_stops_at_the_depth_limit)
{
    const char *main = fx_write("loop.rein", "@include \"loop.rein\"\n[A]\nx = 1\n");

    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT(rein_parse(cfg, main, false));
    ASSERT_INT(1, rein_get_int(cfg, "A", "x", 0));
    rein_destroy(cfg);
}

void run_include(void)
{
    SUITE_START();
    RUN(include__include_with_variables);
    RUN(include__included_sections_are_merged);
    RUN(include__self_including_file_stops_at_the_depth_limit);
    SUITE_END();
}
