#include "test_util.h"

TEST(variables_set__an_set_variable_can_use_an_earlier_variable)
{
    loaded_t c = load("\n"
                      "@set DIR = \"assets\"\n"
                      "@set TEXTURES = ${DIR}/textures\n"
                      "@set PLAYER = ${TEXTURES}/player.png\n"
                      "\n"
                      "[Paths]\n"
                      "player = ${PLAYER}\n");

    ASSERT_STR("assets/textures/player.png", rein_get(c.cfg, "Paths", "player", ""));
}

TEST(variables_set__redefining_a_variable_affects_only_the_lines_below_it)
{
    loaded_t c = load("\n"
                      "@set X = first\n"
                      "\n"
                      "[A]\n"
                      "a = ${X}\n"
                      "\n"
                      "@set X = second\n"
                      "\n"
                      "[B]\n"
                      "b = ${X}\n");

    ASSERT_STR("first", rein_get(c.cfg, "A", "a", ""));
    ASSERT_STR("second", rein_get(c.cfg, "B", "b", ""));
}

TEST(variables_set__a_variable_used_before_its_definition_is_empty)
{
    loaded_t c = load("\n"
                      "[A]\n"
                      "early = <${LATER_DEFINED_VAR}>\n"
                      "\n"
                      "@set LATER_DEFINED_VAR = x\n"
                      "\n"
                      "[B]\n"
                      "late = <${LATER_DEFINED_VAR}>\n");

    ASSERT_STR("<>", rein_get(c.cfg, "A", "early", ""));
    ASSERT_STR("<x>", rein_get(c.cfg, "B", "late", ""));
}

TEST(variables_set__variables_are_global_even_when_set_appears_inside_a_section)
{
    loaded_t c = load("\n"
                      "[A]\n"
                      "@set INNER = 9\n"
                      "a = ${INNER}\n"
                      "\n"
                      "[B]\n"
                      "b = ${INNER}\n");

    ASSERT_INT(9, rein_get_int(c.cfg, "A", "a", 0));
    ASSERT_INT(9, rein_get_int(c.cfg, "B", "b", 0));
    ASSERT_STR("<none>", rein_get(c.cfg, "A", "INNER", "<none>"));
}

TEST(variables_set__set_accepts_tabs_comments_and_quoted_values)
{
    loaded_t c = load("@set\tTABBED = 1\n"
                      "@set COMMENTED = 5   # note\n"
                      "@set QUOTED = \"  spaced  \"\n"
                      "@set HASH = \"#abcdef\"\n"
                      "[A]\n"
                      "t = ${TABBED}\nc = ${COMMENTED}\nq = [${QUOTED}]\nh = ${HASH}\n");

    ASSERT_STR("1", rein_get(c.cfg, "A", "t", ""));
    ASSERT_STR("5", rein_get(c.cfg, "A", "c", ""));
    ASSERT_STR("[  spaced  ]", rein_get(c.cfg, "A", "q", ""));
    ASSERT_STR("#abcdef", rein_get(c.cfg, "A", "h", ""));
}

TEST(variables_set__escapes_in_a_quoted_set_value_are_decoded_once)
{
    loaded_t c = load("@set TABBED = \"a\\tb\"\n@set MONEY = \"cost: $$5\"\n"
                      "[A]\nt = ${TABBED}\nm = ${MONEY}\n");

    ASSERT_STR("a\tb", rein_get(c.cfg, "A", "t", ""));
    ASSERT_STR("cost: $5", rein_get(c.cfg, "A", "m", ""));
}

TEST(variables_set__an_set_line_without_is_ignored)
{
    loaded_t c = load("@set BROKEN\n[A]\nx = <${BROKEN}>\n");

    TEST_ASSERT(c.ok);
    ASSERT_STR("<>", rein_get(c.cfg, "A", "x", ""));
}

TEST(variables_set__set_variables_are_not_visible_as_keys)
{
    loaded_t c = load("@set HIDDEN = 1\n[A]\nx = 1\n");

    ASSERT_STR("<none>", rein_get(c.cfg, "A", "HIDDEN", "<none>"));
    ASSERT_STR("<none>", rein_get(c.cfg, "Default", "HIDDEN", "<none>"));
}

TEST(variables_var_refs__an_unknown_variable_expands_to_nothing)
{
    loaded_t c = load("[A]\nv = a${REIN_SURELY_UNDEFINED_VARIABLE}b\n");

    TEST_ASSERT(c.ok);
    ASSERT_STR("ab", rein_get(c.cfg, "A", "v", ""));
}

TEST(variables_var_refs__several_variables_in_one_value_adjacent_and_repeated)
{
    loaded_t c = load("\n"
                      "@set A = 1\n"
                      "@set B = 2\n"
                      "\n"
                      "[S]\n"
                      "v = ${A}${B}${A}-${B}\n");

    ASSERT_STR("121-2", rein_get(c.cfg, "S", "v", ""));
}

TEST(variables_var_refs__variables_inside_quoted_values)
{
    loaded_t c = load("\n"
                      "@set NAME = World\n"
                      "\n"
                      "[S]\n"
                      "v = \"Hello, ${NAME}! # not a comment\"\n");

    ASSERT_STR("Hello, World! # not a comment", rein_get(c.cfg, "S", "v", ""));
}

TEST(variables_var_refs__malformed_references_stay_as_plain_text)
{
    loaded_t c = load("@set X = 1\n[A]\nunclosed = ${X\nbare = $X\nlonely = cost $\nbrace = {X}\n");

    ASSERT_STR("${X", rein_get(c.cfg, "A", "unclosed", ""));
    ASSERT_STR("$X", rein_get(c.cfg, "A", "bare", ""));
    ASSERT_STR("cost $", rein_get(c.cfg, "A", "lonely", ""));
    ASSERT_STR("{X}", rein_get(c.cfg, "A", "brace", ""));
}

TEST(variables_var_refs__section_key_reads_a_value_from_another_section)
{
    loaded_t c = load("\n"
                      "[Colors]\n"
                      "red = 225; 0; 0; 1\n"
                      "name = crimson\n"
                      "\n"
                      "[Button]\n"
                      "fill = ${Colors.red}\n"
                      "label = ${Colors.name} button\n");

    ASSERT_STR("225; 0; 0; 1", rein_get(c.cfg, "Button", "fill", ""));
    ASSERT_STR("crimson button", rein_get(c.cfg, "Button", "label", ""));
}

TEST(variables_var_refs__section_key_works_inside_the_same_section)
{
    loaded_t c = load("[S]\nbase = 10\nsame = ${S.base}\n");

    ASSERT_STR("10", rein_get(c.cfg, "S", "same", ""));
}

TEST(variables_var_refs__section_key_only_sees_keys_that_were_parsed_above_it)
{
    loaded_t c = load("\n"
                      "[Early]\n"
                      "e = <${Late.value}>\n"
                      "\n"
                      "[Late]\n"
                      "value = ready\n"
                      "\n"
                      "[After]\n"
                      "a = <${Late.value}>\n");

    ASSERT_STR("<>", rein_get(c.cfg, "Early", "e", ""));
    ASSERT_STR("<ready>", rein_get(c.cfg, "After", "a", ""));
}

TEST(variables_var_refs__the_last_dot_splits_the_section_from_the_key)
{
    loaded_t c = load("\n"
                      "[window.main.panel]\n"
                      "title = Hello\n"
                      "\n"
                      "[Check]\n"
                      "v = ${window.main.panel.title}\n");

    ASSERT_STR("Hello", rein_get(c.cfg, "Check", "v", ""));
}

TEST(variables_var_refs__a_reference_to_a_missing_section_or_key_is_empty)
{
    loaded_t c = load("[A]\nx = 1\n[B]\nno_section = <${Nope.x}>\nno_key = <${A.nope}>\n");

    ASSERT_STR("<>", rein_get(c.cfg, "B", "no_section", ""));
    ASSERT_STR("<>", rein_get(c.cfg, "B", "no_key", ""));
}

TEST(variables_var_refs__values_are_expanded_once_at_parse_time)
{
    loaded_t c = load("\n"
                      "[A]\n"
                      "x = 1\n"
                      "y = ${A.x}\n"
                      "\n"
                      "[A]\n"
                      "x = 2\n");

    ASSERT_STR("1", rein_get(c.cfg, "A", "y", ""));
    ASSERT_STR("2", rein_get(c.cfg, "A", "x", ""));
}

TEST(variables_var_refs__a_value_that_holds_text_is_not_expanded_a_second_time)
{
    loaded_t c = load("@set LIT = \"$${X}\"\n@set X = boom\n[A]\nv = ${LIT}\n");

    ASSERT_STR("${X}", rein_get(c.cfg, "A", "v", ""));
}

TEST(variables_environment__var_falls_back_to_the_os_environment_when_there_is_no_set)
{
    setenv("REIN_TEST_FALLBACK_ENV", "from_os", 1);

    loaded_t c = load("[A]\nv = ${REIN_TEST_FALLBACK_ENV}\n");

    ASSERT_STR("from_os", rein_get(c.cfg, "A", "v", ""));
    unsetenv("REIN_TEST_FALLBACK_ENV");
}

TEST(variables_environment__sysenv_var_of_an_unset_variable_is_empty)
{
    unsetenv("REIN_TEST_UNSET_ENV");

    loaded_t c = load("[A]\nv = <${SYSENV:REIN_TEST_UNSET_ENV}>\n");

    TEST_ASSERT(c.ok);
    ASSERT_STR("<>", rein_get(c.cfg, "A", "v", ""));
}

TEST(variables_environment__sysenv_var_can_build_paths_and_be_used_in_set)
{
    setenv("REIN_TEST_HOME", "/home/tester", 1);

    loaded_t c = load("\n"
                      "@set SAVES = ${SYSENV:REIN_TEST_HOME}/saves\n"
                      "\n"
                      "[Paths]\n"
                      "saves = ${SAVES}\n"
                      "config = ${SYSENV:REIN_TEST_HOME}/.config/app\n");

    ASSERT_STR("/home/tester/saves", rein_get(c.cfg, "Paths", "saves", ""));
    ASSERT_STR("/home/tester/.config/app", rein_get(c.cfg, "Paths", "config", ""));
    unsetenv("REIN_TEST_HOME");
}

TEST(variables_environment__an_empty_environment_variable_is_an_empty_value)
{
    setenv("REIN_TEST_EMPTY_ENV", "", 1);

    loaded_t c = load("[A]\nv = <${SYSENV:REIN_TEST_EMPTY_ENV}>\n");

    ASSERT_STR("<>", rein_get(c.cfg, "A", "v", ""));
    unsetenv("REIN_TEST_EMPTY_ENV");
}

void run_variables_extra(void)
{
    SUITE_START();
    RUN(variables_set__an_set_variable_can_use_an_earlier_variable);
    RUN(variables_set__redefining_a_variable_affects_only_the_lines_below_it);
    RUN(variables_set__a_variable_used_before_its_definition_is_empty);
    RUN(variables_set__variables_are_global_even_when_set_appears_inside_a_section);
    RUN(variables_set__set_accepts_tabs_comments_and_quoted_values);
    RUN(variables_set__escapes_in_a_quoted_set_value_are_decoded_once);
    RUN(variables_set__an_set_line_without_is_ignored);
    RUN(variables_set__set_variables_are_not_visible_as_keys);
    SUITE_END();
    SUITE_START();
    RUN(variables_var_refs__an_unknown_variable_expands_to_nothing);
    RUN(variables_var_refs__several_variables_in_one_value_adjacent_and_repeated);
    RUN(variables_var_refs__variables_inside_quoted_values);
    RUN(variables_var_refs__malformed_references_stay_as_plain_text);
    RUN(variables_var_refs__section_key_reads_a_value_from_another_section);
    RUN(variables_var_refs__section_key_works_inside_the_same_section);
    RUN(variables_var_refs__section_key_only_sees_keys_that_were_parsed_above_it);
    RUN(variables_var_refs__the_last_dot_splits_the_section_from_the_key);
    RUN(variables_var_refs__a_reference_to_a_missing_section_or_key_is_empty);
    RUN(variables_var_refs__values_are_expanded_once_at_parse_time);
    RUN(variables_var_refs__a_value_that_holds_text_is_not_expanded_a_second_time);
    SUITE_END();
    SUITE_START();
    RUN(variables_environment__var_falls_back_to_the_os_environment_when_there_is_no_set);
    RUN(variables_environment__sysenv_var_of_an_unset_variable_is_empty);
    RUN(variables_environment__sysenv_var_can_build_paths_and_be_used_in_set);
    RUN(variables_environment__an_empty_environment_variable_is_an_empty_value);
    SUITE_END();
}
