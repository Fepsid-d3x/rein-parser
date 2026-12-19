#include "doctest.h"
#include "test_util.h"

static std::string saved_text(rein_document_t *doc, rein_fixture &fx, const char *name = "out.rein")
{
    std::string p = fx.path(name);
    REQUIRE(rein_doc_save_as(doc, p.c_str()));
    return read_text(p);
}

TEST_SUITE("writer: file layout")
{
    TEST_CASE("a document is written in the order it was built")
    {
        rein_fixture fx;
        rein_document_t *doc = rein_doc_create_new_config(nullptr, false);

        rein_doc_add_comment(doc, "generated");
        rein_doc_add_global_var(doc, "VERSION", "1.0", "");
        rein_doc_add_include(doc, "theme.rein", "base theme");
        rein_doc_add_section(doc, "App", "main section");
        rein_doc_add_value(doc, "App", "name", "Game", "display name");
        rein_doc_add_value(doc, "App", "title", "My Game", "");
        rein_doc_add_section(doc, "Other", "");
        rein_doc_add_value(doc, "Other", "x", "1", "");

        CHECK(saved_text(doc, fx) == "# generated\n"
                                     "@set VERSION = 1.0\n"
                                     "@include \"theme.rein\"  # base theme\n"
                                     "\n"
                                     "# main section\n"
                                     "[App]\n"
                                     "name = Game  # display name\n"
                                     "title = \"My Game\"\n"
                                     "\n"
                                     "[Other]\n"
                                     "x = 1\n");
        rein_doc_free(doc);
    }

    TEST_CASE("rein_doc_add_blank inserts an empty line between header directives")
    {
        rein_fixture fx;
        rein_document_t *doc = rein_doc_create_new_config(nullptr, false);

        rein_doc_add_comment(doc, "top");
        rein_doc_add_blank(doc);
        rein_doc_add_global_var(doc, "A", "1", "");

        CHECK(saved_text(doc, fx) == "# top\n\n@set A = 1\n");
        rein_doc_free(doc);
    }

    TEST_CASE("a document with only sections has no header")
    {
        rein_fixture fx;
        rein_document_t *doc = rein_doc_create_new_config(nullptr, false);

        rein_doc_add_value(doc, "A", "x", "1", "");
        rein_doc_add_value(doc, "B", "y", "2", "");

        CHECK(saved_text(doc, fx) == "[A]\nx = 1\n\n[B]\ny = 2\n");
        rein_doc_free(doc);
    }

    TEST_CASE("an empty document is an empty file")
    {
        rein_fixture fx;
        rein_document_t *doc = rein_doc_create_new_config(nullptr, false);

        CHECK(saved_text(doc, fx) == "");
        rein_doc_free(doc);
    }

    TEST_CASE("subkeys are written as key[sub] and key[a][b]")
    {
        rein_fixture fx;
        rein_document_t *doc = rein_doc_create_new_config(nullptr, false);

        const char *levels[] = {"warrior", "hp"};
        rein_doc_add_subkey_value(doc, "S", "pos", "x", "10", "");
        rein_doc_add_subkey_multi_value(doc, "S", "hero", levels, 2, "120", "");

        CHECK(saved_text(doc, fx) == "[S]\npos[x] = 10\nhero[warrior][hp] = 120\n");
        rein_doc_free(doc);
    }

    TEST_CASE("a parent is written in [Child : [Parent]] form")
    {
        rein_fixture fx;
        rein_document_t *doc = rein_doc_create_new_config(nullptr, false);

        rein_doc_add_value(doc, "Base", "health", "100", "");
        rein_doc_add_value(doc, "Child", "name", "Hero", "");
        rein_doc_set_section_parent(doc, "Child", "Base");

        std::string text = saved_text(doc, fx);
        CHECK(text.find("[Child : [Base]]\n") != std::string::npos);
        rein_doc_free(doc);
    }
}

TEST_SUITE("writer: quoting")
{
    TEST_CASE("only values that need quotes get them")
    {
        rein_fixture fx;
        rein_document_t *doc = rein_doc_create_new_config(nullptr, false);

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

        std::string text = saved_text(doc, fx);
        CHECK(text.find("plain = value\n") != std::string::npos);
        CHECK(text.find("number = 42\n") != std::string::npos);
        CHECK(text.find("space = \"two words\"\n") != std::string::npos);
        CHECK(text.find("hash = \"#ffaa00\"\n") != std::string::npos);
        CHECK(text.find("equals = \"a=b\"\n") != std::string::npos);
        CHECK(text.find("empty = \"\"\n") != std::string::npos);
        CHECK(text.find("padded = \" x \"\n") != std::string::npos);
        CHECK(text.find("quote = \"say \\\"hi\\\"\"\n") != std::string::npos);
        CHECK(text.find("newline = \"a\\nb\"\n") != std::string::npos);
        CHECK(text.find("backslash_end = \"C:\\\\dir\\\\\"\n") != std::string::npos);
        rein_doc_free(doc);
    }

    TEST_CASE("every value reads back unchanged")
    {
        rein_fixture fx;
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

        rein_document_t *doc = rein_doc_create_new_config(nullptr, false);
        for (int i = 0; i < (int)(sizeof(values) / sizeof(values[0])); ++i)
            rein_doc_add_value(doc, "V", ("k" + std::to_string(i)).c_str(), values[i], "");
        std::string p = fx.path("rt.rein");
        REQUIRE(rein_doc_save_as(doc, p.c_str()));
        rein_doc_free(doc);

        rein_config_t *cfg = rein_alloc();
        REQUIRE(rein_parse(cfg, p.c_str(), false));
        for (int i = 0; i < (int)(sizeof(values) / sizeof(values[0])); ++i)
            CHECK(std::string(rein_get(cfg, "V", ("k" + std::to_string(i)).c_str(), "<missing>")) ==
                  values[i]);
        rein_destroy(cfg);
    }

    TEST_CASE("a trailing comment does not leak into the value")
    {
        rein_fixture fx;
        rein_document_t *doc = rein_doc_create_new_config(nullptr, false);
        rein_doc_add_value(doc, "S", "a", "1", "first comment");
        rein_doc_add_value(doc, "S", "b", "x y", "second # comment");
        std::string p = fx.path("c.rein");
        REQUIRE(rein_doc_save_as(doc, p.c_str()));
        rein_doc_free(doc);

        rein_config_t *cfg = rein_alloc();
        REQUIRE(rein_parse(cfg, p.c_str(), false));
        CHECK(std::string(rein_get(cfg, "S", "a", "")) == "1");
        CHECK(std::string(rein_get(cfg, "S", "b", "")) == "x y");
        rein_destroy(cfg);
    }
}

TEST_SUITE("writer: editing")
{
    TEST_CASE("add_global_var updates an existing variable instead of duplicating it")
    {
        rein_fixture fx;
        rein_document_t *doc = rein_doc_create_new_config(nullptr, false);

        rein_doc_add_global_var(doc, "V", "1", "");
        rein_doc_add_global_var(doc, "V", "2", "");
        rein_doc_add_global_var(doc, "W", "3", "");

        CHECK(saved_text(doc, fx) == "@set V = 2\n@set W = 3\n");
        rein_doc_free(doc);
    }

    TEST_CASE("add_value overwrites in place and keeps the key order")
    {
        rein_fixture fx;
        rein_document_t *doc = rein_doc_create_new_config(nullptr, false);

        rein_doc_add_value(doc, "S", "a", "1", "");
        rein_doc_add_value(doc, "S", "b", "2", "");
        rein_doc_add_value(doc, "S", "a", "10", "");

        CHECK(saved_text(doc, fx) == "[S]\na = 10\nb = 2\n");
        rein_doc_free(doc);
    }

    TEST_CASE("add_section twice does not create a second section")
    {
        rein_fixture fx;
        rein_document_t *doc = rein_doc_create_new_config(nullptr, false);

        rein_doc_add_section(doc, "S", "");
        rein_doc_add_value(doc, "S", "a", "1", "");
        rein_doc_add_section(doc, "S", "");

        CHECK(saved_text(doc, fx) == "[S]\na = 1\n");
        rein_doc_free(doc);
    }

    TEST_CASE("removing values, subkeys and sections")
    {
        rein_fixture fx;
        rein_document_t *doc = rein_doc_create_new_config(nullptr, false);

        rein_doc_add_value(doc, "A", "keep", "1", "");
        rein_doc_add_value(doc, "A", "drop", "2", "");
        rein_doc_add_subkey_value(doc, "A", "k", "x", "1", "");
        rein_doc_add_subkey_value(doc, "A", "k", "y", "2", "");
        rein_doc_add_value(doc, "B", "z", "3", "");

        rein_doc_remove_value(doc, "A", "drop");
        rein_doc_remove_subkey_value(doc, "A", "k", "x");
        rein_doc_remove_section(doc, "B");

        CHECK(saved_text(doc, fx) == "[A]\nkeep = 1\nk[y] = 2\n");
        rein_doc_free(doc);
    }

    TEST_CASE("removing something that does not exist changes nothing")
    {
        rein_fixture fx;
        rein_document_t *doc = rein_doc_create_new_config(nullptr, false);
        rein_doc_add_value(doc, "A", "x", "1", "");

        rein_doc_remove_value(doc, "A", "nope");
        rein_doc_remove_value(doc, "Nope", "x");
        rein_doc_remove_subkey_value(doc, "A", "k", "nope");
        rein_doc_remove_section(doc, "Nope");

        CHECK(saved_text(doc, fx) == "[A]\nx = 1\n");
        rein_doc_free(doc);
    }

    TEST_CASE("NULL documents and arguments are ignored")
    {
        rein_doc_add_comment(nullptr, "x");
        rein_doc_add_blank(nullptr);
        rein_doc_add_include(nullptr, "x", "");
        rein_doc_add_global_var(nullptr, "x", "1", "");
        rein_doc_add_section(nullptr, "S", "");
        rein_doc_add_value(nullptr, "S", "k", "v", "");
        rein_doc_remove_value(nullptr, "S", "k");
        rein_doc_remove_section(nullptr, "S");
        rein_doc_free(nullptr);
        CHECK_FALSE(rein_doc_save(nullptr));
        CHECK_FALSE(rein_doc_save_as(nullptr, "/tmp/x"));
    }
}

TEST_SUITE("writer: stack documents")
{
    TEST_CASE("rein_doc_init and rein_doc_clear manage a document you own")
    {
        rein_fixture fx;
        std::string p = fx.path("stack.rein");

        rein_document_t doc;
        rein_doc_init(&doc, p.c_str());
        rein_doc_add_value(&doc, "A", "x", "1", "");
        CHECK(rein_doc_save(&doc));
        rein_doc_clear(&doc);

        CHECK(doc.section_count == 0);
        CHECK(doc.directive_count == 0);

        rein_doc_add_value(&doc, "B", "y", "2", "");
        CHECK(rein_doc_save_as(&doc, p.c_str()));
        rein_doc_clear(&doc);

        CHECK(read_text(p) == "[B]\ny = 2\n");
    }

    TEST_CASE("a zero-initialised document works with rein_doc_load")
    {
        rein_fixture fx;
        std::string p = fx.write("in.rein", "[A]\nx = 1\n");

        rein_document_t doc = {};
        REQUIRE(rein_doc_load(&doc, p.c_str()));
        rein_doc_add_value(&doc, "A", "y", "2", "");
        CHECK(saved_text(&doc, fx, "out.rein") == "[A]\nx = 1\ny = 2\n");
        rein_doc_clear(&doc);
    }

    TEST_CASE("rein_doc_load replaces what the document held before")
    {
        rein_fixture fx;
        std::string p = fx.write("in.rein", "[New]\nz = 3\n");

        rein_document_t doc;
        rein_doc_init(&doc, nullptr);
        rein_doc_add_value(&doc, "Old", "x", "1", "");
        REQUIRE(rein_doc_load(&doc, p.c_str()));

        CHECK(saved_text(&doc, fx, "out.rein") == "[New]\nz = 3\n");
        rein_doc_clear(&doc);
    }
}

TEST_SUITE("writer: loading existing files")
{
    TEST_CASE("a missing file or a NULL path cannot be loaded")
    {
        rein_document_t doc = {};
        CHECK_FALSE(rein_doc_load(&doc, "/nonexistent/file.rein"));
        CHECK_FALSE(rein_doc_load(&doc, nullptr));
        CHECK_FALSE(rein_doc_load(nullptr, "/tmp/x"));
        rein_doc_clear(&doc);
    }

    TEST_CASE("continuation lines, raw blocks, inheritance and Default keys survive load and save")
    {
        rein_fixture fx;
        std::string src = fx.write("src.rein",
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

        rein_document_t doc = {};
        REQUIRE(rein_doc_load(&doc, src.c_str()));
        std::string dst = fx.path("dst.rein");
        REQUIRE(rein_doc_save_as(&doc, dst.c_str()));
        rein_doc_clear(&doc);

        rein_config_t *a = rein_alloc();
        rein_config_t *b = rein_alloc();
        REQUIRE(rein_parse(a, src.c_str(), false));
        REQUIRE(rein_parse(b, dst.c_str(), false));

        const char *keys[][2] = {{"Default", "lonely"},
                                 {"Base", "health"},
                                 {"Base", "list"},
                                 {"Base", "raw"},
                                 {"Child", "name"},
                                 {"Child", "health"},
                                 {"Child", "list"},
                                 {"Child", "msg[en]"}};
        for (auto &k : keys)
        {
            CAPTURE(k[0]);
            CAPTURE(k[1]);
            CHECK(cstr(rein_get(a, k[0], k[1], nullptr)) != "<null>");
            CHECK(cstr(rein_get(a, k[0], k[1], nullptr)) == cstr(rein_get(b, k[0], k[1], nullptr)));
        }
        CHECK(std::string(rein_get(b, "Base", "list", "")) == "a; b; c");
        CHECK(std::string(rein_get(b, "Base", "raw", "")) == "line one\nline two # kept");

        rein_destroy(a);
        rein_destroy(b);
    }

    TEST_CASE("header comments are kept, trailing comments are dropped")
    {
        rein_fixture fx;
        std::string src = fx.write("src.rein",
                                   "# project settings\n"
                                   "\n"
                                   "[App]   # section note\n"
                                   "x = 1   # value note\n");

        rein_document_t doc = {};
        REQUIRE(rein_doc_load(&doc, src.c_str()));
        std::string text = saved_text(&doc, fx, "dst.rein");
        rein_doc_clear(&doc);

        CHECK(text.find("# project settings") != std::string::npos);
        CHECK(text.find("section note") == std::string::npos);
        CHECK(text.find("value note") == std::string::npos);
        CHECK(text.find("x = 1") != std::string::npos);
    }

    TEST_CASE("@set and @include after the first section are moved above it on save")
    {
        rein_fixture fx;
        fx.write("extra.rein", "[Extra]\ne = 1\n");
        std::string src = fx.write("src.rein",
                                   "[App]\n"
                                   "x = 1\n"
                                   "@set LATE = 5\n"
                                   "@include \"extra.rein\"\n"
                                   "y = ${LATE}\n");

        rein_document_t doc = {};
        REQUIRE(rein_doc_load(&doc, src.c_str()));
        std::string text = saved_text(&doc, fx, "dst.rein");
        rein_doc_clear(&doc);

        size_t set_pos = text.find("@set LATE");
        size_t inc_pos = text.find("@include");
        size_t sec_pos = text.find("[App]");
        REQUIRE(set_pos != std::string::npos);
        REQUIRE(inc_pos != std::string::npos);
        REQUIRE(sec_pos != std::string::npos);
        CHECK(set_pos < sec_pos);
        CHECK(inc_pos < sec_pos);

        rein_config_t *cfg = rein_alloc();
        REQUIRE(rein_parse(cfg, (fx.dir + "/dst.rein").c_str(), false));
        CHECK(rein_get_int(cfg, "App", "x", 0) == 1);
        CHECK(rein_get_int(cfg, "Extra", "e", 0) == 1);
        rein_destroy(cfg);
    }

    TEST_CASE("edit a real config: change, add and remove, then save in place")
    {
        rein_fixture fx;
        std::string p = fx.write("settings.rein",
                                 "# user settings\n"
                                 "[Video]\n"
                                 "width = 1280\n"
                                 "height = 720\n"
                                 "vsync = yes\n"
                                 "\n"
                                 "[Audio]\n"
                                 "volume = 0.5\n");

        rein_document_t doc = {};
        REQUIRE(rein_doc_load(&doc, p.c_str()));
        rein_doc_add_value(&doc, "Video", "width", "1920", "");
        rein_doc_add_value(&doc, "Video", "height", "1080", "");
        rein_doc_remove_value(&doc, "Video", "vsync");
        rein_doc_add_value(&doc, "Audio", "muted", "no", "");
        rein_doc_add_value(&doc, "Controls", "jump", "Space bar", "");
        REQUIRE(rein_doc_save(&doc));
        rein_doc_clear(&doc);

        rein_config_t *cfg = rein_alloc();
        REQUIRE(rein_parse(cfg, p.c_str(), false));
        CHECK(rein_get_int(cfg, "Video", "width", 0) == 1920);
        CHECK(rein_get_int(cfg, "Video", "height", 0) == 1080);
        CHECK(rein_get_bool(cfg, "Video", "vsync", 7) == 7);
        CHECK(rein_get_float(cfg, "Audio", "volume", 0) == 0.5f);
        CHECK(rein_get_bool(cfg, "Audio", "muted", 1) == 0);
        CHECK(std::string(rein_get(cfg, "Controls", "jump", "")) == "Space bar");
        rein_destroy(cfg);
    }
}

TEST_SUITE("writer: round trips through the parser")
{
    TEST_CASE("every writer feature produces a file the parser understands")
    {
        rein_fixture fx;
        fx.write("theme.rein", "[Theme]\nname = dark\n");
        std::string p = fx.path("all.rein");

        rein_document_t *doc = rein_doc_create_new_config(p.c_str(), false);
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
        REQUIRE(rein_doc_save(doc));
        rein_doc_free(doc);

        rein_config_t *cfg = rein_alloc();
        REQUIRE(rein_parse(cfg, p.c_str(), false));

        CHECK(std::string(rein_get(cfg, "Theme", "name", "")) == "dark");
        CHECK(rein_get_int(cfg, "Player", "health", 0) == 100);
        CHECK(rein_get_float(cfg, "Player", "speed", 0) == 5.5f);
        CHECK(std::string(rein_get(cfg, "Player", "name", "")) == "Sir Hero");
        CHECK(std::string(rein_get(cfg, "Player", "texture", "")) == "assets/player.png");

        int n = 0;
        char **tags = rein_get_array(cfg, "Player", "tags", ';', &n);
        CHECK(n == 3);
        rein_array_free(tags);

        CHECK(std::string(rein_get_subkey(cfg, "Player", "anim", "idle", "")) == "0; 1; 2");
        CHECK(std::string(rein_get_subkey_multi(cfg, "Player", "stats", levels, 2, "")) == "120");
        rein_destroy(cfg);
    }

    TEST_CASE("a saved file can be parsed in the background")
    {
        rein_fixture fx;
        std::string p = fx.path("async.rein");

        rein_document_t *doc = rein_doc_create_new_config(p.c_str(), false);
        for (int i = 0; i < 500; ++i)
            rein_doc_add_value(
                doc, "S", ("k" + std::to_string(i)).c_str(), std::to_string(i).c_str(), "");
        REQUIRE(rein_doc_save(doc));
        rein_doc_free(doc);

        rein_config_t *cfg = rein_alloc();
        REQUIRE(rein_parse(cfg, p.c_str(), true));
        CHECK(rein_wait(cfg) == 1);
        CHECK(rein_get_int(cfg, "S", "k499", -1) == 499);
        rein_destroy(cfg);
    }

    TEST_CASE("saving twice produces identical files")
    {
        rein_fixture fx;
        rein_document_t *doc = rein_doc_create_new_config(nullptr, false);
        rein_doc_add_comment(doc, "stable");
        rein_doc_add_value(doc, "S", "a", "x y", "note");
        rein_doc_add_value(doc, "T", "b", "2", "");

        std::string first = saved_text(doc, fx, "one.rein");
        std::string second = saved_text(doc, fx, "two.rein");
        CHECK(first == second);
        rein_doc_free(doc);
    }

    TEST_CASE("load, save, load again gives a stable file")
    {
        rein_fixture fx;
        std::string src = fx.write(
            "src.rein",
            "# header\n@set V = 1\n\n[Base]\na = 1\n\n[Child : [Base]]\nb = \"two words\"\n");

        rein_document_t doc = {};
        REQUIRE(rein_doc_load(&doc, src.c_str()));
        std::string once = saved_text(&doc, fx, "once.rein");
        rein_doc_clear(&doc);

        REQUIRE(rein_doc_load(&doc, (fx.dir + "/once.rein").c_str()));
        std::string twice = saved_text(&doc, fx, "twice.rein");
        rein_doc_clear(&doc);

        CHECK(once == twice);
    }
}
