#include "test_util.h"

TEST(escapes_parser__inside_a_quoted_value_does_not_end_the_string_or_start_a_comment)
{
    loaded_t c = load("[A]\na = \"say \\\"hi\\\" # not a comment\" # real comment\n");
    ASSERT_STR("say \"hi\" # not a comment", rein_get(c.cfg, "A", "a", "<missing>"));
}

TEST(escapes_parser__backslash_n_t_r_are_decoded_inside_quotes)
{
    loaded_t c = load("[A]\nb = \"tab\\there\\nnl\\\\x\\r\"\n");
    ASSERT_STR("tab\there\nnl\\x\r", rein_get(c.cfg, "A", "b", "<missing>"));
}

TEST(escapes_parser__xhh_hex_escapes)
{
    loaded_t c = load("[A]\nh1 = \"\\x41\\x62\\x1b[0m\"\nh2 = \"\\x00 \\xZZ \\x4 \\x4g\"\nh3 = "
                      "\"\\x52(not raw)\"\n");
    ASSERT_STR("Ab\x1b[0m", rein_get(c.cfg, "A", "h1", "<missing>"));
    ASSERT_STR("\\x00 \\xZZ \\x4 \\x4g",
               rein_get(c.cfg, "A", "h2", "<missing>"));
    ASSERT_STR("R(not raw)", rein_get(c.cfg, "A", "h3", "<missing>"));
}

TEST(escapes_parser__unknown_escapes_keep_their_backslash)
{
    loaded_t c = load("[A]\nc = \"C:\\dir\\file\"\n");
    ASSERT_STR("C:\\dir\\file", rein_get(c.cfg, "A", "c", "<missing>"));
}

TEST(escapes_parser__escaped_backslash_at_the_end_of_a_quoted_value_is_not_a_line_continuation)
{
    loaded_t c = load("[A]\nd = \"x\\\\\"\nafter = 1\n");
    ASSERT_STR("x\\", rein_get(c.cfg, "A", "d", "<missing>"));
    ASSERT_INT(1, rein_get_int(c.cfg, "A", "after", 0));
}

TEST(escapes_parser__legacy_c_dir_unterminated_by_the_new_rules_is_still_read_literally)
{
    loaded_t c = load("[A]\ne = \"C:\\dir\\\"\nafter = 1\n");
    ASSERT_STR("C:\\dir\\", rein_get(c.cfg, "A", "e", "<missing>"));
    ASSERT_INT(1, rein_get_int(c.cfg, "A", "after", 0));
}

TEST(escapes_parser__unquoted_values_have_no_escapes)
{
    loaded_t c = load("[A]\nf = a\\nb\n");
    ASSERT_STR("a\\nb", rein_get(c.cfg, "A", "f", "<missing>"));
}

TEST(escapes_parser__double_dollar_is_a_literal_dollar_sign_also_in_front_of_a_brace)
{
    loaded_t c = load("@set X = 1\n[A]\ng = $${X} $X ${X} $$\nh = \"$${X}\"\nr = \"R($$x)R\"\n");
    ASSERT_STR("${X} $X 1 $", rein_get(c.cfg, "A", "g", "<missing>"));
    ASSERT_STR("${X}", rein_get(c.cfg, "A", "h", "<missing>"));
    ASSERT_STR("$x", rein_get(c.cfg, "A", "r", "<missing>"));
}

TEST(escapes_parser__quoted_value_continued_over_several_lines)
{
    loaded_t c = load("[A]\ni = \"a \\\n   b\\tc\"\n");
    ASSERT_STR("a b\tc", rein_get(c.cfg, "A", "i", "<missing>"));
}

TEST(escapes_parser__expanded_variables_are_inserted_verbatim_and_not_unescaped_again)
{
    loaded_t c = load("@set P = \"C:\\\\new\"\n@set Q = \"a\\\"b\"\n[A]\nj = \"${P}\\n\"\nk = "
                      "${P}\nl = ${Q}\n");
    ASSERT_STR("C:\\new\n", rein_get(c.cfg, "A", "j", "<missing>"));
    ASSERT_STR("C:\\new", rein_get(c.cfg, "A", "k", "<missing>"));
    ASSERT_STR("a\"b", rein_get(c.cfg, "A", "l", "<missing>"));
}

TEST(escapes_parser__an_escaped_quote_before_keeps_the_inside_the_value)
{
    loaded_t c = load("[A]\nm = \"a\\\"#b\" # c\n");
    ASSERT_STR("a\"#b", rein_get(c.cfg, "A", "m", "<missing>"));
}

TEST(escapes_parser__raw_blocks_have_no_backslash_escapes)
{
    loaded_t c = load("[A]\nn = \"R(a\\nb\\\"c)R\"\n");
    ASSERT_STR("a\\nb\\\"c", rein_get(c.cfg, "A", "n", "<missing>"));
}

static unsigned next_random(unsigned long long *seed)
{
    *seed = *seed * 6364136223846793005ULL + 1442695040888963407ULL;
    return (unsigned)(*seed >> 33);
}

TEST(escapes_writer_round_trip__random_tricky_values_survive_save_parse_unchanged)
{
    const char alphabet[] = {'a',  'b',  'n',  't',    'R',    '(', ')', '{',  '}',
                             '[',  ']',  ' ',  '\\',   '"',    '#', '=', '\n', '\t',
                             '\r', '\v', '\f', '\x01', '\x1b', 'x', '4', '1'};
    const int na = (int)sizeof(alphabet);
    unsigned long long seed = 12345;

    const char *path = fx_path("fuzz.rein");
    int checked = 0;

    for (int round = 0; round < 60; ++round)
    {
        char values[50][11];
        rein_document_t *doc = rein_doc_create_new_config(path, false);
        for (int k = 0; k < 50; ++k)
        {
            int len = (int)(next_random(&seed) % 11);
            for (int i = 0; i < len; ++i)
                values[k][i] = alphabet[next_random(&seed) % na];
            values[k][len] = '\0';
            rein_doc_add_value(doc, "S", str_fmt("k%d", k), values[k], "");
        }
        TEST_ASSERT(rein_doc_save(doc));
        rein_doc_free(doc);

        rein_config_t *cfg = rein_alloc();
        TEST_ASSERT(rein_parse(cfg, path, false));
        for (int k = 0; k < 50; ++k)
        {
            TEST_ASSERT_EQUAL_STRING_MESSAGE(values[k],
                                             rein_get(cfg, "S", str_fmt("k%d", k), "<missing>"),
                                             str_fmt("value #%d of round %d", k, round));
            ++checked;
        }
        rein_destroy(cfg);
    }
    ASSERT_INT(3000, checked);
}

TEST(escapes_writer_round_trip__hand_picked_values_that_look_like_syntax_round_trip)
{
    const char *values[] = {"R(",
                            "R(x)R",
                            "R( # not a comment",
                            "R(a\nb)R\"",
                            "\"R(x)R\"",
                            ")R\"",
                            "\\",
                            "\\\\",
                            "\"",
                            "a\\",
                            "\\n",
                            "C:\\new\\table",
                            "x # y",
                            "k = v",
                            "  padded  ",
                            "\t",
                            "\x01\x1b[0m",
                            "\v",
                            "end\\\\",
                            "[Section]",
                            "@include \"x\"",
                            "@set A = 1",
                            "# comment-looking",
                            "line1\r\nline2",
                            "tail\n",
                            "\n"};
    const char *path = fx_path("hand.rein");
    rein_document_t *doc = rein_doc_create_new_config(path, false);
    for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); ++i)
        rein_doc_add_value(doc, "S", str_fmt("k%d", (int)i), values[i], "");
    TEST_ASSERT(rein_doc_save(doc));
    rein_doc_free(doc);

    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT(rein_parse(cfg, path, false));
    for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); ++i)
    {
        TEST_ASSERT_EQUAL_STRING_MESSAGE(values[i],
                                         rein_get(cfg, "S", str_fmt("k%d", (int)i), "<missing>"),
                                         str_fmt("value #%zu", i));
    }
    rein_destroy(cfg);
}

TEST(escapes_writer_round_trip__var_refs_stays_live_and_double_dollar_gives_a_literal_dollar)
{
    const char *path = fx_path("g.rein");
    rein_document_t *doc = rein_doc_create_new_config(path, false);
    rein_doc_add_global_var(doc, "VERSION", "1.0", "");
    rein_doc_add_value(doc, "S", "live", "v${VERSION}", "");
    rein_doc_add_value(doc, "S", "lit", "$${VERSION}", "");
    TEST_ASSERT(rein_doc_save(doc));
    rein_doc_free(doc);

    const char *text = read_text(path);
    ASSERT_CONTAINS(text, "live = v${VERSION}");
    ASSERT_CONTAINS(text, "lit = $${VERSION}");

    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT(rein_parse(cfg, path, false));
    ASSERT_STR("v1.0", rein_get(cfg, "S", "live", ""));
    ASSERT_STR("${VERSION}", rein_get(cfg, "S", "lit", ""));
    rein_destroy(cfg);
}

TEST(escapes_writer_round_trip__load_save_of_a_file_with_escapes_reads_back_the_same_values)
{
    const char *in = fx_write("in.rein",
                              "@set X = 1\n"
                              "[S]\n"
                              "quote = \"a\\\"b # c\"\n"
                              "path  = \"C:\\\\x\\\\y\"\n"
                              "tab   = \"t\\tt\"\n"
                              "nl    = \"l1\\nl2\"\n"
                              "dollar = $${X}\n"
                              "live  = ${X}\n"
                              "plain = C:\\temp\\file\n"
                              "unk   = \"C:\\dir\\file\"\n");
    const char *out = fx_path("out.rein");

    rein_document_t *doc = rein_doc_create_new_config(NULL, false);
    TEST_ASSERT(rein_doc_load(doc, in));
    TEST_ASSERT(rein_doc_save_as(doc, out));
    rein_doc_free(doc);

    const char *text = read_text(out);
    ASSERT_CONTAINS(text, "dollar = $${X}"); // '$$' is not decoded by load //
    ASSERT_CONTAINS(text, "live = ${X}");    // '${}' is not expanded by load //

    rein_config_t *a = rein_alloc(), *b = rein_alloc();
    TEST_ASSERT(rein_parse(a, in, false));
    TEST_ASSERT(rein_parse(b, out, false));
    const char *keys[] = {"quote", "path", "tab", "nl", "dollar", "live", "plain", "unk"};
    for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i)
        TEST_ASSERT_EQUAL_STRING_MESSAGE(rein_get(a, "S", keys[i], "<missing>"),
                                         rein_get(b, "S", keys[i], "<missing2>"),
                                         keys[i]);
    ASSERT_STR("a\"b # c", rein_get(b, "S", "quote", ""));
    ASSERT_STR("C:\\x\\y", rein_get(b, "S", "path", ""));
    ASSERT_STR("${X}", rein_get(b, "S", "dollar", ""));
    rein_destroy(a);
    rein_destroy(b);
}

void run_escapes(void)
{
    SUITE_START();
    RUN(escapes_parser__inside_a_quoted_value_does_not_end_the_string_or_start_a_comment);
    RUN(escapes_parser__backslash_n_t_r_are_decoded_inside_quotes);
    RUN(escapes_parser__xhh_hex_escapes);
    RUN(escapes_parser__unknown_escapes_keep_their_backslash);
    RUN(escapes_parser__escaped_backslash_at_the_end_of_a_quoted_value_is_not_a_line_continuation);
    RUN(escapes_parser__legacy_c_dir_unterminated_by_the_new_rules_is_still_read_literally);
    RUN(escapes_parser__unquoted_values_have_no_escapes);
    RUN(escapes_parser__double_dollar_is_a_literal_dollar_sign_also_in_front_of_a_brace);
    RUN(escapes_parser__quoted_value_continued_over_several_lines);
    RUN(escapes_parser__expanded_variables_are_inserted_verbatim_and_not_unescaped_again);
    RUN(escapes_parser__an_escaped_quote_before_keeps_the_inside_the_value);
    RUN(escapes_parser__raw_blocks_have_no_backslash_escapes);
    SUITE_END();
    SUITE_START();
    RUN(escapes_writer_round_trip__random_tricky_values_survive_save_parse_unchanged);
    RUN(escapes_writer_round_trip__hand_picked_values_that_look_like_syntax_round_trip);
    RUN(escapes_writer_round_trip__var_refs_stays_live_and_double_dollar_gives_a_literal_dollar);
    RUN(escapes_writer_round_trip__load_save_of_a_file_with_escapes_reads_back_the_same_values);
    SUITE_END();
}
