#include "test_util.h"

TEST(config_lifecycle__rein_alloc_returns_an_empty_config_that_answers_with_fallbacks)
{
    rein_config_t *cfg = rein_alloc();

    TEST_ASSERT(cfg != NULL);
    ASSERT_STR("fb", rein_get(cfg, "A", "x", "fb"));
    ASSERT_INT(5, rein_get_int(cfg, "A", "x", 5));
    TEST_ASSERT(rein_get_subkeys(cfg, "A", "x", NULL) == NULL);
    rein_destroy(cfg);
}

TEST(config_lifecycle__a_config_on_the_stack_is_released_with_rein_free)
{
    const char *p = fx_write("a.rein", "[A]\nx = 1\n");

    rein_config_t cfg = {0};
    TEST_ASSERT(rein_parse(&cfg, p, false));
    ASSERT_INT(1, rein_get_int(&cfg, "A", "x", 0));

    rein_free(&cfg);
    ASSERT_INT(0, rein_get_int(&cfg, "A", "x", 0));
}

TEST(config_lifecycle__a_config_can_be_reused_after_rein_free)
{
    const char *a = fx_write("a.rein", "[A]\nx = 1\n");
    const char *b = fx_write("b.rein", "[B]\ny = 2\n");

    rein_config_t cfg = {0};
    TEST_ASSERT(rein_parse(&cfg, a, false));
    rein_free(&cfg);
    TEST_ASSERT(rein_parse(&cfg, b, false));

    ASSERT_INT(2, rein_get_int(&cfg, "B", "y", 0));
    ASSERT_INT(-1, rein_get_int(&cfg, "A", "x", -1));
    rein_free(&cfg);
}

TEST(config_lifecycle__rein_free_twice_is_harmless)
{
    const char *p = fx_write("a.rein", "[A]\nx = 1\n");

    rein_config_t cfg = {0};
    rein_parse(&cfg, p, false);
    rein_free(&cfg);
    rein_free(&cfg);
}

TEST(config_lifecycle__parsing_a_second_file_replaces_the_first_one_completely)
{
    const char *a = fx_write("a.rein", "@set V = 1\n[A]\nx = ${V}\n[Gone]\ny = 1\n");
    const char *b = fx_write("b.rein", "[B]\nz = ${V}\n");

    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT(rein_parse(cfg, a, false));
    ASSERT_INT(1, rein_get_int(cfg, "A", "x", 0));

    TEST_ASSERT(rein_parse(cfg, b, false));
    ASSERT_STR("", rein_get(cfg, "B", "z", "<none>"));
    ASSERT_STR("<none>", rein_get(cfg, "A", "x", "<none>"));
    ASSERT_STR("<none>", rein_get(cfg, "Gone", "y", "<none>"));
    rein_destroy(cfg);
}

TEST(config_lifecycle__a_failed_parse_leaves_an_empty_still_usable_config)
{
    const char *good = fx_write("good.rein", "[A]\nx = 1\n");

    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT(rein_parse(cfg, good, false));
    TEST_ASSERT_FALSE(rein_parse(cfg, "/nonexistent/file.rein", false));
    ASSERT_INT(-1, rein_get_int(cfg, "A", "x", -1));

    TEST_ASSERT(rein_parse(cfg, good, false));
    ASSERT_INT(1, rein_get_int(cfg, "A", "x", -1));
    rein_destroy(cfg);
}

TEST(config_lifecycle__parsing_a_directory_fails)
{
    rein_config_t *cfg = rein_alloc();

    TEST_ASSERT_FALSE(rein_parse(cfg, fx_dir(), false));
    rein_destroy(cfg);
}

TEST(config_lifecycle__the_same_file_can_be_parsed_into_many_independent_configs)
{
    const char *p = fx_write("a.rein", "[A]\nx = 1\n");

    rein_config_t *one = rein_alloc();
    rein_config_t *two = rein_alloc();
    TEST_ASSERT(rein_parse(one, p, false));
    TEST_ASSERT(rein_parse(two, p, false));
    rein_destroy(one);

    ASSERT_INT(1, rein_get_int(two, "A", "x", 0));
    rein_destroy(two);
}

TEST(config_lifecycle__strings_returned_by_the_getters_stay_valid_until_the_config_is_destroyed)
{
    text_t text = {0};
    text_add(&text, "[A]\nfirst = alpha\n");
    for (int i = 0; i < 20000; ++i)
        text_add(&text, "k%d = value_number_%d\n", i, i);
    loaded_t c = load(text.data);

    const char *first = rein_get(c.cfg, "A", "first", "");
    const char *mid = rein_get(c.cfg, "A", "k10000", "");
    const char *last = rein_get(c.cfg, "A", "k19999", "");

    for (int i = 0; i < 20000; i += 3)
        (void)rein_get(c.cfg, "A", str_fmt("k%d", i), "");

    ASSERT_STR("alpha", first);
    ASSERT_STR("value_number_10000", mid);
    ASSERT_STR("value_number_19999", last);
    TEST_ASSERT(first == rein_get(c.cfg, "A", "first", ""));
}

TEST(null_arguments__every_entry_point_tolerates_null)
{
    rein_config_t *cfg = rein_alloc();

    TEST_ASSERT(rein_parse(NULL, "x.rein", false) == 0);
    TEST_ASSERT(rein_parse(cfg, NULL, false) == 0);
    TEST_ASSERT(rein_wait(NULL) == 0);
    rein_destroy(NULL);
    rein_free(NULL);
    rein_array_free(NULL);

    ASSERT_STR("fb", rein_get(NULL, "A", "x", "fb"));
    ASSERT_INT(4, rein_get_int(NULL, "A", "x", 4));
    TEST_ASSERT(rein_get_float(NULL, "A", "x", 4.5f) == 4.5f);
    ASSERT_INT(1, rein_get_bool(NULL, "A", "x", 1));
    TEST_ASSERT(rein_get_array(NULL, "A", "x", ';', NULL) == NULL);
    TEST_ASSERT(rein_get_subkeys(NULL, "A", "x", NULL) == NULL);
    ASSERT_STR("fb", rein_get_subkey(NULL, "A", "x", "y", "fb"));

    int ints[2];
    float floats[2];
    ASSERT_INT(0, rein_get_int_array(NULL, "A", "x", ';', ints, 2));
    ASSERT_INT(0, rein_get_float_array(NULL, "A", "x", ';', floats, 2));
    rein_destroy(cfg);
}

TEST(null_arguments__the_fallback_pointer_is_returned_as_is)
{
    loaded_t c = load("[A]\nx = 1\n");

    const char *fb = "my fallback";
    TEST_ASSERT(rein_get(c.cfg, "A", "missing", fb) == fb);
    TEST_ASSERT(rein_get(c.cfg, "A", "missing", NULL) == NULL);
}

void run_lifecycle(void)
{
    SUITE_START();
    RUN(config_lifecycle__rein_alloc_returns_an_empty_config_that_answers_with_fallbacks);
    RUN(config_lifecycle__a_config_on_the_stack_is_released_with_rein_free);
    RUN(config_lifecycle__a_config_can_be_reused_after_rein_free);
    RUN(config_lifecycle__rein_free_twice_is_harmless);
    RUN(config_lifecycle__parsing_a_second_file_replaces_the_first_one_completely);
    RUN(config_lifecycle__a_failed_parse_leaves_an_empty_still_usable_config);
    RUN(config_lifecycle__parsing_a_directory_fails);
    RUN(config_lifecycle__the_same_file_can_be_parsed_into_many_independent_configs);
    RUN(config_lifecycle__strings_returned_by_the_getters_stay_valid_until_the_config_is_destroyed);
    SUITE_END();
    SUITE_START();
    RUN(null_arguments__every_entry_point_tolerates_null);
    RUN(null_arguments__the_fallback_pointer_is_returned_as_is);
    SUITE_END();
}
