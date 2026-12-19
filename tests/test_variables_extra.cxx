#include "doctest.h"
#include "test_util.h"

TEST_SUITE("variables: @set")
{
    TEST_CASE("an @set variable can use an earlier variable")
    {
        loaded_config c(R"REIN(
            @set DIR = "assets"
            @set TEXTURES = ${DIR}/textures
            @set PLAYER = ${TEXTURES}/player.png

            [Paths]
            player = ${PLAYER}
        )REIN");

        CHECK(c.str("Paths", "player") == "assets/textures/player.png");
    }

    TEST_CASE("redefining a variable affects only the lines below it")
    {
        loaded_config c(R"REIN(
            @set X = first

            [A]
            a = ${X}

            @set X = second

            [B]
            b = ${X}
        )REIN");

        CHECK(c.str("A", "a") == "first");
        CHECK(c.str("B", "b") == "second");
    }

    TEST_CASE("a variable used before its definition is empty")
    {
        loaded_config c(R"REIN(
            [A]
            early = <${LATER_DEFINED_VAR}>

            @set LATER_DEFINED_VAR = x

            [B]
            late = <${LATER_DEFINED_VAR}>
        )REIN");

        CHECK(c.str("A", "early") == "<>");
        CHECK(c.str("B", "late") == "<x>");
    }

    TEST_CASE("variables are global even when @set appears inside a section")
    {
        loaded_config c(R"REIN(
            [A]
            @set INNER = 9
            a = ${INNER}

            [B]
            b = ${INNER}
        )REIN");

        CHECK(rein_get_int(c.cfg, "A", "a", 0) == 9);
        CHECK(rein_get_int(c.cfg, "B", "b", 0) == 9);
        CHECK(c.str("A", "INNER", "<none>") == "<none>");
    }

    TEST_CASE("@set accepts tabs, comments and quoted values")
    {
        loaded_config c("@set\tTABBED = 1\n"
                        "@set COMMENTED = 5   # note\n"
                        "@set QUOTED = \"  spaced  \"\n"
                        "@set HASH = \"#abcdef\"\n"
                        "[A]\n"
                        "t = ${TABBED}\nc = ${COMMENTED}\nq = [${QUOTED}]\nh = ${HASH}\n");

        CHECK(c.str("A", "t") == "1");
        CHECK(c.str("A", "c") == "5");
        CHECK(c.str("A", "q") == "[  spaced  ]");
        CHECK(c.str("A", "h") == "#abcdef");
    }

    TEST_CASE("escapes in a quoted @set value are decoded once")
    {
        loaded_config c("@set TABBED = \"a\\tb\"\n@set MONEY = \"cost: $$5\"\n"
                        "[A]\nt = ${TABBED}\nm = ${MONEY}\n");

        CHECK(c.str("A", "t") == "a\tb");
        CHECK(c.str("A", "m") == "cost: $5");
    }

    TEST_CASE("an @set line without '=' is ignored")
    {
        loaded_config c("@set BROKEN\n[A]\nx = <${BROKEN}>\n");

        CHECK(c.ok);
        CHECK(c.str("A", "x") == "<>");
    }

    TEST_CASE("@set variables are not visible as keys")
    {
        loaded_config c("@set HIDDEN = 1\n[A]\nx = 1\n");

        CHECK(c.str("A", "HIDDEN", "<none>") == "<none>");
        CHECK(c.str("Default", "HIDDEN", "<none>") == "<none>");
    }
}

TEST_SUITE("variables: ${...}")
{
    TEST_CASE("an unknown variable expands to nothing")
    {
        loaded_config c("[A]\nv = a${REIN_SURELY_UNDEFINED_VARIABLE}b\n");

        CHECK(c.ok);
        CHECK(c.str("A", "v") == "ab");
    }

    TEST_CASE("several variables in one value, adjacent and repeated")
    {
        loaded_config c(R"REIN(
            @set A = 1
            @set B = 2

            [S]
            v = ${A}${B}${A}-${B}
        )REIN");

        CHECK(c.str("S", "v") == "121-2");
    }

    TEST_CASE("variables inside quoted values")
    {
        loaded_config c(R"REIN(
            @set NAME = World

            [S]
            v = "Hello, ${NAME}! # not a comment"
        )REIN");

        CHECK(c.str("S", "v") == "Hello, World! # not a comment");
    }

    TEST_CASE("malformed references stay as plain text")
    {
        loaded_config c(
            "@set X = 1\n[A]\nunclosed = ${X\nbare = $X\nlonely = cost $\nbrace = {X}\n");

        CHECK(c.str("A", "unclosed") == "${X");
        CHECK(c.str("A", "bare") == "$X");
        CHECK(c.str("A", "lonely") == "cost $");
        CHECK(c.str("A", "brace") == "{X}");
    }

    TEST_CASE("${Section.key} reads a value from another section")
    {
        loaded_config c(R"REIN(
            [Colors]
            red = 225; 0; 0; 1
            name = crimson

            [Button]
            fill = ${Colors.red}
            label = ${Colors.name} button
        )REIN");

        CHECK(c.str("Button", "fill") == "225; 0; 0; 1");
        CHECK(c.str("Button", "label") == "crimson button");
    }

    TEST_CASE("${Section.key} works inside the same section")
    {
        loaded_config c("[S]\nbase = 10\nsame = ${S.base}\n");

        CHECK(c.str("S", "same") == "10");
    }

    TEST_CASE("${Section.key} only sees keys that were parsed above it")
    {
        loaded_config c(R"REIN(
            [Early]
            e = <${Late.value}>

            [Late]
            value = ready

            [After]
            a = <${Late.value}>
        )REIN");

        CHECK(c.str("Early", "e") == "<>");
        CHECK(c.str("After", "a") == "<ready>");
    }

    TEST_CASE("the last dot splits the section from the key")
    {
        loaded_config c(R"REIN(
            [window.main.panel]
            title = Hello

            [Check]
            v = ${window.main.panel.title}
        )REIN");

        CHECK(c.str("Check", "v") == "Hello");
    }

    TEST_CASE("a reference to a missing section or key is empty")
    {
        loaded_config c("[A]\nx = 1\n[B]\nno_section = <${Nope.x}>\nno_key = <${A.nope}>\n");

        CHECK(c.str("B", "no_section") == "<>");
        CHECK(c.str("B", "no_key") == "<>");
    }

    TEST_CASE("values are expanded once, at parse time")
    {
        loaded_config c(R"REIN(
            [A]
            x = 1
            y = ${A.x}

            [A]
            x = 2
        )REIN");

        CHECK(c.str("A", "y") == "1");
        CHECK(c.str("A", "x") == "2");
    }

    TEST_CASE("a value that holds '${' text is not expanded a second time")
    {
        loaded_config c("@set LIT = \"$${X}\"\n@set X = boom\n[A]\nv = ${LIT}\n");

        CHECK(c.str("A", "v") == "${X}");
    }
}

TEST_SUITE("variables: environment")
{
    TEST_CASE("${VAR} falls back to the OS environment when there is no @set")
    {
        setenv("REIN_TEST_FALLBACK_ENV", "from_os", 1);

        loaded_config c("[A]\nv = ${REIN_TEST_FALLBACK_ENV}\n");

        CHECK(c.str("A", "v") == "from_os");
        unsetenv("REIN_TEST_FALLBACK_ENV");
    }

    TEST_CASE("${SYSENV:VAR} of an unset variable is empty")
    {
        unsetenv("REIN_TEST_UNSET_ENV");

        loaded_config c("[A]\nv = <${SYSENV:REIN_TEST_UNSET_ENV}>\n");

        CHECK(c.ok);
        CHECK(c.str("A", "v") == "<>");
    }

    TEST_CASE("${SYSENV:VAR} can build paths and be used in @set")
    {
        setenv("REIN_TEST_HOME", "/home/tester", 1);

        loaded_config c(R"REIN(
            @set SAVES = ${SYSENV:REIN_TEST_HOME}/saves

            [Paths]
            saves = ${SAVES}
            config = ${SYSENV:REIN_TEST_HOME}/.config/app
        )REIN");

        CHECK(c.str("Paths", "saves") == "/home/tester/saves");
        CHECK(c.str("Paths", "config") == "/home/tester/.config/app");
        unsetenv("REIN_TEST_HOME");
    }

    TEST_CASE("an empty environment variable is an empty value")
    {
        setenv("REIN_TEST_EMPTY_ENV", "", 1);

        loaded_config c("[A]\nv = <${SYSENV:REIN_TEST_EMPTY_ENV}>\n");

        CHECK(c.str("A", "v") == "<>");
        unsetenv("REIN_TEST_EMPTY_ENV");
    }
}
