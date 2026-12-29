#include "test_util.h"

static const char *saved_text_as(rein_document_t *doc, const char *name)
{
    const char *p = fx_path(name);
    TEST_ASSERT(rein_doc_save_as(doc, p));
    return read_text(p);
}

static const char *saved_text(rein_document_t *doc)
{
    return saved_text_as(doc, "out.rein");
}

TEST(writer_file_layout__a_document_is_written_in_the_order_it_was_built)
{
    rein_document_t *doc = rein_doc_create_new_config(NULL, false);

    rein_doc_add_comment(doc, "generated");
    rein_doc_add_global_var(doc, "VERSION", "1.0", "");
    rein_doc_add_include(doc, "theme.rein", "base theme");
    rein_doc_add_section(doc, "App", "main section");
    rein_doc_add_value(doc, "App", "name", "Game", "display name");
    rein_doc_add_value(doc, "App", "title", "My Game", "");
    rein_doc_add_section(doc, "Other", "");
    rein_doc_add_value(doc, "Other", "x", "1", "");

    ASSERT_STR("# generated\n"
               "@set VERSION = 1.0\n"
               "@include \"theme.rein\"  # base theme\n"
               "\n"
               "# main section\n"
               "[App]\n"
               "name = Game  # display name\n"
               "title = \"My Game\"\n"
               "\n"
               "[Other]\n"
               "x = 1\n",
               saved_text(doc));
    rein_doc_free(doc);
}

TEST(writer_file_layout__rein_doc_add_blank_inserts_an_empty_line_between_header_directives)
{
    rein_document_t *doc = rein_doc_create_new_config(NULL, false);

    rein_doc_add_comment(doc, "top");
    rein_doc_add_blank(doc);
    rein_doc_add_global_var(doc, "A", "1", "");

    ASSERT_STR("# top\n\n@set A = 1\n", saved_text(doc));
    rein_doc_free(doc);
}

TEST(writer_file_layout__a_document_with_only_sections_has_no_header)
{
    rein_document_t *doc = rein_doc_create_new_config(NULL, false);

    rein_doc_add_value(doc, "A", "x", "1", "");
    rein_doc_add_value(doc, "B", "y", "2", "");

    ASSERT_STR("[A]\nx = 1\n\n[B]\ny = 2\n", saved_text(doc));
    rein_doc_free(doc);
}

TEST(writer_file_layout__an_empty_document_is_an_empty_file)
{
    rein_document_t *doc = rein_doc_create_new_config(NULL, false);

    ASSERT_STR("", saved_text(doc));
    rein_doc_free(doc);
}

TEST(writer_file_layout__subkeys_are_written_as_key_sub_and_key_a_b)
{
    rein_document_t *doc = rein_doc_create_new_config(NULL, false);

    const char *levels[] = {"warrior", "hp"};
    rein_doc_add_subkey_value(doc, "S", "pos", "x", "10", "");
    rein_doc_add_subkey_multi_value(doc, "S", "hero", levels, 2, "120", "");

    ASSERT_STR("[S]\npos[x] = 10\nhero[warrior][hp] = 120\n", saved_text(doc));
    rein_doc_free(doc);
}

TEST(writer_file_layout__a_parent_is_written_in_child_parent_form)
{
    rein_document_t *doc = rein_doc_create_new_config(NULL, false);

    rein_doc_add_value(doc, "Base", "health", "100", "");
    rein_doc_add_value(doc, "Child", "name", "Hero", "");
    rein_doc_set_section_parent(doc, "Child", "Base");

    const char *text = saved_text(doc);
    ASSERT_CONTAINS(text, "[Child : [Base]]\n");
    rein_doc_free(doc);
}

TEST(writer_quoting__only_values_that_need_quotes_get_them)
{
    rein_document_t *doc = rein_doc_create_new_config(NULL, false);

    rein_doc_add_value(doc, "S", "plain", "value", "");
    rein_doc_add_value(doc, "S", "number", "42", "");
    rein_doc_add_value(doc, "S", "space", "two words", "");
    rein_doc_add_value(doc, "S", "hash", "#ffaa00", "");
    rein_doc_add_value(doc, "S", "equals", "a=b", "");
    rein_doc_add_value(doc, "S", "empty", "", "");
    rein_doc_add_value(doc, "S", "padded", " x ", "");
    rein_doc_add_value(doc, "S", "quote", "say \"hi\"", "");
    rein_doc_add_value(doc, "S", "newline", "a\nb", "");
    rein_doc_add_value(doc, "S", "backslash_end", "C:\\dir\\", "");

    const char *text = saved_text(doc);
    ASSERT_CONTAINS(text, "plain = value\n");
    ASSERT_CONTAINS(text, "number = 42\n");
    ASSERT_CONTAINS(text, "space = \"two words\"\n");
    ASSERT_CONTAINS(text, "hash = \"#ffaa00\"\n");
    ASSERT_CONTAINS(text, "equals = \"a=b\"\n");
    ASSERT_CONTAINS(text, "empty = \"\"\n");
    ASSERT_CONTAINS(text, "padded = \" x \"\n");
    ASSERT_CONTAINS(text, "quote = \"say \\\"hi\\\"\"\n");
    ASSERT_CONTAINS(text, "newline = \"a\\nb\"\n");
    ASSERT_CONTAINS(text, "backslash_end = \"C:\\\\dir\\\\\"\n");
    rein_doc_free(doc);
}

TEST(writer_quoting__every_value_reads_back_unchanged)
{
    const char *values[] = {"plain",
                            "two words",
                            "#ffaa00",
                            "a=b",
                            "",
                            "  padded  ",
                            "say \"hi\" # now",
                            "line1\nline2\ttabbed\r",
                            "C:\\Games\\Rein\\",
                            "\\x41 and \\n are text",
                            "R(raw looking)R",
                            "Привіт, світе",
                            "trailing backslash \\"};

    rein_document_t *doc = rein_doc_create_new_config(NULL, false);
    for (int i = 0; i < (int)(sizeof(values) / sizeof(values[0])); ++i)
        rein_doc_add_value(doc, "V", str_fmt("k%d", i), values[i], "");
    const char *p = fx_path("rt.rein");
    TEST_ASSERT(rein_doc_save_as(doc, p));
    rein_doc_free(doc);

    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT(rein_parse(cfg, p, false));
    for (int i = 0; i < (int)(sizeof(values) / sizeof(values[0])); ++i)
        ASSERT_STR(values[i], rein_get(cfg, "V", str_fmt("k%d", i), "<missing>"));
    rein_destroy(cfg);
}

TEST(writer_quoting__a_trailing_comment_does_not_leak_into_the_value)
{
    rein_document_t *doc = rein_doc_create_new_config(NULL, false);
    rein_doc_add_value(doc, "S", "a", "1", "first comment");
    rein_doc_add_value(doc, "S", "b", "x y", "second # comment");
    const char *p = fx_path("c.rein");
    TEST_ASSERT(rein_doc_save_as(doc, p));
    rein_doc_free(doc);

    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT(rein_parse(cfg, p, false));
    ASSERT_STR("1", rein_get(cfg, "S", "a", ""));
    ASSERT_STR("x y", rein_get(cfg, "S", "b", ""));
    rein_destroy(cfg);
}

TEST(writer_editing__add_global_var_updates_an_existing_variable_instead_of_duplicating_it)
{
    rein_document_t *doc = rein_doc_create_new_config(NULL, false);

    rein_doc_add_global_var(doc, "V", "1", "");
    rein_doc_add_global_var(doc, "V", "2", "");
    rein_doc_add_global_var(doc, "W", "3", "");

    ASSERT_STR("@set V = 2\n@set W = 3\n", saved_text(doc));
    rein_doc_free(doc);
}

TEST(writer_editing__add_value_overwrites_in_place_and_keeps_the_key_order)
{
    rein_document_t *doc = rein_doc_create_new_config(NULL, false);

    rein_doc_add_value(doc, "S", "a", "1", "");
    rein_doc_add_value(doc, "S", "b", "2", "");
    rein_doc_add_value(doc, "S", "a", "10", "");

    ASSERT_STR("[S]\na = 10\nb = 2\n", saved_text(doc));
    rein_doc_free(doc);
}

TEST(writer_editing__add_section_twice_does_not_create_a_second_section)
{
    rein_document_t *doc = rein_doc_create_new_config(NULL, false);

    rein_doc_add_section(doc, "S", "");
    rein_doc_add_value(doc, "S", "a", "1", "");
    rein_doc_add_section(doc, "S", "");

    ASSERT_STR("[S]\na = 1\n", saved_text(doc));
    rein_doc_free(doc);
}

TEST(writer_editing__removing_values_subkeys_and_sections)
{
    rein_document_t *doc = rein_doc_create_new_config(NULL, false);

    rein_doc_add_value(doc, "A", "keep", "1", "");
    rein_doc_add_value(doc, "A", "drop", "2", "");
    rein_doc_add_subkey_value(doc, "A", "k", "x", "1", "");
    rein_doc_add_subkey_value(doc, "A", "k", "y", "2", "");
    rein_doc_add_value(doc, "B", "z", "3", "");

    rein_doc_remove_value(doc, "A", "drop");
    rein_doc_remove_subkey_value(doc, "A", "k", "x");
    rein_doc_remove_section(doc, "B");

    ASSERT_STR("[A]\nkeep = 1\nk[y] = 2\n", saved_text(doc));
    rein_doc_free(doc);
}

TEST(writer_editing__removing_something_that_does_not_exist_changes_nothing)
{
    rein_document_t *doc = rein_doc_create_new_config(NULL, false);
    rein_doc_add_value(doc, "A", "x", "1", "");

    rein_doc_remove_value(doc, "A", "nope");
    rein_doc_remove_value(doc, "Nope", "x");
    rein_doc_remove_subkey_value(doc, "A", "k", "nope");
    rein_doc_remove_section(doc, "Nope");

    ASSERT_STR("[A]\nx = 1\n", saved_text(doc));
    rein_doc_free(doc);
}

TEST(writer_editing__null_documents_and_arguments_are_ignored)
{
    rein_doc_add_comment(NULL, "x");
    rein_doc_add_blank(NULL);
    rein_doc_add_include(NULL, "x", "");
    rein_doc_add_global_var(NULL, "x", "1", "");
    rein_doc_add_section(NULL, "S", "");
    rein_doc_add_value(NULL, "S", "k", "v", "");
    rein_doc_remove_value(NULL, "S", "k");
    rein_doc_remove_section(NULL, "S");
    rein_doc_free(NULL);
    TEST_ASSERT_FALSE(rein_doc_save(NULL));
    TEST_ASSERT_FALSE(rein_doc_save_as(NULL, "/tmp/x"));
}

TEST(writer_stack_documents__rein_doc_init_and_rein_doc_clear_manage_a_document_you_own)
{
    const char *p = fx_path("stack.rein");

    rein_document_t doc;
    rein_doc_init(&doc, p);
    rein_doc_add_value(&doc, "A", "x", "1", "");
    TEST_ASSERT(rein_doc_save(&doc));
    rein_doc_clear(&doc);

    TEST_ASSERT(doc.section_count == 0);
    TEST_ASSERT(doc.directive_count == 0);

    rein_doc_add_value(&doc, "B", "y", "2", "");
    TEST_ASSERT(rein_doc_save_as(&doc, p));
    rein_doc_clear(&doc);

    ASSERT_STR("[B]\ny = 2\n", read_text(p));
}

TEST(writer_stack_documents__a_zero_initialised_document_works_with_rein_doc_load)
{
    const char *p = fx_write("in.rein", "[A]\nx = 1\n");

    rein_document_t doc = {0};
    TEST_ASSERT(rein_doc_load(&doc, p));
    rein_doc_add_value(&doc, "A", "y", "2", "");
    ASSERT_STR("[A]\nx = 1\ny = 2\n", saved_text_as(&doc, "out.rein"));
    rein_doc_clear(&doc);
}

TEST(writer_stack_documents__rein_doc_load_replaces_what_the_document_held_before)
{
    const char *p = fx_write("in.rein", "[New]\nz = 3\n");

    rein_document_t doc;
    rein_doc_init(&doc, NULL);
    rein_doc_add_value(&doc, "Old", "x", "1", "");
    TEST_ASSERT(rein_doc_load(&doc, p));

    ASSERT_STR("[New]\nz = 3\n", saved_text_as(&doc, "out.rein"));
    rein_doc_clear(&doc);
}

TEST(writer_loading_existing_files__a_missing_file_or_a_null_path_cannot_be_loaded)
{
    rein_document_t doc = {0};
    TEST_ASSERT_FALSE(rein_doc_load(&doc, "/nonexistent/file.rein"));
    TEST_ASSERT_FALSE(rein_doc_load(&doc, NULL));
    TEST_ASSERT_FALSE(rein_doc_load(NULL, "/tmp/x"));
    rein_doc_clear(&doc);
}

TEST(
    writer_loading_existing_files__continuation_lines_raw_blocks_inheritance_and_default_keys_survive_load_and_save)
{
    const char *src = fx_write("src.rein",
                               "lonely = 1\n"
                               "\n"
                               "[Base]\n"
                               "health = 100\n"
                               "list = a; \\\n"
                               "       b; \\\n"
                               "       c\n"
                               "raw = \"R(line one\n"
                               "line two # kept)R\"\n"
                               "\n"
                               "[Child : [Base]]\n"
                               "name = \"Hero\"\n"
                               "msg[en] = \"hello world\"\n");

    rein_document_t doc = {0};
    TEST_ASSERT(rein_doc_load(&doc, src));
    const char *dst = fx_path("dst.rein");
    TEST_ASSERT(rein_doc_save_as(&doc, dst));
    rein_doc_clear(&doc);

    rein_config_t *a = rein_alloc();
    rein_config_t *b = rein_alloc();
    TEST_ASSERT(rein_parse(a, src, false));
    TEST_ASSERT(rein_parse(b, dst, false));

    const char *keys[][2] = {{"Default", "lonely"},
                             {"Base", "health"},
                             {"Base", "list"},
                             {"Base", "raw"},
                             {"Child", "name"},
                             {"Child", "health"},
                             {"Child", "list"},
                             {"Child", "msg[en]"}};
    for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i)
    {
        const char *what = str_fmt("%s / %s", keys[i][0], keys[i][1]);
        const char *original = rein_get(a, keys[i][0], keys[i][1], NULL);
        TEST_ASSERT_NOT_NULL_MESSAGE(original, what);
        TEST_ASSERT_EQUAL_STRING_MESSAGE(original, rein_get(b, keys[i][0], keys[i][1], NULL), what);
    }
    ASSERT_STR("a; b; c", rein_get(b, "Base", "list", ""));
    ASSERT_STR("line one\nline two # kept", rein_get(b, "Base", "raw", ""));

    rein_destroy(a);
    rein_destroy(b);
}

TEST(writer_loading_existing_files__header_comments_are_kept_trailing_comments_are_dropped)
{
    const char *src = fx_write("src.rein",
                               "# project settings\n"
                               "\n"
                               "[App]   # section note\n"
                               "x = 1   # value note\n");

    rein_document_t doc = {0};
    TEST_ASSERT(rein_doc_load(&doc, src));
    const char *text = saved_text_as(&doc, "dst.rein");
    rein_doc_clear(&doc);

    ASSERT_CONTAINS(text, "# project settings");
    ASSERT_NOT_CONTAINS(text, "section note");
    ASSERT_NOT_CONTAINS(text, "value note");
    ASSERT_CONTAINS(text, "x = 1");
}

TEST(
    writer_loading_existing_files__set_and_include_after_the_first_section_are_moved_above_it_on_save)
{
    fx_write("extra.rein", "[Extra]\ne = 1\n");
    const char *src = fx_write("src.rein",
                               "[App]\n"
                               "x = 1\n"
                               "@set LATE = 5\n"
                               "@include \"extra.rein\"\n"
                               "y = ${LATE}\n");

    rein_document_t doc = {0};
    TEST_ASSERT(rein_doc_load(&doc, src));
    const char *text = saved_text_as(&doc, "dst.rein");
    rein_doc_clear(&doc);

    const char *set_pos = strstr(text, "@set LATE");
    const char *inc_pos = strstr(text, "@include");
    const char *sec_pos = strstr(text, "[App]");
    TEST_ASSERT(set_pos != NULL);
    TEST_ASSERT(inc_pos != NULL);
    TEST_ASSERT(sec_pos != NULL);
    TEST_ASSERT(set_pos < sec_pos);
    TEST_ASSERT(inc_pos < sec_pos);

    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT(rein_parse(cfg, str_fmt("%s/dst.rein", fx_dir()), false));
    ASSERT_INT(1, rein_get_int(cfg, "App", "x", 0));
    ASSERT_INT(1, rein_get_int(cfg, "Extra", "e", 0));
    rein_destroy(cfg);
}

TEST(writer_loading_existing_files__edit_a_real_config_change_add_and_remove_then_save_in_place)
{
    const char *p = fx_write("settings.rein",
                             "# user settings\n"
                             "[Video]\n"
                             "width = 1280\n"
                             "height = 720\n"
                             "vsync = yes\n"
                             "\n"
                             "[Audio]\n"
                             "volume = 0.5\n");

    rein_document_t doc = {0};
    TEST_ASSERT(rein_doc_load(&doc, p));
    rein_doc_add_value(&doc, "Video", "width", "1920", "");
    rein_doc_add_value(&doc, "Video", "height", "1080", "");
    rein_doc_remove_value(&doc, "Video", "vsync");
    rein_doc_add_value(&doc, "Audio", "muted", "no", "");
    rein_doc_add_value(&doc, "Controls", "jump", "Space bar", "");
    TEST_ASSERT(rein_doc_save(&doc));
    rein_doc_clear(&doc);

    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT(rein_parse(cfg, p, false));
    ASSERT_INT(1920, rein_get_int(cfg, "Video", "width", 0));
    ASSERT_INT(1080, rein_get_int(cfg, "Video", "height", 0));
    ASSERT_INT(7, rein_get_bool(cfg, "Video", "vsync", 7));
    TEST_ASSERT(rein_get_float(cfg, "Audio", "volume", 0) == 0.5f);
    ASSERT_INT(0, rein_get_bool(cfg, "Audio", "muted", 1));
    ASSERT_STR("Space bar", rein_get(cfg, "Controls", "jump", ""));
    rein_destroy(cfg);
}

TEST(
    writer_round_trips_through_the_parser__every_writer_feature_produces_a_file_the_parser_understands)
{
    fx_write("theme.rein", "[Theme]\nname = dark\n");
    const char *p = fx_path("all.rein");

    rein_document_t *doc = rein_doc_create_new_config(p, false);
    rein_doc_add_comment(doc, "everything at once");
    rein_doc_add_global_var(doc, "BASE", "assets", "");
    rein_doc_add_include(doc, "theme.rein", "");
    rein_doc_add_blank(doc);

    rein_doc_add_value(doc, "Base", "health", "100", "");
    rein_doc_add_value(doc, "Base", "speed", "5.5", "");
    rein_doc_add_value(doc, "Player", "name", "Sir Hero", "");
    rein_doc_add_value(doc, "Player", "texture", "${BASE}/player.png", "");
    rein_doc_add_value(doc, "Player", "tags", "a; b; c", "");
    rein_doc_set_section_parent(doc, "Player", "Base");

    const char *levels[] = {"warrior", "hp"};
    rein_doc_add_subkey_value(doc, "Player", "anim", "idle", "0; 1; 2", "");
    rein_doc_add_subkey_multi_value(doc, "Player", "stats", levels, 2, "120", "");
    TEST_ASSERT(rein_doc_save(doc));
    rein_doc_free(doc);

    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT(rein_parse(cfg, p, false));

    ASSERT_STR("dark", rein_get(cfg, "Theme", "name", ""));
    ASSERT_INT(100, rein_get_int(cfg, "Player", "health", 0));
    TEST_ASSERT(rein_get_float(cfg, "Player", "speed", 0) == 5.5f);
    ASSERT_STR("Sir Hero", rein_get(cfg, "Player", "name", ""));
    ASSERT_STR("assets/player.png", rein_get(cfg, "Player", "texture", ""));

    int n = 0;
    char **tags = rein_get_array(cfg, "Player", "tags", ';', &n);
    ASSERT_INT(3, n);
    rein_array_free(tags);

    ASSERT_STR("0; 1; 2", rein_get_subkey(cfg, "Player", "anim", "idle", ""));
    ASSERT_STR("120", rein_get_subkey_multi(cfg, "Player", "stats", levels, 2, ""));
    rein_destroy(cfg);
}

TEST(writer_round_trips_through_the_parser__a_saved_file_can_be_parsed_in_the_background)
{
    const char *p = fx_path("async.rein");

    rein_document_t *doc = rein_doc_create_new_config(p, false);
    for (int i = 0; i < 500; ++i)
        rein_doc_add_value(doc, "S", str_fmt("k%d", i), str_fmt("%d", i), "");
    TEST_ASSERT(rein_doc_save(doc));
    rein_doc_free(doc);

    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT(rein_parse(cfg, p, true));
    TEST_ASSERT(rein_wait(cfg) == 1);
    ASSERT_INT(499, rein_get_int(cfg, "S", "k499", -1));
    rein_destroy(cfg);
}

TEST(writer_round_trips_through_the_parser__saving_twice_produces_identical_files)
{
    rein_document_t *doc = rein_doc_create_new_config(NULL, false);
    rein_doc_add_comment(doc, "stable");
    rein_doc_add_value(doc, "S", "a", "x y", "note");
    rein_doc_add_value(doc, "T", "b", "2", "");

    const char *first = saved_text_as(doc, "one.rein");
    const char *second = saved_text_as(doc, "two.rein");
    ASSERT_STR(second, first);
    rein_doc_free(doc);
}

TEST(writer_round_trips_through_the_parser__load_save_load_again_gives_a_stable_file)
{
    const char *src =
        fx_write("src.rein",
                 "# header\n@set V = 1\n\n[Base]\na = 1\n\n[Child : [Base]]\nb = \"two words\"\n");

    rein_document_t doc = {0};
    TEST_ASSERT(rein_doc_load(&doc, src));
    const char *once = saved_text_as(&doc, "once.rein");
    rein_doc_clear(&doc);

    TEST_ASSERT(rein_doc_load(&doc, str_fmt("%s/once.rein", fx_dir())));
    const char *twice = saved_text_as(&doc, "twice.rein");
    rein_doc_clear(&doc);

    ASSERT_STR(twice, once);
}

void run_writer_extra(void)
{
    SUITE_START();
    RUN(writer_file_layout__a_document_is_written_in_the_order_it_was_built);
    RUN(writer_file_layout__rein_doc_add_blank_inserts_an_empty_line_between_header_directives);
    RUN(writer_file_layout__a_document_with_only_sections_has_no_header);
    RUN(writer_file_layout__an_empty_document_is_an_empty_file);
    RUN(writer_file_layout__subkeys_are_written_as_key_sub_and_key_a_b);
    RUN(writer_file_layout__a_parent_is_written_in_child_parent_form);
    SUITE_END();
    SUITE_START();
    RUN(writer_quoting__only_values_that_need_quotes_get_them);
    RUN(writer_quoting__every_value_reads_back_unchanged);
    RUN(writer_quoting__a_trailing_comment_does_not_leak_into_the_value);
    SUITE_END();
    SUITE_START();
    RUN(writer_editing__add_global_var_updates_an_existing_variable_instead_of_duplicating_it);
    RUN(writer_editing__add_value_overwrites_in_place_and_keeps_the_key_order);
    RUN(writer_editing__add_section_twice_does_not_create_a_second_section);
    RUN(writer_editing__removing_values_subkeys_and_sections);
    RUN(writer_editing__removing_something_that_does_not_exist_changes_nothing);
    RUN(writer_editing__null_documents_and_arguments_are_ignored);
    SUITE_END();
    SUITE_START();
    RUN(writer_stack_documents__rein_doc_init_and_rein_doc_clear_manage_a_document_you_own);
    RUN(writer_stack_documents__a_zero_initialised_document_works_with_rein_doc_load);
    RUN(writer_stack_documents__rein_doc_load_replaces_what_the_document_held_before);
    SUITE_END();
    SUITE_START();
    RUN(writer_loading_existing_files__a_missing_file_or_a_null_path_cannot_be_loaded);
    RUN(writer_loading_existing_files__continuation_lines_raw_blocks_inheritance_and_default_keys_survive_load_and_save);
    RUN(writer_loading_existing_files__header_comments_are_kept_trailing_comments_are_dropped);
    RUN(writer_loading_existing_files__set_and_include_after_the_first_section_are_moved_above_it_on_save);
    RUN(writer_loading_existing_files__edit_a_real_config_change_add_and_remove_then_save_in_place);
    SUITE_END();
    SUITE_START();
    RUN(writer_round_trips_through_the_parser__every_writer_feature_produces_a_file_the_parser_understands);
    RUN(writer_round_trips_through_the_parser__a_saved_file_can_be_parsed_in_the_background);
    RUN(writer_round_trips_through_the_parser__saving_twice_produces_identical_files);
    RUN(writer_round_trips_through_the_parser__load_save_load_again_gives_a_stable_file);
    SUITE_END();
}
