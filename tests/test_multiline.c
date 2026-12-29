#include "test_util.h"

TEST(multi_line_values__a_trailing_backslash_continues_the_value_on_the_next_line)
{
    loaded_t c = load("[A]\n"
                      "list = one; \\\n"
                      "       two; \\\n"
                      "       three\n"
                      "after = 1\n");

    ASSERT_STR("one; two; three", rein_get(c.cfg, "A", "list", ""));
    ASSERT_INT(1, rein_get_int(c.cfg, "A", "after", 0));
}

TEST(multi_line_values__continued_lines_are_trimmed_and_joined_with_a_single_space)
{
    loaded_t c = load("[A]\nv = a \\\n\t\t b   \\\n    c\n");

    ASSERT_STR("a b c", rein_get(c.cfg, "A", "v", ""));
}

TEST(multi_line_values__comments_are_removed_from_every_line_of_a_continued_value)
{
    loaded_t c = load("[A]\n"
                      "v = x \\   # first\n"
                      "    y \\   # second\n"
                      "    z     # last\n");

    ASSERT_STR("x y z", rein_get(c.cfg, "A", "v", ""));
}

TEST(multi_line_values__a_quoted_value_can_be_continued_across_lines)
{
    loaded_t c = load("[A]\nq = \"hello \\\nworld\"\n");

    ASSERT_STR("hello world", rein_get(c.cfg, "A", "q", ""));
}

TEST(multi_line_values__escapes_in_a_continued_quoted_value_are_decoded)
{
    loaded_t c = load("[A]\nq = \"tab\\there \\\nnew\\nline\"\n");

    ASSERT_STR("tab\there new\nline", rein_get(c.cfg, "A", "q", ""));
}

TEST(multi_line_values__a_continued_value_feeds_the_array_getters)
{
    loaded_t c = load("[A]\nnums = 1; 2; \\\n        3; 4; \\\n        5\n");

    int out[8] = {0};
    ASSERT_INT(5, rein_get_int_array(c.cfg, "A", "nums", ';', out, 8));
    ASSERT_INT(5, out[4]);
}

TEST(multi_line_values__variables_are_expanded_inside_continued_values)
{
    loaded_t c = load("@set X = mid\n[A]\nv = left \\\n${X} \\\nright\n");

    ASSERT_STR("left mid right", rein_get(c.cfg, "A", "v", ""));
}

TEST(multi_line_values__a_value_continued_at_the_end_of_the_file_keeps_what_was_collected)
{
    loaded_t c1 = load("[A]\nv = a \\\n  b");
    ASSERT_STR("a b", rein_get(c1.cfg, "A", "v", "<missing>"));

    loaded_t c2 = load("[A]\nv = 1 \\\n");
    ASSERT_STR("1", rein_get(c2.cfg, "A", "v", "<missing>"));
}

TEST(multi_line_values__a_section_header_after_a_continued_value_is_parsed_normally)
{
    loaded_t c = load("[A]\nv = a \\\n  b\n[B]\nw = 2\n");

    ASSERT_STR("a b", rein_get(c.cfg, "A", "v", ""));
    ASSERT_INT(2, rein_get_int(c.cfg, "B", "w", 0));
}

TEST(multi_line_values__a_backslash_in_the_middle_of_a_value_is_an_ordinary_character)
{
    loaded_t c = load("[A]\npath = C:\\temp\\new\nnext = 1\n");

    ASSERT_STR("C:\\temp\\new", rein_get(c.cfg, "A", "path", ""));
    ASSERT_INT(1, rein_get_int(c.cfg, "A", "next", 0));
}

TEST(raw_blocks__a_single_line_raw_block_keeps_backslashes_and_as_they_are)
{
    loaded_t c = load("[A]\nr = \"R(C:\\dir\\new # not a comment)R\"\n");

    ASSERT_STR("C:\\dir\\new # not a comment", rein_get(c.cfg, "A", "r", "<missing>"));
}

TEST(raw_blocks__raw_blocks_do_not_decode_escapes)
{
    loaded_t c = load("[A]\nr = \"R(a\\nb\\\\c\\x41)R\"\nq = \"a\\nb\"\n");

    ASSERT_STR("a\\nb\\\\c\\x41", rein_get(c.cfg, "A", "r", "<missing>"));
    ASSERT_STR("a\nb", rein_get(c.cfg, "A", "q", "<missing>"));
}

TEST(raw_blocks__a_raw_block_may_span_many_lines)
{
    loaded_t c = load("[A]\n"
                      "sql = \"R(SELECT *\n"
                      "  FROM users\n"
                      "  WHERE id = 1)R\"\n"
                      "after = 1\n");

    ASSERT_STR("SELECT *\n  FROM users\n  WHERE id = 1", rein_get(c.cfg, "A", "sql", "<missing>"));
    ASSERT_INT(1, rein_get_int(c.cfg, "A", "after", 0));
}

TEST(raw_blocks__a_multi_line_raw_block_can_start_on_its_own_line)
{
    loaded_t c = load("[A]\n"
                      "text = \"R(\n"
                      "first\n"
                      "second\n"
                      ")R\"\n");

    ASSERT_STR("\nfirst\nsecond\n", rein_get(c.cfg, "A", "text", "<missing>"));
}

TEST(raw_blocks__comments_sections_and_assignments_inside_a_raw_block_are_plain_text)
{
    loaded_t c = load("[A]\n"
                      "doc = \"R(\n"
                      "# looks like a comment\n"
                      "[LooksLikeSection]\n"
                      "key = value\n"
                      "@set X = 1\n"
                      ")R\"\n"
                      "real = 5\n");

    ASSERT_STR("\n# looks like a comment\n[LooksLikeSection]\nkey = value\n@set X = 1\n",
               rein_get(c.cfg, "A", "doc", "<missing>"));
    ASSERT_STR("<none>", rein_get(c.cfg, "LooksLikeSection", "key", "<none>"));
    ASSERT_INT(5, rein_get_int(c.cfg, "A", "real", 0));
}

TEST(raw_blocks__a_trailing_backslash_in_a_raw_block_does_not_continue_the_line)
{
    loaded_t c = load("[A]\nr = \"R(ends with \\)R\"\nnext = 2\n");

    ASSERT_STR("ends with \\", rein_get(c.cfg, "A", "r", "<missing>"));
    ASSERT_INT(2, rein_get_int(c.cfg, "A", "next", 0));
}

TEST(raw_blocks__variables_are_expanded_in_raw_blocks_and_double_dollar_stays_a_literal_dollar)
{
    loaded_t c = load("@set X = 1\n[A]\nr = \"R(v=${X} cost=$$5 lit=$${X})R\"\n");

    ASSERT_STR("v=1 cost=$5 lit=${X}", rein_get(c.cfg, "A", "r", "<missing>"));
}

TEST(raw_blocks__raw_blocks_work_for_subkeys_and_in_inherited_sections)
{
    loaded_t c = load("[Base]\n"
                      "msg[en] = \"R(Hello\\nthere)R\"\n"
                      "[Child : [Base]]\n"
                      "other = 1\n");

    ASSERT_STR("Hello\\nthere", rein_get_subkey(c.cfg, "Child", "msg", "en", ""));
}

TEST(raw_blocks__an_unterminated_raw_block_fails_the_parse_but_keeps_earlier_keys)
{
    loaded_t c = load("[A]\nok = 1\nbroken = \"R(never closed\nmore text\n");

    TEST_ASSERT_FALSE(c.ok);
    ASSERT_INT(1, rein_get_int(c.cfg, "A", "ok", 0));
}

TEST(raw_blocks__an_unterminated_raw_block_makes_rein_wait_report_failure)
{
    loaded_t c = load("[A]\nbroken = \"R(never closed\n");

    TEST_ASSERT(rein_wait(c.cfg) == 0);
}

void run_multiline(void)
{
    SUITE_START();
    RUN(multi_line_values__a_trailing_backslash_continues_the_value_on_the_next_line);
    RUN(multi_line_values__continued_lines_are_trimmed_and_joined_with_a_single_space);
    RUN(multi_line_values__comments_are_removed_from_every_line_of_a_continued_value);
    RUN(multi_line_values__a_quoted_value_can_be_continued_across_lines);
    RUN(multi_line_values__escapes_in_a_continued_quoted_value_are_decoded);
    RUN(multi_line_values__a_continued_value_feeds_the_array_getters);
    RUN(multi_line_values__variables_are_expanded_inside_continued_values);
    RUN(multi_line_values__a_value_continued_at_the_end_of_the_file_keeps_what_was_collected);
    RUN(multi_line_values__a_section_header_after_a_continued_value_is_parsed_normally);
    RUN(multi_line_values__a_backslash_in_the_middle_of_a_value_is_an_ordinary_character);
    SUITE_END();
    SUITE_START();
    RUN(raw_blocks__a_single_line_raw_block_keeps_backslashes_and_as_they_are);
    RUN(raw_blocks__raw_blocks_do_not_decode_escapes);
    RUN(raw_blocks__a_raw_block_may_span_many_lines);
    RUN(raw_blocks__a_multi_line_raw_block_can_start_on_its_own_line);
    RUN(raw_blocks__comments_sections_and_assignments_inside_a_raw_block_are_plain_text);
    RUN(raw_blocks__a_trailing_backslash_in_a_raw_block_does_not_continue_the_line);
    RUN(raw_blocks__variables_are_expanded_in_raw_blocks_and_double_dollar_stays_a_literal_dollar);
    RUN(raw_blocks__raw_blocks_work_for_subkeys_and_in_inherited_sections);
    RUN(raw_blocks__an_unterminated_raw_block_fails_the_parse_but_keeps_earlier_keys);
    RUN(raw_blocks__an_unterminated_raw_block_makes_rein_wait_report_failure);
    SUITE_END();
}
