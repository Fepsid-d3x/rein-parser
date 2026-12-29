#include "test_util.h"

TEST(sections_and_keys__several_sections_in_one_file)
{
    loaded_t c = load("\n"
                      "[Window]\n"
                      "width = 1280\n"
                      "height = 720\n"
                      "\n"
                      "[Audio]\n"
                      "volume = 0.8\n");

    ASSERT_INT(1280, rein_get_int(c.cfg, "Window", "width", 0));
    ASSERT_INT(720, rein_get_int(c.cfg, "Window", "height", 0));
    TEST_ASSERT(rein_get_float(c.cfg, "Audio", "volume", 0) == 0.8f);
}

TEST(sections_and_keys__a_repeated_section_header_adds_to_the_same_section)
{
    loaded_t c = load("\n"
                      "[A]\n"
                      "x = 1\n"
                      "\n"
                      "[B]\n"
                      "y = 2\n"
                      "\n"
                      "[A]\n"
                      "z = 3\n");

    ASSERT_INT(1, rein_get_int(c.cfg, "A", "x", 0));
    ASSERT_INT(3, rein_get_int(c.cfg, "A", "z", 0));
    ASSERT_INT(2, rein_get_int(c.cfg, "B", "y", 0));
}

TEST(sections_and_keys__the_last_assignment_of_a_key_wins)
{
    loaded_t c = load("[A]\nx = 1\nx = 2\nx = 3\n");

    ASSERT_INT(3, rein_get_int(c.cfg, "A", "x", 0));
}

TEST(sections_and_keys__whitespace_around_section_names_keys_and_values_is_ignored)
{
    loaded_t c = load("[   Spaced Name   ]\n\t key \t=\t value with spaces \t\n");

    ASSERT_STR("value with spaces", rein_get(c.cfg, "Spaced Name", "key", ""));
}

TEST(sections_and_keys__only_the_first_separates_key_and_value)
{
    loaded_t c = load("[A]\nurl = http://host/path?a=b&c=d\neq = ==\n");

    ASSERT_STR("http://host/path?a=b&c=d", rein_get(c.cfg, "A", "url", ""));
    ASSERT_STR("==", rein_get(c.cfg, "A", "eq", ""));
}

TEST(sections_and_keys__lines_without_and_unknown_text_are_ignored)
{
    loaded_t c = load("[A]\njust some words\nx = 1\nanother stray line\ny = 2\n");

    TEST_ASSERT(c.ok);
    ASSERT_INT(1, rein_get_int(c.cfg, "A", "x", 0));
    ASSERT_INT(2, rein_get_int(c.cfg, "A", "y", 0));
}

TEST(sections_and_keys__keys_and_section_names_may_contain_dots_digits_and_spaces)
{
    loaded_t c = load("[Window.Main]\nsize.w = 800\nmy key = 5\n[123]\n7 = seven\n");

    ASSERT_INT(800, rein_get_int(c.cfg, "Window.Main", "size.w", 0));
    ASSERT_INT(5, rein_get_int(c.cfg, "Window.Main", "my key", 0));
    ASSERT_STR("seven", rein_get(c.cfg, "123", "7", ""));
}

TEST(sections_and_keys__a_comment_after_a_section_header_is_ignored)
{
    loaded_t c = load("[App]   # the main section\nx = 1\n");

    ASSERT_INT(1, rein_get_int(c.cfg, "App", "x", 0));
}

TEST(sections_and_keys__keys_before_the_first_header_and_an_explicit_default_share_one_section)
{
    loaded_t c = load("first = 1\n[Default]\nsecond = 2\n");

    ASSERT_INT(1, rein_get_int(c.cfg, "Default", "first", 0));
    ASSERT_INT(2, rein_get_int(c.cfg, "Default", "second", 0));
}

TEST(sections_and_keys__the_same_key_name_in_different_sections_is_independent)
{
    loaded_t c = load("[A]\nname = a\n[B]\nname = b\n");

    ASSERT_STR("a", rein_get(c.cfg, "A", "name", ""));
    ASSERT_STR("b", rein_get(c.cfg, "B", "name", ""));
}

TEST(sections_and_keys__a_file_without_a_trailing_newline_is_read_completely)
{
    loaded_t c = load("[A]\nx = 5");

    ASSERT_INT(5, rein_get_int(c.cfg, "A", "x", 0));
}

TEST(sections_and_keys__an_empty_file_and_a_comments_only_file_parse_successfully)
{
    loaded_t empty = load("");
    TEST_ASSERT(empty.ok);
    ASSERT_STR("<none>", rein_get(empty.cfg, "A", "x", "<none>"));

    loaded_t comments = load("# nothing here\n   # still nothing\n\n\n");
    TEST_ASSERT(comments.ok);
    ASSERT_STR("<none>", rein_get(comments.cfg, "A", "x", "<none>"));
}

TEST(sections_and_keys__null_section_or_key_arguments_return_the_fallback)
{
    loaded_t c = load("[A]\nx = 1\n");

    ASSERT_STR("fb", rein_get(c.cfg, NULL, "x", "fb"));
    ASSERT_STR("fb", rein_get(c.cfg, "A", NULL, "fb"));
    ASSERT_STR("fb", rein_get(NULL, "A", "x", "fb"));
}

TEST(comments_and_quoting__full_line_and_trailing_comments)
{
    loaded_t c = load("\n"
                      "# heading\n"
                      "   # indented comment\n"
                      "[A]\n"
                      "x = 1  # trailing\n"
                      "y = 2#glued\n");

    ASSERT_INT(1, rein_get_int(c.cfg, "A", "x", 0));
    ASSERT_INT(2, rein_get_int(c.cfg, "A", "y", 0));
}

TEST(comments_and_quoting__an_unquoted_ends_the_value)
{
    loaded_t c = load("[A]\ncolor = #ffaa00\nname = pre#post\n");

    ASSERT_STR("", rein_get(c.cfg, "A", "color", "<missing>"));
    ASSERT_STR("pre", rein_get(c.cfg, "A", "name", ""));
}

TEST(comments_and_quoting__a_quoted_belongs_to_the_value)
{
    loaded_t c = load("[A]\ncolor = \"#ffaa00\"   # accent\n");

    ASSERT_STR("#ffaa00", rein_get(c.cfg, "A", "color", ""));
}

TEST(comments_and_quoting__quotes_keep_leading_and_trailing_spaces)
{
    loaded_t c = load("[A]\npadded = \"  keep me  \"\nplain =   trimmed   \n");

    ASSERT_STR("  keep me  ", rein_get(c.cfg, "A", "padded", ""));
    ASSERT_STR("trimmed", rein_get(c.cfg, "A", "plain", ""));
}

TEST(comments_and_quoting__quotes_only_count_at_both_ends_of_the_value)
{
    loaded_t c = load("[A]\nmid = say \"hi\" now\nlone = \"abc\nsingle = 'x'\n");

    ASSERT_STR("say \"hi\" now", rein_get(c.cfg, "A", "mid", ""));
    ASSERT_STR("\"abc", rein_get(c.cfg, "A", "lone", ""));
    ASSERT_STR("'x'", rein_get(c.cfg, "A", "single", ""));
}

TEST(comments_and_quoting__an_empty_quoted_value_is_an_empty_string)
{
    loaded_t c = load("[A]\nk = \"\"\n");

    ASSERT_STR("", rein_get(c.cfg, "A", "k", "<missing>"));
}

TEST(file_formats__windows_line_endings)
{
    loaded_t c = load("[A]\r\nx = 1\r\nname = \"quoted\"\r\nlist = a; \\\r\n  b\r\n");

    ASSERT_INT(1, rein_get_int(c.cfg, "A", "x", 0));
    ASSERT_STR("quoted", rein_get(c.cfg, "A", "name", ""));
    ASSERT_STR("a; b", rein_get(c.cfg, "A", "list", ""));
}

TEST(file_formats__a_utf_8_byte_order_mark_is_ignored)
{
    loaded_t c = load("\xEF\xBB\xBF[A]\nx = 1\n");

    ASSERT_INT(1, rein_get_int(c.cfg, "A", "x", 0));
}

TEST(file_formats__utf_8_text_in_keys_sections_and_values)
{
    loaded_t c = load("[Гра]\nназва = \"Привіт, світе! 你好 🎮\"\n");

    ASSERT_STR("Привіт, світе! 你好 🎮", rein_get(c.cfg, "Гра", "назва", ""));
}

TEST(file_formats__very_long_lines_are_read_in_full)
{
    char *big = tmp_alloc(300001);
    memset(big, 'x', 300000);
    loaded_t c = load(str_fmt("[A]\nbig = %s\nafter = 1\n", big));

    TEST_ASSERT_EQUAL_UINT(strlen(big), strlen(rein_get(c.cfg, "A", "big", "")));
    ASSERT_INT(1, rein_get_int(c.cfg, "A", "after", 0));
}

TEST(file_formats__thousands_of_sections)
{
    text_t text = {0};
    for (int i = 0; i < 4000; ++i)
        text_add(&text, "[S%d]\nid = %d\n", i, i);
    loaded_t c = load(text.data);

    TEST_ASSERT(c.ok);
    ASSERT_INT(0, rein_get_int(c.cfg, "S0", "id", -1));
    ASSERT_INT(1999, rein_get_int(c.cfg, "S1999", "id", -1));
    ASSERT_INT(3999, rein_get_int(c.cfg, "S3999", "id", -1));
    ASSERT_INT(-1, rein_get_int(c.cfg, "S4000", "id", -1));
}

TEST(file_formats__tens_of_thousands_of_keys_in_one_section)
{
    text_t text = {0};
    text_add(&text, "[Big]\n");
    for (int i = 0; i < 30000; ++i)
        text_add(&text, "key%d = %d\n", i, i * 2);
    loaded_t c = load(text.data);

    TEST_ASSERT(c.ok);
    ASSERT_INT(0, rein_get_int(c.cfg, "Big", "key0", -1));
    ASSERT_INT(24690, rein_get_int(c.cfg, "Big", "key12345", -1));
    ASSERT_INT(59998, rein_get_int(c.cfg, "Big", "key29999", -1));
}

void run_syntax(void)
{
    SUITE_START();
    RUN(sections_and_keys__several_sections_in_one_file);
    RUN(sections_and_keys__a_repeated_section_header_adds_to_the_same_section);
    RUN(sections_and_keys__the_last_assignment_of_a_key_wins);
    RUN(sections_and_keys__whitespace_around_section_names_keys_and_values_is_ignored);
    RUN(sections_and_keys__only_the_first_separates_key_and_value);
    RUN(sections_and_keys__lines_without_and_unknown_text_are_ignored);
    RUN(sections_and_keys__keys_and_section_names_may_contain_dots_digits_and_spaces);
    RUN(sections_and_keys__a_comment_after_a_section_header_is_ignored);
    RUN(sections_and_keys__keys_before_the_first_header_and_an_explicit_default_share_one_section);
    RUN(sections_and_keys__the_same_key_name_in_different_sections_is_independent);
    RUN(sections_and_keys__a_file_without_a_trailing_newline_is_read_completely);
    RUN(sections_and_keys__an_empty_file_and_a_comments_only_file_parse_successfully);
    RUN(sections_and_keys__null_section_or_key_arguments_return_the_fallback);
    SUITE_END();
    SUITE_START();
    RUN(comments_and_quoting__full_line_and_trailing_comments);
    RUN(comments_and_quoting__an_unquoted_ends_the_value);
    RUN(comments_and_quoting__a_quoted_belongs_to_the_value);
    RUN(comments_and_quoting__quotes_keep_leading_and_trailing_spaces);
    RUN(comments_and_quoting__quotes_only_count_at_both_ends_of_the_value);
    RUN(comments_and_quoting__an_empty_quoted_value_is_an_empty_string);
    SUITE_END();
    SUITE_START();
    RUN(file_formats__windows_line_endings);
    RUN(file_formats__a_utf_8_byte_order_mark_is_ignored);
    RUN(file_formats__utf_8_text_in_keys_sections_and_values);
    RUN(file_formats__very_long_lines_are_read_in_full);
    RUN(file_formats__thousands_of_sections);
    RUN(file_formats__tens_of_thousands_of_keys_in_one_section);
    SUITE_END();
}
