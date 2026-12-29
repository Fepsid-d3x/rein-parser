#include "test_util.h"

TEST(variables_set_and_var_refs__basic_set_and_substitution)
{
    loaded_t c = load("\n"
                      "@set PROJECT_NAME = \"My Game\"\n"
                      "@set VERSION = 1.3.7\n"
                      "@set MAX_PLAYERS = 32\n"
                      "\n"
                      "[App]\n"
                      "title = ${PROJECT_NAME} v${VERSION}\n"
                      "max_players = ${MAX_PLAYERS}\n");

    TEST_ASSERT(c.ok);
    ASSERT_STR("My Game v1.3.7", rein_get(c.cfg, "App", "title", ""));
    ASSERT_INT(32, rein_get_int(c.cfg, "App", "max_players", 0));
}

TEST(variables_set_and_var_refs__hex_colors_must_be_quoted_starts_a_comment)
{
    loaded_t c = load("\n"
                      "@set accent_color = \"#ffaa00\"\n"
                      "@set broken_color = #ffaa00\n"
                      "\n"
                      "[UI]\n"
                      "button_color = ${accent_color}\n"
                      "broken = ${broken_color}\n");

    ASSERT_STR("#ffaa00", rein_get(c.cfg, "UI", "button_color", ""));
    ASSERT_STR("", rein_get(c.cfg, "UI", "broken", ""));
}

TEST(variables_set_and_var_refs__reference_to_another_section_s_key)
{
    loaded_t c = load("\n"
                      "[Colors]\n"
                      "red = 225; 0; 0; 1\n"
                      "\n"
                      "[App]\n"
                      "color_name = ${Colors.red}\n");

    ASSERT_STR("225; 0; 0; 1", rein_get(c.cfg, "App", "color_name", ""));
}

TEST(variables_set_and_var_refs__sysenv_reads_the_os_environment_never_set)
{
    setenv("REIN_TEST_ENV", "from_os", 1);

    loaded_t c = load("\n"
                      "@set REIN_TEST_ENV = \"from_set\"\n"
                      "\n"
                      "[Env]\n"
                      "via_sysenv = ${SYSENV:REIN_TEST_ENV}\n"
                      "via_set    = ${REIN_TEST_ENV}\n");

    ASSERT_STR("from_os", rein_get(c.cfg, "Env", "via_sysenv", ""));
    ASSERT_STR("from_set",
               rein_get(c.cfg, "Env", "via_set", "")); // @set has priority over the OS //

    unsetenv("REIN_TEST_ENV");
}

void run_variables(void)
{
    SUITE_START();
    RUN(variables_set_and_var_refs__basic_set_and_substitution);
    RUN(variables_set_and_var_refs__hex_colors_must_be_quoted_starts_a_comment);
    RUN(variables_set_and_var_refs__reference_to_another_section_s_key);
    RUN(variables_set_and_var_refs__sysenv_reads_the_os_environment_never_set);
    SUITE_END();
}
