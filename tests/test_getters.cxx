#include "doctest.h"
#include "test_util.h"

TEST_SUITE("typed getters")
{
    TEST_CASE("rein_get returns the raw string")
    {
        loaded_config c(R"REIN(
            [App]
            plain = hello
            quoted = "hello world"
            number = 42
        )REIN");

        CHECK(c.str("App", "plain") == "hello");
        CHECK(c.str("App", "quoted") == "hello world");
        CHECK(c.str("App", "number") == "42");
    }

    TEST_CASE("rein_get distinguishes an empty value from a missing key")
    {
        loaded_config c("[A]\nempty =\nquoted_empty = \"\"\n");

        CHECK(c.str("A", "empty", "<missing>") == "");
        CHECK(c.str("A", "quoted_empty", "<missing>") == "");
        CHECK(c.str("A", "absent", "<missing>") == "<missing>");
    }

    TEST_CASE("rein_get_int parses signed decimal numbers")
    {
        loaded_config c(R"REIN(
            [N]
            pos = 42
            neg = -17
            plus = +5
            zero = 0
            quoted = "99"
            max = 2147483647
            min = -2147483648
        )REIN");

        CHECK(rein_get_int(c.cfg, "N", "pos", -1) == 42);
        CHECK(rein_get_int(c.cfg, "N", "neg", -1) == -17);
        CHECK(rein_get_int(c.cfg, "N", "plus", -1) == 5);
        CHECK(rein_get_int(c.cfg, "N", "zero", -1) == 0);
        CHECK(rein_get_int(c.cfg, "N", "quoted", -1) == 99);
        CHECK(rein_get_int(c.cfg, "N", "max", -1) == 2147483647);
        CHECK(rein_get_int(c.cfg, "N", "min", 0) == -2147483647 - 1);
    }

    TEST_CASE("rein_get_int accepts a numeric prefix and truncates fractions")
    {
        loaded_config c(R"REIN(
            [N]
            version = 1.2.3
            suffix = 12abc
            fraction = 3.9
            hex = 0x10
        )REIN");

        CHECK(rein_get_int(c.cfg, "N", "version", -1) == 1);
        CHECK(rein_get_int(c.cfg, "N", "suffix", -1) == 12);
        CHECK(rein_get_int(c.cfg, "N", "fraction", -1) == 3);
        CHECK(rein_get_int(c.cfg, "N", "hex", -1) == 0);
    }

    TEST_CASE("rein_get_int falls back for text, empty and out-of-range values")
    {
        loaded_config c(R"REIN(
            [N]
            text = abc
            empty =
            too_big = 2147483648
            too_small = -2147483649
            huge = 99999999999999999999
        )REIN");

        CHECK(rein_get_int(c.cfg, "N", "text", 77) == 77);
        CHECK(rein_get_int(c.cfg, "N", "empty", 77) == 77);
        CHECK(rein_get_int(c.cfg, "N", "too_big", 77) == 77);
        CHECK(rein_get_int(c.cfg, "N", "too_small", 77) == 77);
        CHECK(rein_get_int(c.cfg, "N", "huge", 77) == 77);
        CHECK(rein_get_int(c.cfg, "N", "missing", 77) == 77);
        CHECK(rein_get_int(c.cfg, "Missing", "text", 77) == 77);
    }

    TEST_CASE("rein_get_float parses decimals, exponents and signs")
    {
        loaded_config c(R"REIN(
            [F]
            pi = 3.14159
            neg = -0.5
            exp = 1e3
            lead_dot = .25
            integer = 7
            suffix = 2.5f
            comma = 1,5
        )REIN");

        CHECK(rein_get_float(c.cfg, "F", "pi", 0) == doctest::Approx(3.14159f));
        CHECK(rein_get_float(c.cfg, "F", "neg", 0) == -0.5f);
        CHECK(rein_get_float(c.cfg, "F", "exp", 0) == 1000.0f);
        CHECK(rein_get_float(c.cfg, "F", "lead_dot", 0) == 0.25f);
        CHECK(rein_get_float(c.cfg, "F", "integer", 0) == 7.0f);
        CHECK(rein_get_float(c.cfg, "F", "suffix", 0) == 2.5f);
        CHECK(rein_get_float(c.cfg, "F", "comma", 0) == 1.0f);
    }

    TEST_CASE("rein_get_float falls back for text, empty and missing values")
    {
        loaded_config c("[F]\ntext = abc\nempty =\n");

        CHECK(rein_get_float(c.cfg, "F", "text", 9.5f) == 9.5f);
        CHECK(rein_get_float(c.cfg, "F", "empty", 9.5f) == 9.5f);
        CHECK(rein_get_float(c.cfg, "F", "missing", 9.5f) == 9.5f);
        CHECK(rein_get_float(c.cfg, "Missing", "text", 9.5f) == 9.5f);
    }

    TEST_CASE("rein_get_bool understands true / yes / 1 and false / no / 0")
    {
        loaded_config c(R"REIN(
            [B]
            t1 = true
            t2 = yes
            t3 = 1
            f1 = false
            f2 = no
            f3 = 0
        )REIN");

        CHECK(rein_get_bool(c.cfg, "B", "t1", 0) == 1);
        CHECK(rein_get_bool(c.cfg, "B", "t2", 0) == 1);
        CHECK(rein_get_bool(c.cfg, "B", "t3", 0) == 1);
        CHECK(rein_get_bool(c.cfg, "B", "f1", 1) == 0);
        CHECK(rein_get_bool(c.cfg, "B", "f2", 1) == 0);
        CHECK(rein_get_bool(c.cfg, "B", "f3", 1) == 0);
    }

    TEST_CASE("rein_get_bool is case-insensitive")
    {
        loaded_config c(R"REIN(
            [B]
            a = TRUE
            b = Yes
            c = yEs
            d = FALSE
            e = No
        )REIN");

        CHECK(rein_get_bool(c.cfg, "B", "a", 0) == 1);
        CHECK(rein_get_bool(c.cfg, "B", "b", 0) == 1);
        CHECK(rein_get_bool(c.cfg, "B", "c", 0) == 1);
        CHECK(rein_get_bool(c.cfg, "B", "d", 1) == 0);
        CHECK(rein_get_bool(c.cfg, "B", "e", 1) == 0);
    }

    TEST_CASE("rein_get_bool falls back for unknown words and missing keys")
    {
        loaded_config c(R"REIN(
            [B]
            maybe = maybe
            on = on
            two = 2
            empty =
        )REIN");

        CHECK(rein_get_bool(c.cfg, "B", "maybe", 1) == 1);
        CHECK(rein_get_bool(c.cfg, "B", "maybe", 0) == 0);
        CHECK(rein_get_bool(c.cfg, "B", "on", 0) == 0);
        CHECK(rein_get_bool(c.cfg, "B", "two", 0) == 0);
        CHECK(rein_get_bool(c.cfg, "B", "empty", 1) == 1);
        CHECK(rein_get_bool(c.cfg, "B", "missing", 1) == 1);
        CHECK(rein_get_bool(c.cfg, "B", "maybe", 7) == 7);
    }

    TEST_CASE("typed getters work on values built from variables")
    {
        loaded_config c(R"REIN(
            @set PORT = 8080
            @set RATIO = 0.75
            @set FLAG = yes

            [Server]
            port = ${PORT}
            ratio = ${RATIO}
            enabled = ${FLAG}
        )REIN");

        CHECK(rein_get_int(c.cfg, "Server", "port", 0) == 8080);
        CHECK(rein_get_float(c.cfg, "Server", "ratio", 0) == 0.75f);
        CHECK(rein_get_bool(c.cfg, "Server", "enabled", 0) == 1);
    }

    TEST_CASE("lookups are case-sensitive for sections and keys")
    {
        loaded_config c("[Section]\nKey = 1\nkey = 2\n");

        CHECK(rein_get_int(c.cfg, "Section", "Key", 0) == 1);
        CHECK(rein_get_int(c.cfg, "Section", "key", 0) == 2);
        CHECK(rein_get_int(c.cfg, "section", "Key", 0) == 0);
        CHECK(rein_get_int(c.cfg, "SECTION", "Key", 0) == 0);
    }
}
