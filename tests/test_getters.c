#include "test_util.h"

TEST(typed_getters__rein_get_returns_the_raw_string)
{
    loaded_t c = load("\n"
                      "[App]\n"
                      "plain = hello\n"
                      "quoted = \"hello world\"\n"
                      "number = 42\n");

    ASSERT_STR("hello", rein_get(c.cfg, "App", "plain", ""));
    ASSERT_STR("hello world", rein_get(c.cfg, "App", "quoted", ""));
    ASSERT_STR("42", rein_get(c.cfg, "App", "number", ""));
}

TEST(typed_getters__rein_get_distinguishes_an_empty_value_from_a_missing_key)
{
    loaded_t c = load("[A]\nempty =\nquoted_empty = \"\"\n");

    ASSERT_STR("", rein_get(c.cfg, "A", "empty", "<missing>"));
    ASSERT_STR("", rein_get(c.cfg, "A", "quoted_empty", "<missing>"));
    ASSERT_STR("<missing>", rein_get(c.cfg, "A", "absent", "<missing>"));
}

TEST(typed_getters__rein_get_int_parses_signed_decimal_numbers)
{
    loaded_t c = load("\n"
                      "[N]\n"
                      "pos = 42\n"
                      "neg = -17\n"
                      "plus = +5\n"
                      "zero = 0\n"
                      "quoted = \"99\"\n"
                      "max = 2147483647\n"
                      "min = -2147483648\n");

    ASSERT_INT(42, rein_get_int(c.cfg, "N", "pos", -1));
    ASSERT_INT(-17, rein_get_int(c.cfg, "N", "neg", -1));
    ASSERT_INT(5, rein_get_int(c.cfg, "N", "plus", -1));
    ASSERT_INT(0, rein_get_int(c.cfg, "N", "zero", -1));
    ASSERT_INT(99, rein_get_int(c.cfg, "N", "quoted", -1));
    ASSERT_INT(2147483647, rein_get_int(c.cfg, "N", "max", -1));
    ASSERT_INT(-2147483647 - 1, rein_get_int(c.cfg, "N", "min", 0));
}

TEST(typed_getters__rein_get_int_accepts_a_numeric_prefix_and_truncates_fractions)
{
    loaded_t c = load("\n"
                      "[N]\n"
                      "version = 1.2.3\n"
                      "suffix = 12abc\n"
                      "fraction = 3.9\n"
                      "hex = 0x10\n");

    ASSERT_INT(1, rein_get_int(c.cfg, "N", "version", -1));
    ASSERT_INT(12, rein_get_int(c.cfg, "N", "suffix", -1));
    ASSERT_INT(3, rein_get_int(c.cfg, "N", "fraction", -1));
    ASSERT_INT(0, rein_get_int(c.cfg, "N", "hex", -1));
}

TEST(typed_getters__rein_get_int_falls_back_for_text_empty_and_out_of_range_values)
{
    loaded_t c = load("\n"
                      "[N]\n"
                      "text = abc\n"
                      "empty =\n"
                      "too_big = 2147483648\n"
                      "too_small = -2147483649\n"
                      "huge = 99999999999999999999\n");

    ASSERT_INT(77, rein_get_int(c.cfg, "N", "text", 77));
    ASSERT_INT(77, rein_get_int(c.cfg, "N", "empty", 77));
    ASSERT_INT(77, rein_get_int(c.cfg, "N", "too_big", 77));
    ASSERT_INT(77, rein_get_int(c.cfg, "N", "too_small", 77));
    ASSERT_INT(77, rein_get_int(c.cfg, "N", "huge", 77));
    ASSERT_INT(77, rein_get_int(c.cfg, "N", "missing", 77));
    ASSERT_INT(77, rein_get_int(c.cfg, "Missing", "text", 77));
}

TEST(typed_getters__rein_get_float_parses_decimals_exponents_and_signs)
{
    loaded_t c = load("\n"
                      "[F]\n"
                      "pi = 3.14159\n"
                      "neg = -0.5\n"
                      "exp = 1e3\n"
                      "lead_dot = .25\n"
                      "integer = 7\n"
                      "suffix = 2.5f\n"
                      "comma = 1,5\n");

    TEST_ASSERT_WITHIN_FLOAT(3.14159f, 1e-5f, rein_get_float(c.cfg, "F", "pi", 0));
    TEST_ASSERT(rein_get_float(c.cfg, "F", "neg", 0) == -0.5f);
    TEST_ASSERT(rein_get_float(c.cfg, "F", "exp", 0) == 1000.0f);
    TEST_ASSERT(rein_get_float(c.cfg, "F", "lead_dot", 0) == 0.25f);
    TEST_ASSERT(rein_get_float(c.cfg, "F", "integer", 0) == 7.0f);
    TEST_ASSERT(rein_get_float(c.cfg, "F", "suffix", 0) == 2.5f);
    TEST_ASSERT(rein_get_float(c.cfg, "F", "comma", 0) == 1.0f);
}

TEST(typed_getters__rein_get_float_falls_back_for_text_empty_and_missing_values)
{
    loaded_t c = load("[F]\ntext = abc\nempty =\n");

    TEST_ASSERT(rein_get_float(c.cfg, "F", "text", 9.5f) == 9.5f);
    TEST_ASSERT(rein_get_float(c.cfg, "F", "empty", 9.5f) == 9.5f);
    TEST_ASSERT(rein_get_float(c.cfg, "F", "missing", 9.5f) == 9.5f);
    TEST_ASSERT(rein_get_float(c.cfg, "Missing", "text", 9.5f) == 9.5f);
}

TEST(typed_getters__rein_get_bool_understands_true_yes_1_and_false_no_0)
{
    loaded_t c = load("\n"
                      "[B]\n"
                      "t1 = true\n"
                      "t2 = yes\n"
                      "t3 = 1\n"
                      "f1 = false\n"
                      "f2 = no\n"
                      "f3 = 0\n");

    ASSERT_INT(1, rein_get_bool(c.cfg, "B", "t1", 0));
    ASSERT_INT(1, rein_get_bool(c.cfg, "B", "t2", 0));
    ASSERT_INT(1, rein_get_bool(c.cfg, "B", "t3", 0));
    ASSERT_INT(0, rein_get_bool(c.cfg, "B", "f1", 1));
    ASSERT_INT(0, rein_get_bool(c.cfg, "B", "f2", 1));
    ASSERT_INT(0, rein_get_bool(c.cfg, "B", "f3", 1));
}

TEST(typed_getters__rein_get_bool_is_case_insensitive)
{
    loaded_t c = load("\n"
                      "[B]\n"
                      "a = TRUE\n"
                      "b = Yes\n"
                      "c = yEs\n"
                      "d = FALSE\n"
                      "e = No\n");

    ASSERT_INT(1, rein_get_bool(c.cfg, "B", "a", 0));
    ASSERT_INT(1, rein_get_bool(c.cfg, "B", "b", 0));
    ASSERT_INT(1, rein_get_bool(c.cfg, "B", "c", 0));
    ASSERT_INT(0, rein_get_bool(c.cfg, "B", "d", 1));
    ASSERT_INT(0, rein_get_bool(c.cfg, "B", "e", 1));
}

TEST(typed_getters__rein_get_bool_falls_back_for_unknown_words_and_missing_keys)
{
    loaded_t c = load("\n"
                      "[B]\n"
                      "maybe = maybe\n"
                      "on = on\n"
                      "two = 2\n"
                      "empty =\n");

    ASSERT_INT(1, rein_get_bool(c.cfg, "B", "maybe", 1));
    ASSERT_INT(0, rein_get_bool(c.cfg, "B", "maybe", 0));
    ASSERT_INT(0, rein_get_bool(c.cfg, "B", "on", 0));
    ASSERT_INT(0, rein_get_bool(c.cfg, "B", "two", 0));
    ASSERT_INT(1, rein_get_bool(c.cfg, "B", "empty", 1));
    ASSERT_INT(1, rein_get_bool(c.cfg, "B", "missing", 1));
    ASSERT_INT(7, rein_get_bool(c.cfg, "B", "maybe", 7));
}

TEST(typed_getters__typed_getters_work_on_values_built_from_variables)
{
    loaded_t c = load("\n"
                      "@set PORT = 8080\n"
                      "@set RATIO = 0.75\n"
                      "@set FLAG = yes\n"
                      "\n"
                      "[Server]\n"
                      "port = ${PORT}\n"
                      "ratio = ${RATIO}\n"
                      "enabled = ${FLAG}\n");

    ASSERT_INT(8080, rein_get_int(c.cfg, "Server", "port", 0));
    TEST_ASSERT(rein_get_float(c.cfg, "Server", "ratio", 0) == 0.75f);
    ASSERT_INT(1, rein_get_bool(c.cfg, "Server", "enabled", 0));
}

TEST(typed_getters__lookups_are_case_sensitive_for_sections_and_keys)
{
    loaded_t c = load("[Section]\nKey = 1\nkey = 2\n");

    ASSERT_INT(1, rein_get_int(c.cfg, "Section", "Key", 0));
    ASSERT_INT(2, rein_get_int(c.cfg, "Section", "key", 0));
    ASSERT_INT(0, rein_get_int(c.cfg, "section", "Key", 0));
    ASSERT_INT(0, rein_get_int(c.cfg, "SECTION", "Key", 0));
}

void run_getters(void)
{
    SUITE_START();
    RUN(typed_getters__rein_get_returns_the_raw_string);
    RUN(typed_getters__rein_get_distinguishes_an_empty_value_from_a_missing_key);
    RUN(typed_getters__rein_get_int_parses_signed_decimal_numbers);
    RUN(typed_getters__rein_get_int_accepts_a_numeric_prefix_and_truncates_fractions);
    RUN(typed_getters__rein_get_int_falls_back_for_text_empty_and_out_of_range_values);
    RUN(typed_getters__rein_get_float_parses_decimals_exponents_and_signs);
    RUN(typed_getters__rein_get_float_falls_back_for_text_empty_and_missing_values);
    RUN(typed_getters__rein_get_bool_understands_true_yes_1_and_false_no_0);
    RUN(typed_getters__rein_get_bool_is_case_insensitive);
    RUN(typed_getters__rein_get_bool_falls_back_for_unknown_words_and_missing_keys);
    RUN(typed_getters__typed_getters_work_on_values_built_from_variables);
    RUN(typed_getters__lookups_are_case_sensitive_for_sections_and_keys);
    SUITE_END();
}
