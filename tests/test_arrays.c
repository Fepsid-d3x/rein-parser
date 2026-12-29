#include "test_util.h"

TEST(arrays__rein_get_array_splits_on_the_delimiter_and_trims_every_item)
{
    loaded_t c = load("[App]\ntags = alpha ;  beta;gamma  \n");

    int n = -1;
    char **arr = rein_get_array(c.cfg, "App", "tags", ';', &n);

    TEST_ASSERT(arr != NULL);
    ASSERT_INT(3, n);
    ASSERT_STRINGS(arr, "alpha", "beta", "gamma");
    TEST_ASSERT(arr[3] == NULL);
    rein_array_free(arr);
}

TEST(arrays__rein_get_array_works_with_any_delimiter_character)
{
    loaded_t c = load("[A]\ncsv = a,b,c\npipes = x|y\nmixed = a;b,c\n");

    int n = 0;
    char **arr = rein_get_array(c.cfg, "A", "csv", ',', &n);
    ASSERT_INT(3, n);
    ASSERT_STRINGS(arr, "a", "b", "c");
    rein_array_free(arr);

    arr = rein_get_array(c.cfg, "A", "pipes", '|', &n);
    ASSERT_INT(2, n);
    ASSERT_STRINGS(arr, "x", "y");
    rein_array_free(arr);

    arr = rein_get_array(c.cfg, "A", "mixed", ',', &n);
    ASSERT_INT(2, n);
    ASSERT_STRINGS(arr, "a;b", "c");
    rein_array_free(arr);
}

TEST(arrays__rein_get_array_drops_empty_items_and_keeps_inner_spaces)
{
    loaded_t c = load("[A]\nv = one;; two words ; ;three;\n");

    int n = 0;
    char **arr = rein_get_array(c.cfg, "A", "v", ';', &n);

    ASSERT_INT(3, n);
    ASSERT_STRINGS(arr, "one", "two words", "three");
    rein_array_free(arr);
}

TEST(arrays__a_single_value_is_a_one_element_array)
{
    loaded_t c = load("[Server]\nport = 9000\n");

    int n = 0;
    char **arr = rein_get_array(c.cfg, "Server", "port", ';', &n);

    TEST_ASSERT(arr != NULL);
    ASSERT_INT(1, n);
    ASSERT_STR("9000", arr[0]);
    TEST_ASSERT(arr[1] == NULL);
    rein_array_free(arr);
}

TEST(arrays__rein_get_array_returns_null_for_missing_empty_and_delimiter_only_values)
{
    loaded_t c = load("[A]\nempty =\nonly_delims = ; ; ;\n");

    int n = 99;
    TEST_ASSERT(rein_get_array(c.cfg, "A", "empty", ';', &n) == NULL);
    ASSERT_INT(0, n);

    n = 99;
    TEST_ASSERT(rein_get_array(c.cfg, "A", "only_delims", ';', &n) == NULL);
    ASSERT_INT(0, n);

    n = 99;
    TEST_ASSERT(rein_get_array(c.cfg, "A", "missing", ';', &n) == NULL);
    ASSERT_INT(0, n);

    n = 99;
    TEST_ASSERT(rein_get_array(c.cfg, "Missing", "x", ';', &n) == NULL);
    ASSERT_INT(0, n);
}

TEST(arrays__out_count_may_be_null_and_rein_array_free_accepts_null)
{
    loaded_t c = load("[A]\nv = 1;2\n");

    char **arr = rein_get_array(c.cfg, "A", "v", ';', NULL);
    TEST_ASSERT(arr != NULL);
    ASSERT_STRINGS(arr, "1", "2");
    rein_array_free(arr);
    rein_array_free(NULL);
}

TEST(arrays__a_quoted_value_is_split_as_a_whole)
{
    loaded_t c = load("[A]\nq = \"a; b; c\"\n");

    int n = 0;
    char **arr = rein_get_array(c.cfg, "A", "q", ';', &n);
    ASSERT_INT(3, n);
    ASSERT_STRINGS(arr, "a", "b", "c");
    rein_array_free(arr);
}

TEST(arrays__array_items_are_copies_that_outlive_nothing_but_the_array_itself)
{
    loaded_t c = load("[A]\nv = first; second\n");

    char **a1 = rein_get_array(c.cfg, "A", "v", ';', NULL);
    char **a2 = rein_get_array(c.cfg, "A", "v", ';', NULL);
    TEST_ASSERT(a1 != NULL);
    TEST_ASSERT(a2 != NULL);
    TEST_ASSERT(a1 != a2);
    TEST_ASSERT(a1[0] != a2[0]);
    a1[0][0] = 'X';
    ASSERT_STR("first", a2[0]);
    ASSERT_STR("first; second", rein_get(c.cfg, "A", "v", ""));
    rein_array_free(a1);
    rein_array_free(a2);
}

TEST(arrays__rein_get_int_array_reads_every_number)
{
    loaded_t c = load("[A]\nnums = 1; 2; 3\nneg = -5, 0, 7\n");

    int out[8] = {0};
    ASSERT_INT(3, rein_get_int_array(c.cfg, "A", "nums", ';', out, 8));
    ASSERT_INT(1, out[0]);
    ASSERT_INT(2, out[1]);
    ASSERT_INT(3, out[2]);

    ASSERT_INT(3, rein_get_int_array(c.cfg, "A", "neg", ',', out, 8));
    ASSERT_INT(-5, out[0]);
    ASSERT_INT(0, out[1]);
    ASSERT_INT(7, out[2]);
}

TEST(arrays__rein_get_int_array_never_writes_more_than_max_out_items)
{
    loaded_t c = load("[A]\nnums = 1; 2; 3; 4; 5\n");

    int out[8];
    for (int i = 0; i < 8; ++i)
        out[i] = -1;

    ASSERT_INT(2, rein_get_int_array(c.cfg, "A", "nums", ';', out, 2));
    ASSERT_INT(1, out[0]);
    ASSERT_INT(2, out[1]);
    ASSERT_INT(-1, out[2]);
    ASSERT_INT(0, rein_get_int_array(c.cfg, "A", "nums", ';', out, 0));
}

TEST(arrays__rein_get_int_array_skips_items_that_are_not_numbers_or_do_not_fit)
{
    loaded_t c = load("[A]\njunk = 1; x; 3\nbig = 1; 99999999999; 2\ntrail = 4; 5;\n");

    int out[8] = {0};
    ASSERT_INT(2, rein_get_int_array(c.cfg, "A", "junk", ';', out, 8));
    ASSERT_INT(1, out[0]);
    ASSERT_INT(3, out[1]);

    ASSERT_INT(2, rein_get_int_array(c.cfg, "A", "big", ';', out, 8));
    ASSERT_INT(1, out[0]);
    ASSERT_INT(2, out[1]);

    ASSERT_INT(2, rein_get_int_array(c.cfg, "A", "trail", ';', out, 8));
    ASSERT_INT(5, out[1]);
}

TEST(arrays__rein_get_int_array_returns_0_for_missing_keys_and_null_buffers)
{
    loaded_t c = load("[A]\nnums = 1; 2\n");

    int out[4] = {0};
    ASSERT_INT(0, rein_get_int_array(c.cfg, "A", "missing", ';', out, 4));
    ASSERT_INT(0, rein_get_int_array(c.cfg, "Missing", "nums", ';', out, 4));
    ASSERT_INT(0, rein_get_int_array(c.cfg, "A", "nums", ';', NULL, 4));
}

TEST(arrays__rein_get_float_array_reads_decimals_exponents_and_negatives)
{
    loaded_t c = load("[A]\nbackoff = 0.5; 1.5; 3\nmixed = -2.25, 1e2, .5\n");

    float out[8] = {0};
    ASSERT_INT(3, rein_get_float_array(c.cfg, "A", "backoff", ';', out, 8));
    ASSERT_INT(0.5f, out[0]);
    ASSERT_INT(1.5f, out[1]);
    ASSERT_INT(3.0f, out[2]);

    ASSERT_INT(3, rein_get_float_array(c.cfg, "A", "mixed", ',', out, 8));
    ASSERT_INT(-2.25f, out[0]);
    ASSERT_INT(100.0f, out[1]);
    ASSERT_INT(0.5f, out[2]);
}

TEST(arrays__rein_get_float_array_respects_max_out_and_skips_junk)
{
    loaded_t c = load("[A]\nv = 1; 2; 3; 4\nj = 1.5; nope; 2.5\n");

    float out[8] = {0};
    ASSERT_INT(3, rein_get_float_array(c.cfg, "A", "v", ';', out, 3));
    ASSERT_INT(3.0f, out[2]);

    ASSERT_INT(2, rein_get_float_array(c.cfg, "A", "j", ';', out, 8));
    ASSERT_INT(1.5f, out[0]);
    ASSERT_INT(2.5f, out[1]);

    ASSERT_INT(0, rein_get_float_array(c.cfg, "A", "missing", ';', out, 8));
    ASSERT_INT(0, rein_get_float_array(c.cfg, "A", "v", ';', NULL, 8));
}

TEST(arrays__a_color_stored_as_r_g_b_a_reads_as_a_float_array)
{
    loaded_t c = load("\n"
                      "[Colors]\n"
                      "red = 225; 0; 0; 1\n"
                      "\n"
                      "[Button]\n"
                      "color = ${Colors.red}\n");

    float rgba[4] = {0};
    ASSERT_INT(4, rein_get_float_array(c.cfg, "Button", "color", ';', rgba, 4));
    TEST_ASSERT(rgba[0] == 225.0f);
    TEST_ASSERT(rgba[1] == 0.0f);
    TEST_ASSERT(rgba[2] == 0.0f);
    TEST_ASSERT(rgba[3] == 1.0f);
}

TEST(arrays__arrays_can_be_built_from_several_variables)
{
    loaded_t c = load("\n"
                      "@set A = 10\n"
                      "@set B = 20\n"
                      "\n"
                      "[S]\n"
                      "list = ${A}; ${B}; 30\n");

    int out[4] = {0};
    ASSERT_INT(3, rein_get_int_array(c.cfg, "S", "list", ';', out, 4));
    ASSERT_INT(10, out[0]);
    ASSERT_INT(20, out[1]);
    ASSERT_INT(30, out[2]);
}

TEST(arrays__a_long_array_is_read_in_full)
{
    text_t text = {0};
    text_add(&text, "[A]\nv = ");
    for (int i = 0; i < 5000; ++i)
        text_add(&text, "%d%s", i, i + 1 < 5000 ? "; " : "");
    text_add(&text, "\n");
    loaded_t c = load(text.data);

    int n = 0;
    char **arr = rein_get_array(c.cfg, "A", "v", ';', &n);
    TEST_ASSERT(arr != NULL);
    ASSERT_INT(5000, n);
    ASSERT_STR("0", arr[0]);
    ASSERT_STR("4999", arr[4999]);
    TEST_ASSERT(arr[5000] == NULL);
    rein_array_free(arr);

    static int nums[5000];
    ASSERT_INT(5000, rein_get_int_array(c.cfg, "A", "v", ';', nums, 5000));
    TEST_ASSERT(nums[1234] == 1234);
}

void run_arrays(void)
{
    SUITE_START();
    RUN(arrays__rein_get_array_splits_on_the_delimiter_and_trims_every_item);
    RUN(arrays__rein_get_array_works_with_any_delimiter_character);
    RUN(arrays__rein_get_array_drops_empty_items_and_keeps_inner_spaces);
    RUN(arrays__a_single_value_is_a_one_element_array);
    RUN(arrays__rein_get_array_returns_null_for_missing_empty_and_delimiter_only_values);
    RUN(arrays__out_count_may_be_null_and_rein_array_free_accepts_null);
    RUN(arrays__a_quoted_value_is_split_as_a_whole);
    RUN(arrays__array_items_are_copies_that_outlive_nothing_but_the_array_itself);
    RUN(arrays__rein_get_int_array_reads_every_number);
    RUN(arrays__rein_get_int_array_never_writes_more_than_max_out_items);
    RUN(arrays__rein_get_int_array_skips_items_that_are_not_numbers_or_do_not_fit);
    RUN(arrays__rein_get_int_array_returns_0_for_missing_keys_and_null_buffers);
    RUN(arrays__rein_get_float_array_reads_decimals_exponents_and_negatives);
    RUN(arrays__rein_get_float_array_respects_max_out_and_skips_junk);
    RUN(arrays__a_color_stored_as_r_g_b_a_reads_as_a_float_array);
    RUN(arrays__arrays_can_be_built_from_several_variables);
    RUN(arrays__a_long_array_is_read_in_full);
    SUITE_END();
}
