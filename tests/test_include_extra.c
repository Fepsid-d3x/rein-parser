#include "test_util.h"

TEST(include_paths__an_include_path_is_relative_to_the_including_file_not_to_the_working_directory)
{
    fx_subdir("sub");
    fx_write("sub/inner.rein", "[Inner]\nx = 1\n");
    const char *main = fx_write("main.rein", "@include \"sub/inner.rein\"\n");

    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT(rein_parse(cfg, main, false));
    ASSERT_INT(1, rein_get_int(cfg, "Inner", "x", 0));
    rein_destroy(cfg);
}

TEST(include_paths__nested_includes_resolve_each_path_against_their_own_directory)
{
    fx_subdir("a");
    fx_subdir("a/b");
    fx_write("a/b/leaf.rein", "[Leaf]\nvalue = leaf\n");
    fx_write("a/middle.rein", "[Middle]\nvalue = middle\n@include \"b/leaf.rein\"\n");
    const char *main = fx_write("top.rein", "[Top]\nvalue = top\n@include \"a/middle.rein\"\n");

    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT(rein_parse(cfg, main, false));
    ASSERT_STR("top", rein_get(cfg, "Top", "value", ""));
    ASSERT_STR("middle", rein_get(cfg, "Middle", "value", ""));
    ASSERT_STR("leaf", rein_get(cfg, "Leaf", "value", ""));
    rein_destroy(cfg);
}

TEST(include_paths__an_absolute_include_path_is_used_as_it_is)
{
    fx_subdir("elsewhere");
    const char *abs = fx_write("elsewhere/abs.rein", "[Abs]\nx = 5\n");
    fx_subdir("proj");
    const char *main = fx_write("proj/main.rein", str_fmt("@include \"%s\"\n", abs));

    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT(rein_parse(cfg, main, false));
    ASSERT_INT(5, rein_get_int(cfg, "Abs", "x", 0));
    rein_destroy(cfg);
}

TEST(include_paths__quotes_around_the_include_path_are_optional_and_a_comment_may_follow)
{
    fx_write("a.rein", "[A]\nx = 1\n");
    fx_write("b.rein", "[B]\ny = 2\n");
    const char *main = fx_write("main.rein", "@include a.rein\n@include \"b.rein\"   # second\n");

    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT(rein_parse(cfg, main, false));
    ASSERT_INT(1, rein_get_int(cfg, "A", "x", 0));
    ASSERT_INT(2, rein_get_int(cfg, "B", "y", 0));
    rein_destroy(cfg);
}

TEST(include_paths__the_project_s_colors_rein_can_be_included_from_a_test_file)
{
    fx_copy_in("colors.rein", REIN_TEST_DIR "/colors.rein");
    const char *main = fx_write("main.rein", "@include \"colors.rein\"\n[UI]\nbg = ${BG}\n");

    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT(rein_parse(cfg, main, false));
    ASSERT_STR("#1e1e2e", rein_get(cfg, "UI", "bg", ""));
    rein_destroy(cfg);
}

TEST(include_behavior__a_missing_include_fails_the_parse_but_everything_else_is_still_loaded)
{
    const char *main = fx_write(
        "main.rein", "[Before]\nx = 1\n@include \"does_not_exist.rein\"\n[After]\ny = 2\n");

    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT_FALSE(rein_parse(cfg, main, false));
    ASSERT_INT(1, rein_get_int(cfg, "Before", "x", 0));
    ASSERT_INT(2, rein_get_int(cfg, "After", "y", 0));
    rein_destroy(cfg);
}

TEST(include_behavior__including_a_directory_fails_the_parse)
{
    fx_subdir("folder");
    const char *main = fx_write("main.rein", "@include \"folder\"\n[A]\nx = 1\n");

    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT_FALSE(rein_parse(cfg, main, false));
    ASSERT_INT(1, rein_get_int(cfg, "A", "x", 0));
    rein_destroy(cfg);
}

TEST(include_behavior__variables_flow_from_the_includer_into_the_included_file_and_back)
{
    fx_write("inc.rein", "@set FROM_INC = inc_value\n[Inc]\nsaw = ${FROM_MAIN}\n");
    const char *main = fx_write("main.rein",
                                "@set FROM_MAIN = main_value\n"
                                "@include \"inc.rein\"\n"
                                "[Main]\nsaw = ${FROM_INC}\n");

    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT(rein_parse(cfg, main, false));
    ASSERT_STR("main_value", rein_get(cfg, "Inc", "saw", ""));
    ASSERT_STR("inc_value", rein_get(cfg, "Main", "saw", ""));
    rein_destroy(cfg);
}

TEST(include_behavior__an_included_file_does_not_change_the_section_of_the_includer)
{
    fx_write("inc.rein", "[Inc]\nx = 1\n");
    const char *main = fx_write("main.rein", "[Main]\na = 1\n@include \"inc.rein\"\nb = 2\n");

    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT(rein_parse(cfg, main, false));
    ASSERT_INT(1, rein_get_int(cfg, "Main", "a", 0));
    ASSERT_INT(2, rein_get_int(cfg, "Main", "b", 0));
    ASSERT_INT(1, rein_get_int(cfg, "Inc", "x", 0));
    ASSERT_INT(-1, rein_get_int(cfg, "Inc", "b", -1));
    ASSERT_INT(-1, rein_get_int(cfg, "Main", "x", -1));
    rein_destroy(cfg);
}

TEST(include_behavior__the_file_parsed_last_wins_when_a_key_is_defined_in_both)
{
    fx_write("base.rein", "[S]\nx = from_base\n");

    const char *override_after = fx_write("a.rein", "@include \"base.rein\"\n[S]\nx = from_main\n");
    const char *override_before =
        fx_write("b.rein", "[S]\nx = from_main\n@include \"base.rein\"\n");

    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT(rein_parse(cfg, override_after, false));
    ASSERT_STR("from_main", rein_get(cfg, "S", "x", ""));

    TEST_ASSERT(rein_parse(cfg, override_before, false));
    ASSERT_STR("from_base", rein_get(cfg, "S", "x", ""));
    rein_destroy(cfg);
}

TEST(include_behavior__the_same_file_may_be_included_twice)
{
    fx_write("shared.rein", "[Shared]\nx = 1\n");
    const char *main =
        fx_write("main.rein", "@include \"shared.rein\"\n@include \"shared.rein\"\n");

    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT(rein_parse(cfg, main, false));
    ASSERT_INT(1, rein_get_int(cfg, "Shared", "x", 0));
    rein_destroy(cfg);
}

TEST(include_behavior__inheritance_works_across_files)
{
    fx_write("base.rein", "[Base]\nhealth = 100\nspeed = 5\n");
    const char *main =
        fx_write("main.rein", "@include \"base.rein\"\n[Player : [Base]]\nspeed = 9\n");

    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT(rein_parse(cfg, main, false));
    ASSERT_INT(100, rein_get_int(cfg, "Player", "health", 0));
    ASSERT_INT(9, rein_get_int(cfg, "Player", "speed", 0));
    rein_destroy(cfg);
}

TEST(include_behavior__a_child_declared_in_an_included_file_can_inherit_from_the_includer)
{
    fx_write("child.rein", "[Child : [Parent]]\nown = 2\n");
    const char *main = fx_write("main.rein", "[Parent]\nshared = 1\n@include \"child.rein\"\n");

    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT(rein_parse(cfg, main, false));
    ASSERT_INT(1, rein_get_int(cfg, "Child", "shared", 0));
    ASSERT_INT(2, rein_get_int(cfg, "Child", "own", 0));
    rein_destroy(cfg);
}

TEST(
    include_behavior__an_included_file_may_start_with_a_byte_order_mark_and_use_windows_line_endings)
{
    fx_write("inc.rein", "\xEF\xBB\xBF[Inc]\r\nx = 1\r\n");
    const char *main = fx_write("main.rein", "@include \"inc.rein\"\n");

    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT(rein_parse(cfg, main, false));
    ASSERT_INT(1, rein_get_int(cfg, "Inc", "x", 0));
    rein_destroy(cfg);
}

TEST(include_behavior__a_chain_deeper_than_rein_max_include_depth_stops_quietly_at_the_limit)
{
    const int total = REIN_MAX_INCLUDE_DEPTH + 5;

    for (int i = 0; i < total; ++i)
    {
        text_t text = {0};
        text_add(&text, "[F%d]\nk = %d\n", i, i);
        if (i + 1 < total)
            text_add(&text, "@include \"f%d.rein\"\n", i + 1);
        fx_write(str_fmt("f%d.rein", i), text.data);
    }

    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT(rein_parse(cfg, str_fmt("%s/f0.rein", fx_dir()), false));

    const char *last_loaded = str_fmt("F%d", REIN_MAX_INCLUDE_DEPTH);
    const char *first_skipped = str_fmt("F%d", REIN_MAX_INCLUDE_DEPTH + 1);
    ASSERT_INT(0, rein_get_int(cfg, "F0", "k", -1));
    ASSERT_INT(REIN_MAX_INCLUDE_DEPTH, rein_get_int(cfg, last_loaded, "k", -1));
    ASSERT_INT(-1, rein_get_int(cfg, first_skipped, "k", -1));
    rein_destroy(cfg);
}

TEST(include_behavior__two_files_that_include_each_other_terminate)
{
    fx_write("ping.rein", "[Ping]\nx = 1\n@include \"pong.rein\"\n");
    fx_write("pong.rein", "[Pong]\ny = 2\n@include \"ping.rein\"\n");

    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT(rein_parse(cfg, str_fmt("%s/ping.rein", fx_dir()), false));
    ASSERT_INT(1, rein_get_int(cfg, "Ping", "x", 0));
    ASSERT_INT(2, rein_get_int(cfg, "Pong", "y", 0));
    rein_destroy(cfg);
}

void run_include_extra(void)
{
    SUITE_START();
    RUN(include_paths__an_include_path_is_relative_to_the_including_file_not_to_the_working_directory);
    RUN(include_paths__nested_includes_resolve_each_path_against_their_own_directory);
    RUN(include_paths__an_absolute_include_path_is_used_as_it_is);
    RUN(include_paths__quotes_around_the_include_path_are_optional_and_a_comment_may_follow);
    RUN(include_paths__the_project_s_colors_rein_can_be_included_from_a_test_file);
    SUITE_END();
    SUITE_START();
    RUN(include_behavior__a_missing_include_fails_the_parse_but_everything_else_is_still_loaded);
    RUN(include_behavior__including_a_directory_fails_the_parse);
    RUN(include_behavior__variables_flow_from_the_includer_into_the_included_file_and_back);
    RUN(include_behavior__an_included_file_does_not_change_the_section_of_the_includer);
    RUN(include_behavior__the_file_parsed_last_wins_when_a_key_is_defined_in_both);
    RUN(include_behavior__the_same_file_may_be_included_twice);
    RUN(include_behavior__inheritance_works_across_files);
    RUN(include_behavior__a_child_declared_in_an_included_file_can_inherit_from_the_includer);
    RUN(include_behavior__an_included_file_may_start_with_a_byte_order_mark_and_use_windows_line_endings);
    RUN(include_behavior__a_chain_deeper_than_rein_max_include_depth_stops_quietly_at_the_limit);
    RUN(include_behavior__two_files_that_include_each_other_terminate);
    SUITE_END();
}
