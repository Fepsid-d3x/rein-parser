#include "test_util.h"

TEST(rein_basic__load_from_file)
{
    loaded_t c = load("\n"
                      "[App]\n"
                      "name = \"My Game\"\n"
                      "version = 1.2.3\n");

    TEST_ASSERT(c.ok);
    ASSERT_STR("My Game", rein_get(c.cfg, "App", "name", ""));
    ASSERT_INT(1, rein_get_int(c.cfg, "App", "version", -1));
}

TEST(rein_basic__fallbacks_for_missing_keys_and_sections)
{
    loaded_t c = load("[App]\nname = x\n");

    TEST_ASSERT(c.ok);
    ASSERT_STR("fb", rein_get(c.cfg, "App", "missing", "fb"));
    ASSERT_STR("fb", rein_get(c.cfg, "Nope", "name", "fb"));
    ASSERT_INT(7, rein_get_int(c.cfg, "App", "missing", 7));
    TEST_ASSERT(rein_get_float(c.cfg, "App", "missing", 1.5f) == 1.5f);
    ASSERT_INT(1, rein_get_bool(c.cfg, "App", "missing", 1));
}

TEST(rein_basic__keys_before_any_section_go_to_default)
{
    loaded_t c = load("lonely = 1\n");

    TEST_ASSERT(c.ok);
    ASSERT_INT(1, rein_get_int(c.cfg, "Default", "lonely", 0));
}

TEST(rein_basic__comments)
{
    loaded_t c = load("\n"
                      "# full line comment\n"
                      "[App]\n"
                      "a = 1   # trailing comment\n"
                      "b = \"x # not a comment\"\n");

    ASSERT_INT(1, rein_get_int(c.cfg, "App", "a", 0));
    ASSERT_STR("x # not a comment", rein_get(c.cfg, "App", "b", ""));
}

TEST(rein_basic__missing_file_fails)
{
    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT(rein_parse(cfg, "/nonexistent/file.rein", false) == 0);
    rein_destroy(cfg);
}

void run_basic(void)
{
    SUITE_START();
    RUN(rein_basic__load_from_file);
    RUN(rein_basic__fallbacks_for_missing_keys_and_sections);
    RUN(rein_basic__keys_before_any_section_go_to_default);
    RUN(rein_basic__comments);
    RUN(rein_basic__missing_file_fails);
    SUITE_END();
}
