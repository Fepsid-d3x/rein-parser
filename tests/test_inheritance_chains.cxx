#include "doctest.h"
#include "test_util.h"

TEST_SUITE("inheritance chains")
{
    TEST_CASE("a chain A <- B <- C declared in reverse order")
    {
        loaded_config c(R"REIN(
            [C : [B]]
            c = 3

            [B : [A]]
            b = 2

            [A]
            a = 1
        )REIN");

        CHECK(rein_get_int(c.cfg, "C", "a", 0) == 1);
        CHECK(rein_get_int(c.cfg, "C", "b", 0) == 2);
        CHECK(rein_get_int(c.cfg, "C", "c", 0) == 3);
        CHECK(rein_get_int(c.cfg, "B", "a", 0) == 1);
        CHECK(rein_get_int(c.cfg, "B", "c", 0) == 0);
        CHECK(rein_get_int(c.cfg, "A", "b", 0) == 0);
    }

    TEST_CASE("a chain declared in natural order")
    {
        loaded_config c(R"REIN(
            [A]
            a = 1

            [B : [A]]
            b = 2

            [C : [B]]
            c = 3

            [D : [C]]
            d = 4
        )REIN");

        CHECK(rein_get_int(c.cfg, "D", "a", 0) == 1);
        CHECK(rein_get_int(c.cfg, "D", "b", 0) == 2);
        CHECK(rein_get_int(c.cfg, "D", "c", 0) == 3);
        CHECK(rein_get_int(c.cfg, "D", "d", 0) == 4);
    }

    TEST_CASE("the nearest ancestor wins when several levels define a key")
    {
        loaded_config c(R"REIN(
            [A]
            x = from_a
            y = from_a
            z = from_a

            [B : [A]]
            y = from_b
            z = from_b

            [C : [B]]
            z = from_c
        )REIN");

        CHECK(c.str("C", "x") == "from_a");
        CHECK(c.str("C", "y") == "from_b");
        CHECK(c.str("C", "z") == "from_c");
        CHECK(c.str("B", "z") == "from_b");
        CHECK(c.str("A", "z") == "from_a");
    }

    TEST_CASE("a child never changes its parent or its siblings")
    {
        loaded_config c(R"REIN(
            [Base]
            shared = 1

            [Left : [Base]]
            left_only = 2
            shared = 10

            [Right : [Base]]
            right_only = 3
        )REIN");

        CHECK(rein_get_int(c.cfg, "Base", "shared", 0) == 1);
        CHECK(rein_get_int(c.cfg, "Base", "left_only", -1) == -1);
        CHECK(rein_get_int(c.cfg, "Right", "shared", 0) == 1);
        CHECK(rein_get_int(c.cfg, "Right", "left_only", -1) == -1);
        CHECK(rein_get_int(c.cfg, "Left", "right_only", -1) == -1);
    }

    TEST_CASE("many children of one parent")
    {
        std::string text = "[Parent]\nbase = 7\n";
        for (int i = 0; i < 200; ++i)
            text += "[Kid" + std::to_string(i) + " : [Parent]]\nid = " + std::to_string(i) + "\n";
        loaded_config c(text);

        CHECK(rein_get_int(c.cfg, "Kid0", "base", 0) == 7);
        CHECK(rein_get_int(c.cfg, "Kid199", "base", 0) == 7);
        CHECK(rein_get_int(c.cfg, "Kid199", "id", 0) == 199);
    }

    TEST_CASE("a very deep chain")
    {
        std::string text;
        for (int i = 299; i >= 1; --i)
            text += "[L" + std::to_string(i) + " : [L" + std::to_string(i - 1) + "]]\nown" +
                    std::to_string(i) + " = " + std::to_string(i) + "\n";
        text += "[L0]\nroot = 42\n";
        loaded_config c(text);

        CHECK(c.ok);
        CHECK(rein_get_int(c.cfg, "L299", "root", 0) == 42);
        CHECK(rein_get_int(c.cfg, "L299", "own1", 0) == 1);
        CHECK(rein_get_int(c.cfg, "L299", "own150", 0) == 150);
    }

    TEST_CASE("header spacing and compact forms")
    {
        loaded_config c(R"REIN(
            [Base]
            v = 1

            [ Spaced   :   [ Base ] ]
            a = 2

            [Compact:[Base]]
            b = 3

            [Tabbed	:	[Base]]
            c = 4
        )REIN");

        CHECK(rein_get_int(c.cfg, "Spaced", "v", 0) == 1);
        CHECK(rein_get_int(c.cfg, "Compact", "v", 0) == 1);
        CHECK(rein_get_int(c.cfg, "Tabbed", "v", 0) == 1);
        CHECK(rein_get_int(c.cfg, "Spaced", "a", 0) == 2);
        CHECK(rein_get_int(c.cfg, "Compact", "b", 0) == 3);
        CHECK(rein_get_int(c.cfg, "Tabbed", "c", 0) == 4);
    }

    TEST_CASE("section names with dots work as children and parents")
    {
        loaded_config c(R"REIN(
            [Ui.Base]
            font = serif
            size = 12

            [Ui.Button : [Ui.Base]]
            size = 14
        )REIN");

        CHECK(c.str("Ui.Button", "font") == "serif");
        CHECK(rein_get_int(c.cfg, "Ui.Button", "size", 0) == 14);
    }

    TEST_CASE("a parent that is extended later still passes the new keys down")
    {
        loaded_config c(R"REIN(
            [Base]
            a = 1

            [Child : [Base]]
            own = 2

            [Base]
            b = 3
        )REIN");

        CHECK(rein_get_int(c.cfg, "Child", "a", 0) == 1);
        CHECK(rein_get_int(c.cfg, "Child", "b", 0) == 3);
    }

    TEST_CASE("redeclaring a section with a different parent replaces the parent")
    {
        loaded_config c(R"REIN(
            [X]
            from = x

            [Y]
            from = y
            only_y = 1

            [Child : [X]]
            own = 1

            [Child : [Y]]
            own2 = 2
        )REIN");

        CHECK(c.str("Child", "from") == "y");
        CHECK(rein_get_int(c.cfg, "Child", "only_y", 0) == 1);
        CHECK(rein_get_int(c.cfg, "Child", "own", 0) == 1);
        CHECK(rein_get_int(c.cfg, "Child", "own2", 0) == 2);
    }

    TEST_CASE("an inheritance cycle is ignored and every section keeps its own keys")
    {
        loaded_config c(R"REIN(
            [A : [B]]
            a = 1

            [B : [A]]
            b = 2
        )REIN");

        CHECK(c.ok);
        CHECK(rein_get_int(c.cfg, "A", "a", 0) == 1);
        CHECK(rein_get_int(c.cfg, "B", "b", 0) == 2);
    }

    TEST_CASE("a longer cycle and a section inheriting from itself do not hang")
    {
        loaded_config c(R"REIN(
            [A : [B]]
            a = 1

            [B : [C]]
            b = 2

            [C : [A]]
            c = 3

            [Self : [Self]]
            s = 4
        )REIN");

        CHECK(c.ok);
        CHECK(rein_get_int(c.cfg, "A", "a", 0) == 1);
        CHECK(rein_get_int(c.cfg, "C", "c", 0) == 3);
        CHECK(rein_get_int(c.cfg, "Self", "s", 0) == 4);
    }

    TEST_CASE("a child of a cyclic section still resolves")
    {
        loaded_config c(R"REIN(
            [A : [B]]
            a = 1

            [B : [A]]
            b = 2

            [Kid : [A]]
            k = 3
        )REIN");

        CHECK(c.ok);
        CHECK(rein_get_int(c.cfg, "Kid", "k", 0) == 3);
        CHECK(rein_get_int(c.cfg, "Kid", "a", 0) == 1);
    }

    TEST_CASE("inherited values keep their type conversions")
    {
        loaded_config c(R"REIN(
            [Base]
            count = 12
            ratio = 0.25
            flag = yes
            list = 1; 2; 3
            name = "Base Name"

            [Child : [Base]]
            other = 1
        )REIN");

        CHECK(rein_get_int(c.cfg, "Child", "count", 0) == 12);
        CHECK(rein_get_float(c.cfg, "Child", "ratio", 0) == 0.25f);
        CHECK(rein_get_bool(c.cfg, "Child", "flag", 0) == 1);
        CHECK(c.str("Child", "name") == "Base Name");

        int out[4] = {};
        CHECK(rein_get_int_array(c.cfg, "Child", "list", ';', out, 4) == 3);
        CHECK(out[2] == 3);
    }

    TEST_CASE("variables are expanded in the parent before the child inherits")
    {
        loaded_config c(R"REIN(
            @set GREETING = "hello"

            [Base]
            msg = ${GREETING} world

            [Child : [Base]]
            x = 1
        )REIN");

        CHECK(c.str("Child", "msg") == "hello world");
    }

    TEST_CASE("${Child.key} sees keys that the child inherits")
    {
        loaded_config c(R"REIN(
            [Base]
            color = red

            [Child : [Base]]
            size = 5

            [Report]
            picked = ${Child.color}
            own = ${Child.size}
        )REIN");

        CHECK(c.str("Report", "picked") == "red");
        CHECK(c.str("Report", "own") == "5");
    }

    TEST_CASE("an unknown parent keeps the child's own keys and the parse succeeds")
    {
        loaded_config c("[Orphan : [Nobody]]\nx = 1\n[Other]\ny = 2\n");

        CHECK(c.ok);
        CHECK(rein_get_int(c.cfg, "Orphan", "x", 0) == 1);
        CHECK(rein_get_int(c.cfg, "Other", "y", 0) == 2);
    }

    TEST_CASE("presets: one base, several variations")
    {
        loaded_config c(R"REIN(
            [Preset]
            width = 1280
            height = 720
            fullscreen = no
            vsync = yes

            [Preset.Low : [Preset]]
            width = 640
            height = 360
            vsync = no

            [Preset.High : [Preset]]
            width = 1920
            height = 1080
            fullscreen = yes
        )REIN");

        CHECK(rein_get_int(c.cfg, "Preset.Low", "width", 0) == 640);
        CHECK(rein_get_bool(c.cfg, "Preset.Low", "vsync", 1) == 0);
        CHECK(rein_get_bool(c.cfg, "Preset.Low", "fullscreen", 1) == 0);
        CHECK(rein_get_int(c.cfg, "Preset.High", "height", 0) == 1080);
        CHECK(rein_get_bool(c.cfg, "Preset.High", "fullscreen", 0) == 1);
        CHECK(rein_get_bool(c.cfg, "Preset.High", "vsync", 0) == 1);
    }
}
