#include "doctest.h"
#include "test_util.h"

TEST_SUITE("sections and keys")
{
    TEST_CASE("several sections in one file")
    {
        loaded_config c(R"REIN(
            [Window]
            width = 1280
            height = 720

            [Audio]
            volume = 0.8
        )REIN");

        CHECK(rein_get_int(c.cfg, "Window", "width", 0) == 1280);
        CHECK(rein_get_int(c.cfg, "Window", "height", 0) == 720);
        CHECK(rein_get_float(c.cfg, "Audio", "volume", 0) == 0.8f);
    }

    TEST_CASE("a repeated section header adds to the same section")
    {
        loaded_config c(R"REIN(
            [A]
            x = 1

            [B]
            y = 2

            [A]
            z = 3
        )REIN");

        CHECK(rein_get_int(c.cfg, "A", "x", 0) == 1);
        CHECK(rein_get_int(c.cfg, "A", "z", 0) == 3);
        CHECK(rein_get_int(c.cfg, "B", "y", 0) == 2);
    }

    TEST_CASE("the last assignment of a key wins")
    {
        loaded_config c("[A]\nx = 1\nx = 2\nx = 3\n");

        CHECK(rein_get_int(c.cfg, "A", "x", 0) == 3);
    }

    TEST_CASE("whitespace around section names, keys and values is ignored")
    {
        loaded_config c("[   Spaced Name   ]\n\t key \t=\t value with spaces \t\n");

        CHECK(c.str("Spaced Name", "key") == "value with spaces");
    }

    TEST_CASE("only the first '=' separates key and value")
    {
        loaded_config c("[A]\nurl = http://host/path?a=b&c=d\neq = ==\n");

        CHECK(c.str("A", "url") == "http://host/path?a=b&c=d");
        CHECK(c.str("A", "eq") == "==");
    }

    TEST_CASE("lines without '=' and unknown text are ignored")
    {
        loaded_config c("[A]\njust some words\nx = 1\nanother stray line\ny = 2\n");

        CHECK(c.ok);
        CHECK(rein_get_int(c.cfg, "A", "x", 0) == 1);
        CHECK(rein_get_int(c.cfg, "A", "y", 0) == 2);
    }

    TEST_CASE("keys and section names may contain dots, digits and spaces")
    {
        loaded_config c("[Window.Main]\nsize.w = 800\nmy key = 5\n[123]\n7 = seven\n");

        CHECK(rein_get_int(c.cfg, "Window.Main", "size.w", 0) == 800);
        CHECK(rein_get_int(c.cfg, "Window.Main", "my key", 0) == 5);
        CHECK(c.str("123", "7") == "seven");
    }

    TEST_CASE("a comment after a section header is ignored")
    {
        loaded_config c("[App]   # the main section\nx = 1\n");

        CHECK(rein_get_int(c.cfg, "App", "x", 0) == 1);
    }

    TEST_CASE("keys before the first header and an explicit [Default] share one section")
    {
        loaded_config c("first = 1\n[Default]\nsecond = 2\n");

        CHECK(rein_get_int(c.cfg, "Default", "first", 0) == 1);
        CHECK(rein_get_int(c.cfg, "Default", "second", 0) == 2);
    }

    TEST_CASE("the same key name in different sections is independent")
    {
        loaded_config c("[A]\nname = a\n[B]\nname = b\n");

        CHECK(c.str("A", "name") == "a");
        CHECK(c.str("B", "name") == "b");
    }

    TEST_CASE("a file without a trailing newline is read completely")
    {
        loaded_config c("[A]\nx = 5");

        CHECK(rein_get_int(c.cfg, "A", "x", 0) == 5);
    }

    TEST_CASE("an empty file and a comments-only file parse successfully")
    {
        loaded_config empty("");
        CHECK(empty.ok);
        CHECK(empty.str("A", "x", "<none>") == "<none>");

        loaded_config comments("# nothing here\n   # still nothing\n\n\n");
        CHECK(comments.ok);
        CHECK(comments.str("A", "x", "<none>") == "<none>");
    }

    TEST_CASE("null section or key arguments return the fallback")
    {
        loaded_config c("[A]\nx = 1\n");

        CHECK(std::string(rein_get(c.cfg, nullptr, "x", "fb")) == "fb");
        CHECK(std::string(rein_get(c.cfg, "A", nullptr, "fb")) == "fb");
        CHECK(std::string(rein_get(nullptr, "A", "x", "fb")) == "fb");
    }
}

TEST_SUITE("comments and quoting")
{
    TEST_CASE("full-line and trailing comments")
    {
        loaded_config c(R"REIN(
            # heading
               # indented comment
            [A]
            x = 1  # trailing
            y = 2#glued
        )REIN");

        CHECK(rein_get_int(c.cfg, "A", "x", 0) == 1);
        CHECK(rein_get_int(c.cfg, "A", "y", 0) == 2);
    }

    TEST_CASE("an unquoted '#' ends the value")
    {
        loaded_config c("[A]\ncolor = #ffaa00\nname = pre#post\n");

        CHECK(c.str("A", "color", "<missing>") == "");
        CHECK(c.str("A", "name") == "pre");
    }

    TEST_CASE("a quoted '#' belongs to the value")
    {
        loaded_config c("[A]\ncolor = \"#ffaa00\"   # accent\n");

        CHECK(c.str("A", "color") == "#ffaa00");
    }

    TEST_CASE("quotes keep leading and trailing spaces")
    {
        loaded_config c("[A]\npadded = \"  keep me  \"\nplain =   trimmed   \n");

        CHECK(c.str("A", "padded") == "  keep me  ");
        CHECK(c.str("A", "plain") == "trimmed");
    }

    TEST_CASE("quotes only count at both ends of the value")
    {
        loaded_config c("[A]\nmid = say \"hi\" now\nlone = \"abc\nsingle = 'x'\n");

        CHECK(c.str("A", "mid") == "say \"hi\" now");
        CHECK(c.str("A", "lone") == "\"abc");
        CHECK(c.str("A", "single") == "'x'");
    }

    TEST_CASE("an empty quoted value is an empty string")
    {
        loaded_config c("[A]\nk = \"\"\n");

        CHECK(c.str("A", "k", "<missing>") == "");
    }
}

TEST_SUITE("file formats")
{
    TEST_CASE("Windows line endings")
    {
        loaded_config c("[A]\r\nx = 1\r\nname = \"quoted\"\r\nlist = a; \\\r\n  b\r\n");

        CHECK(rein_get_int(c.cfg, "A", "x", 0) == 1);
        CHECK(c.str("A", "name") == "quoted");
        CHECK(c.str("A", "list") == "a; b");
    }

    TEST_CASE("a UTF-8 byte order mark is ignored")
    {
        loaded_config c("\xEF\xBB\xBF[A]\nx = 1\n");

        CHECK(rein_get_int(c.cfg, "A", "x", 0) == 1);
    }

    TEST_CASE("UTF-8 text in keys, sections and values")
    {
        loaded_config c("[Гра]\nназва = \"Привіт, світе! 你好 🎮\"\n");

        CHECK(c.str("Гра", "назва") == "Привіт, світе! 你好 🎮");
    }

    TEST_CASE("very long lines are read in full")
    {
        std::string big(300000, 'x');
        loaded_config c("[A]\nbig = " + big + "\nafter = 1\n");

        CHECK(c.str("A", "big").size() == big.size());
        CHECK(rein_get_int(c.cfg, "A", "after", 0) == 1);
    }

    TEST_CASE("thousands of sections")
    {
        std::string text;
        for (int i = 0; i < 4000; ++i)
            text += "[S" + std::to_string(i) + "]\nid = " + std::to_string(i) + "\n";
        loaded_config c(text);

        CHECK(c.ok);
        CHECK(rein_get_int(c.cfg, "S0", "id", -1) == 0);
        CHECK(rein_get_int(c.cfg, "S1999", "id", -1) == 1999);
        CHECK(rein_get_int(c.cfg, "S3999", "id", -1) == 3999);
        CHECK(rein_get_int(c.cfg, "S4000", "id", -1) == -1);
    }

    TEST_CASE("tens of thousands of keys in one section")
    {
        std::string text = "[Big]\n";
        for (int i = 0; i < 30000; ++i)
            text += "key" + std::to_string(i) + " = " + std::to_string(i * 2) + "\n";
        loaded_config c(text);

        CHECK(c.ok);
        CHECK(rein_get_int(c.cfg, "Big", "key0", -1) == 0);
        CHECK(rein_get_int(c.cfg, "Big", "key12345", -1) == 24690);
        CHECK(rein_get_int(c.cfg, "Big", "key29999", -1) == 59998);
    }
}
