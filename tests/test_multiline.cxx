#include "doctest.h"
#include "test_util.h"

TEST_SUITE("multi-line values")
{
    TEST_CASE("a trailing backslash continues the value on the next line")
    {
        loaded_config c("[A]\n"
                        "list = one; \\\n"
                        "       two; \\\n"
                        "       three\n"
                        "after = 1\n");

        CHECK(c.str("A", "list") == "one; two; three");
        CHECK(rein_get_int(c.cfg, "A", "after", 0) == 1);
    }

    TEST_CASE("continued lines are trimmed and joined with a single space")
    {
        loaded_config c("[A]\nv = a \\\n\t\t b   \\\n    c\n");

        CHECK(c.str("A", "v") == "a b c");
    }

    TEST_CASE("comments are removed from every line of a continued value")
    {
        loaded_config c("[A]\n"
                        "v = x \\   # first\n"
                        "    y \\   # second\n"
                        "    z     # last\n");

        CHECK(c.str("A", "v") == "x y z");
    }

    TEST_CASE("a quoted value can be continued across lines")
    {
        loaded_config c("[A]\nq = \"hello \\\nworld\"\n");

        CHECK(c.str("A", "q") == "hello world");
    }

    TEST_CASE("escapes in a continued quoted value are decoded")
    {
        loaded_config c("[A]\nq = \"tab\\there \\\nnew\\nline\"\n");

        CHECK(c.str("A", "q") == "tab\there new\nline");
    }

    TEST_CASE("a continued value feeds the array getters")
    {
        loaded_config c("[A]\nnums = 1; 2; \\\n        3; 4; \\\n        5\n");

        int out[8] = {};
        CHECK(rein_get_int_array(c.cfg, "A", "nums", ';', out, 8) == 5);
        CHECK(out[4] == 5);
    }

    TEST_CASE("variables are expanded inside continued values")
    {
        loaded_config c("@set X = mid\n[A]\nv = left \\\n${X} \\\nright\n");

        CHECK(c.str("A", "v") == "left mid right");
    }

    TEST_CASE("a value continued at the end of the file keeps what was collected")
    {
        loaded_config c1("[A]\nv = a \\\n  b");
        CHECK(c1.str("A", "v", "<missing>") == "a b");

        loaded_config c2("[A]\nv = 1 \\\n");
        CHECK(c2.str("A", "v", "<missing>") == "1");
    }

    TEST_CASE("a section header after a continued value is parsed normally")
    {
        loaded_config c("[A]\nv = a \\\n  b\n[B]\nw = 2\n");

        CHECK(c.str("A", "v") == "a b");
        CHECK(rein_get_int(c.cfg, "B", "w", 0) == 2);
    }

    TEST_CASE("a backslash in the middle of a value is an ordinary character")
    {
        loaded_config c("[A]\npath = C:\\temp\\new\nnext = 1\n");

        CHECK(c.str("A", "path") == "C:\\temp\\new");
        CHECK(rein_get_int(c.cfg, "A", "next", 0) == 1);
    }
}

TEST_SUITE("raw blocks")
{
    TEST_CASE("a single-line raw block keeps backslashes and '#' as they are")
    {
        loaded_config c("[A]\nr = \"R(C:\\dir\\new # not a comment)R\"\n");

        CHECK(c.str("A", "r", "<missing>") == "C:\\dir\\new # not a comment");
    }

    TEST_CASE("raw blocks do not decode escapes")
    {
        loaded_config c("[A]\nr = \"R(a\\nb\\\\c\\x41)R\"\nq = \"a\\nb\"\n");

        CHECK(c.str("A", "r", "<missing>") == "a\\nb\\\\c\\x41");
        CHECK(c.str("A", "q", "<missing>") == "a\nb");
    }

    TEST_CASE("a raw block may span many lines")
    {
        loaded_config c("[A]\n"
                        "sql = \"R(SELECT *\n"
                        "  FROM users\n"
                        "  WHERE id = 1)R\"\n"
                        "after = 1\n");

        CHECK(c.str("A", "sql", "<missing>") == "SELECT *\n  FROM users\n  WHERE id = 1");
        CHECK(rein_get_int(c.cfg, "A", "after", 0) == 1);
    }

    TEST_CASE("a multi-line raw block can start on its own line")
    {
        loaded_config c("[A]\n"
                        "text = \"R(\n"
                        "first\n"
                        "second\n"
                        ")R\"\n");

        CHECK(c.str("A", "text", "<missing>") == "\nfirst\nsecond\n");
    }

    TEST_CASE("comments, sections and assignments inside a raw block are plain text")
    {
        loaded_config c("[A]\n"
                        "doc = \"R(\n"
                        "# looks like a comment\n"
                        "[LooksLikeSection]\n"
                        "key = value\n"
                        "@set X = 1\n"
                        ")R\"\n"
                        "real = 5\n");

        CHECK(c.str("A", "doc", "<missing>") ==
              "\n# looks like a comment\n[LooksLikeSection]\nkey = value\n@set X = 1\n");
        CHECK(c.str("LooksLikeSection", "key", "<none>") == "<none>");
        CHECK(rein_get_int(c.cfg, "A", "real", 0) == 5);
    }

    TEST_CASE("a trailing backslash in a raw block does not continue the line")
    {
        loaded_config c("[A]\nr = \"R(ends with \\)R\"\nnext = 2\n");

        CHECK(c.str("A", "r", "<missing>") == "ends with \\");
        CHECK(rein_get_int(c.cfg, "A", "next", 0) == 2);
    }

    TEST_CASE("variables are expanded in raw blocks and $$ stays a literal dollar")
    {
        loaded_config c("@set X = 1\n[A]\nr = \"R(v=${X} cost=$$5 lit=$${X})R\"\n");

        CHECK(c.str("A", "r", "<missing>") == "v=1 cost=$5 lit=${X}");
    }

    TEST_CASE("raw blocks work for subkeys and in inherited sections")
    {
        loaded_config c("[Base]\n"
                        "msg[en] = \"R(Hello\\nthere)R\"\n"
                        "[Child : [Base]]\n"
                        "other = 1\n");

        CHECK(std::string(rein_get_subkey(c.cfg, "Child", "msg", "en", "")) == "Hello\\nthere");
    }

    TEST_CASE("an unterminated raw block fails the parse but keeps earlier keys")
    {
        loaded_config c("[A]\nok = 1\nbroken = \"R(never closed\nmore text\n");

        CHECK_FALSE(c.ok);
        CHECK(rein_get_int(c.cfg, "A", "ok", 0) == 1);
    }

    TEST_CASE("an unterminated raw block makes rein_wait report failure")
    {
        loaded_config c("[A]\nbroken = \"R(never closed\n");

        CHECK(rein_wait(c.cfg) == 0);
    }
}
