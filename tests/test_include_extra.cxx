#include "doctest.h"
#include "test_util.h"

TEST_SUITE("include: paths")
{
    TEST_CASE("an include path is relative to the including file, not to the working directory")
    {
        rein_fixture fx;
        fx.subdir("sub");
        fx.write("sub/inner.rein", "[Inner]\nx = 1\n");
        std::string main = fx.write("main.rein", "@include \"sub/inner.rein\"\n");

        rein_config_t *cfg = rein_alloc();
        CHECK(rein_parse(cfg, main.c_str(), false));
        CHECK(rein_get_int(cfg, "Inner", "x", 0) == 1);
        rein_destroy(cfg);
    }

    TEST_CASE("nested includes resolve each path against their own directory")
    {
        rein_fixture fx;
        fx.subdir("a");
        fx.subdir("a/b");
        fx.write("a/b/leaf.rein", "[Leaf]\nvalue = leaf\n");
        fx.write("a/middle.rein", "[Middle]\nvalue = middle\n@include \"b/leaf.rein\"\n");
        std::string main = fx.write("top.rein", "[Top]\nvalue = top\n@include \"a/middle.rein\"\n");

        rein_config_t *cfg = rein_alloc();
        CHECK(rein_parse(cfg, main.c_str(), false));
        CHECK(std::string(rein_get(cfg, "Top", "value", "")) == "top");
        CHECK(std::string(rein_get(cfg, "Middle", "value", "")) == "middle");
        CHECK(std::string(rein_get(cfg, "Leaf", "value", "")) == "leaf");
        rein_destroy(cfg);
    }

    TEST_CASE("an absolute include path is used as it is")
    {
        rein_fixture fx;
        fx.subdir("elsewhere");
        std::string abs = fx.write("elsewhere/abs.rein", "[Abs]\nx = 5\n");
        fx.subdir("proj");
        std::string main = fx.write("proj/main.rein", "@include \"" + abs + "\"\n");

        rein_config_t *cfg = rein_alloc();
        CHECK(rein_parse(cfg, main.c_str(), false));
        CHECK(rein_get_int(cfg, "Abs", "x", 0) == 5);
        rein_destroy(cfg);
    }

    TEST_CASE("quotes around the include path are optional and a comment may follow")
    {
        rein_fixture fx;
        fx.write("a.rein", "[A]\nx = 1\n");
        fx.write("b.rein", "[B]\ny = 2\n");
        std::string main =
            fx.write("main.rein", "@include a.rein\n@include \"b.rein\"   # second\n");

        rein_config_t *cfg = rein_alloc();
        CHECK(rein_parse(cfg, main.c_str(), false));
        CHECK(rein_get_int(cfg, "A", "x", 0) == 1);
        CHECK(rein_get_int(cfg, "B", "y", 0) == 2);
        rein_destroy(cfg);
    }

    TEST_CASE("the project's colors.rein can be included from a test file")
    {
        rein_fixture fx;
        fx.copy_in("colors.rein", REIN_TEST_DIR "/colors.rein");
        std::string main = fx.write("main.rein", "@include \"colors.rein\"\n[UI]\nbg = ${BG}\n");

        rein_config_t *cfg = rein_alloc();
        CHECK(rein_parse(cfg, main.c_str(), false));
        CHECK(std::string(rein_get(cfg, "UI", "bg", "")) == "#1e1e2e");
        rein_destroy(cfg);
    }
}

TEST_SUITE("include: behavior")
{
    TEST_CASE("a missing include fails the parse but everything else is still loaded")
    {
        rein_fixture fx;
        std::string main = fx.write(
            "main.rein", "[Before]\nx = 1\n@include \"does_not_exist.rein\"\n[After]\ny = 2\n");

        rein_config_t *cfg = rein_alloc();
        CHECK_FALSE(rein_parse(cfg, main.c_str(), false));
        CHECK(rein_get_int(cfg, "Before", "x", 0) == 1);
        CHECK(rein_get_int(cfg, "After", "y", 0) == 2);
        rein_destroy(cfg);
    }

    TEST_CASE("including a directory fails the parse")
    {
        rein_fixture fx;
        fx.subdir("folder");
        std::string main = fx.write("main.rein", "@include \"folder\"\n[A]\nx = 1\n");

        rein_config_t *cfg = rein_alloc();
        CHECK_FALSE(rein_parse(cfg, main.c_str(), false));
        CHECK(rein_get_int(cfg, "A", "x", 0) == 1);
        rein_destroy(cfg);
    }

    TEST_CASE("variables flow from the includer into the included file and back")
    {
        rein_fixture fx;
        fx.write("inc.rein", "@set FROM_INC = inc_value\n[Inc]\nsaw = ${FROM_MAIN}\n");
        std::string main = fx.write("main.rein",
                                    "@set FROM_MAIN = main_value\n"
                                    "@include \"inc.rein\"\n"
                                    "[Main]\nsaw = ${FROM_INC}\n");

        rein_config_t *cfg = rein_alloc();
        CHECK(rein_parse(cfg, main.c_str(), false));
        CHECK(std::string(rein_get(cfg, "Inc", "saw", "")) == "main_value");
        CHECK(std::string(rein_get(cfg, "Main", "saw", "")) == "inc_value");
        rein_destroy(cfg);
    }

    TEST_CASE("an included file does not change the section of the includer")
    {
        rein_fixture fx;
        fx.write("inc.rein", "[Inc]\nx = 1\n");
        std::string main = fx.write("main.rein", "[Main]\na = 1\n@include \"inc.rein\"\nb = 2\n");

        rein_config_t *cfg = rein_alloc();
        CHECK(rein_parse(cfg, main.c_str(), false));
        CHECK(rein_get_int(cfg, "Main", "a", 0) == 1);
        CHECK(rein_get_int(cfg, "Main", "b", 0) == 2);
        CHECK(rein_get_int(cfg, "Inc", "x", 0) == 1);
        CHECK(rein_get_int(cfg, "Inc", "b", -1) == -1);
        CHECK(rein_get_int(cfg, "Main", "x", -1) == -1);
        rein_destroy(cfg);
    }

    TEST_CASE("the file parsed last wins when a key is defined in both")
    {
        rein_fixture fx;
        fx.write("base.rein", "[S]\nx = from_base\n");

        std::string override_after =
            fx.write("a.rein", "@include \"base.rein\"\n[S]\nx = from_main\n");
        std::string override_before =
            fx.write("b.rein", "[S]\nx = from_main\n@include \"base.rein\"\n");

        rein_config_t *cfg = rein_alloc();
        CHECK(rein_parse(cfg, override_after.c_str(), false));
        CHECK(std::string(rein_get(cfg, "S", "x", "")) == "from_main");

        CHECK(rein_parse(cfg, override_before.c_str(), false));
        CHECK(std::string(rein_get(cfg, "S", "x", "")) == "from_base");
        rein_destroy(cfg);
    }

    TEST_CASE("the same file may be included twice")
    {
        rein_fixture fx;
        fx.write("shared.rein", "[Shared]\nx = 1\n");
        std::string main =
            fx.write("main.rein", "@include \"shared.rein\"\n@include \"shared.rein\"\n");

        rein_config_t *cfg = rein_alloc();
        CHECK(rein_parse(cfg, main.c_str(), false));
        CHECK(rein_get_int(cfg, "Shared", "x", 0) == 1);
        rein_destroy(cfg);
    }

    TEST_CASE("inheritance works across files")
    {
        rein_fixture fx;
        fx.write("base.rein", "[Base]\nhealth = 100\nspeed = 5\n");
        std::string main =
            fx.write("main.rein", "@include \"base.rein\"\n[Player : [Base]]\nspeed = 9\n");

        rein_config_t *cfg = rein_alloc();
        CHECK(rein_parse(cfg, main.c_str(), false));
        CHECK(rein_get_int(cfg, "Player", "health", 0) == 100);
        CHECK(rein_get_int(cfg, "Player", "speed", 0) == 9);
        rein_destroy(cfg);
    }

    TEST_CASE("a child declared in an included file can inherit from the includer")
    {
        rein_fixture fx;
        fx.write("child.rein", "[Child : [Parent]]\nown = 2\n");
        std::string main = fx.write("main.rein", "[Parent]\nshared = 1\n@include \"child.rein\"\n");

        rein_config_t *cfg = rein_alloc();
        CHECK(rein_parse(cfg, main.c_str(), false));
        CHECK(rein_get_int(cfg, "Child", "shared", 0) == 1);
        CHECK(rein_get_int(cfg, "Child", "own", 0) == 2);
        rein_destroy(cfg);
    }

    TEST_CASE("an included file may start with a byte order mark and use Windows line endings")
    {
        rein_fixture fx;
        fx.write("inc.rein", "\xEF\xBB\xBF[Inc]\r\nx = 1\r\n");
        std::string main = fx.write("main.rein", "@include \"inc.rein\"\n");

        rein_config_t *cfg = rein_alloc();
        CHECK(rein_parse(cfg, main.c_str(), false));
        CHECK(rein_get_int(cfg, "Inc", "x", 0) == 1);
        rein_destroy(cfg);
    }

    TEST_CASE("a chain deeper than REIN_MAX_INCLUDE_DEPTH stops quietly at the limit")
    {
        const int total = REIN_MAX_INCLUDE_DEPTH + 5;
        rein_fixture fx;

        for (int i = 0; i < total; ++i)
        {
            std::string text = "[F" + std::to_string(i) + "]\nk = " + std::to_string(i) + "\n";
            if (i + 1 < total)
                text += "@include \"f" + std::to_string(i + 1) + ".rein\"\n";
            fx.write("f" + std::to_string(i) + ".rein", text);
        }

        rein_config_t *cfg = rein_alloc();
        CHECK(rein_parse(cfg, (fx.dir + "/f0.rein").c_str(), false));

        std::string last_loaded = "F" + std::to_string(REIN_MAX_INCLUDE_DEPTH);
        std::string first_skipped = "F" + std::to_string(REIN_MAX_INCLUDE_DEPTH + 1);
        CHECK(rein_get_int(cfg, "F0", "k", -1) == 0);
        CHECK(rein_get_int(cfg, last_loaded.c_str(), "k", -1) == REIN_MAX_INCLUDE_DEPTH);
        CHECK(rein_get_int(cfg, first_skipped.c_str(), "k", -1) == -1);
        rein_destroy(cfg);
    }

    TEST_CASE("two files that include each other terminate")
    {
        rein_fixture fx;
        fx.write("ping.rein", "[Ping]\nx = 1\n@include \"pong.rein\"\n");
        fx.write("pong.rein", "[Pong]\ny = 2\n@include \"ping.rein\"\n");

        rein_config_t *cfg = rein_alloc();
        CHECK(rein_parse(cfg, (fx.dir + "/ping.rein").c_str(), false));
        CHECK(rein_get_int(cfg, "Ping", "x", 0) == 1);
        CHECK(rein_get_int(cfg, "Pong", "y", 0) == 2);
        rein_destroy(cfg);
    }
}
