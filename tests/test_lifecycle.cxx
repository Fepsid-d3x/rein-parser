#include "doctest.h"
#include "test_util.h"

TEST_SUITE("config lifecycle")
{
    TEST_CASE("rein_alloc returns an empty config that answers with fallbacks")
    {
        rein_config_t *cfg = rein_alloc();

        REQUIRE(cfg != nullptr);
        CHECK(std::string(rein_get(cfg, "A", "x", "fb")) == "fb");
        CHECK(rein_get_int(cfg, "A", "x", 5) == 5);
        CHECK(rein_get_subkeys(cfg, "A", "x", nullptr) == nullptr);
        rein_destroy(cfg);
    }

    TEST_CASE("a config on the stack is released with rein_free")
    {
        rein_fixture fx;
        std::string p = fx.write("a.rein", "[A]\nx = 1\n");

        rein_config_t cfg = {};
        CHECK(rein_parse(&cfg, p.c_str(), false));
        CHECK(rein_get_int(&cfg, "A", "x", 0) == 1);

        rein_free(&cfg);
        CHECK(rein_get_int(&cfg, "A", "x", 0) == 0);
    }

    TEST_CASE("a config can be reused after rein_free")
    {
        rein_fixture fx;
        std::string a = fx.write("a.rein", "[A]\nx = 1\n");
        std::string b = fx.write("b.rein", "[B]\ny = 2\n");

        rein_config_t cfg = {};
        CHECK(rein_parse(&cfg, a.c_str(), false));
        rein_free(&cfg);
        CHECK(rein_parse(&cfg, b.c_str(), false));

        CHECK(rein_get_int(&cfg, "B", "y", 0) == 2);
        CHECK(rein_get_int(&cfg, "A", "x", -1) == -1);
        rein_free(&cfg);
    }

    TEST_CASE("rein_free twice is harmless")
    {
        rein_fixture fx;
        std::string p = fx.write("a.rein", "[A]\nx = 1\n");

        rein_config_t cfg = {};
        rein_parse(&cfg, p.c_str(), false);
        rein_free(&cfg);
        rein_free(&cfg);
    }

    TEST_CASE("parsing a second file replaces the first one completely")
    {
        rein_fixture fx;
        std::string a = fx.write("a.rein", "@set V = 1\n[A]\nx = ${V}\n[Gone]\ny = 1\n");
        std::string b = fx.write("b.rein", "[B]\nz = ${V}\n");

        rein_config_t *cfg = rein_alloc();
        CHECK(rein_parse(cfg, a.c_str(), false));
        CHECK(rein_get_int(cfg, "A", "x", 0) == 1);

        CHECK(rein_parse(cfg, b.c_str(), false));
        CHECK(std::string(rein_get(cfg, "B", "z", "<none>")) == "");
        CHECK(std::string(rein_get(cfg, "A", "x", "<none>")) == "<none>");
        CHECK(std::string(rein_get(cfg, "Gone", "y", "<none>")) == "<none>");
        rein_destroy(cfg);
    }

    TEST_CASE("a failed parse leaves an empty, still usable config")
    {
        rein_fixture fx;
        std::string good = fx.write("good.rein", "[A]\nx = 1\n");

        rein_config_t *cfg = rein_alloc();
        CHECK(rein_parse(cfg, good.c_str(), false));
        CHECK_FALSE(rein_parse(cfg, "/nonexistent/file.rein", false));
        CHECK(rein_get_int(cfg, "A", "x", -1) == -1);

        CHECK(rein_parse(cfg, good.c_str(), false));
        CHECK(rein_get_int(cfg, "A", "x", -1) == 1);
        rein_destroy(cfg);
    }

    TEST_CASE("parsing a directory fails")
    {
        rein_fixture fx;
        rein_config_t *cfg = rein_alloc();

        CHECK_FALSE(rein_parse(cfg, fx.dir.c_str(), false));
        rein_destroy(cfg);
    }

    TEST_CASE("the same file can be parsed into many independent configs")
    {
        rein_fixture fx;
        std::string p = fx.write("a.rein", "[A]\nx = 1\n");

        rein_config_t *one = rein_alloc();
        rein_config_t *two = rein_alloc();
        CHECK(rein_parse(one, p.c_str(), false));
        CHECK(rein_parse(two, p.c_str(), false));
        rein_destroy(one);

        CHECK(rein_get_int(two, "A", "x", 0) == 1);
        rein_destroy(two);
    }

    TEST_CASE("strings returned by the getters stay valid until the config is destroyed")
    {
        std::string text = "[A]\nfirst = alpha\n";
        for (int i = 0; i < 20000; ++i)
            text += "k" + std::to_string(i) + " = value_number_" + std::to_string(i) + "\n";
        loaded_config c(text);

        const char *first = rein_get(c.cfg, "A", "first", "");
        const char *mid = rein_get(c.cfg, "A", "k10000", "");
        const char *last = rein_get(c.cfg, "A", "k19999", "");

        for (int i = 0; i < 20000; i += 3)
            (void)rein_get(c.cfg, "A", ("k" + std::to_string(i)).c_str(), "");

        CHECK(std::string(first) == "alpha");
        CHECK(std::string(mid) == "value_number_10000");
        CHECK(std::string(last) == "value_number_19999");
        CHECK(first == rein_get(c.cfg, "A", "first", ""));
    }
}

TEST_SUITE("null arguments")
{
    TEST_CASE("every entry point tolerates NULL")
    {
        rein_config_t *cfg = rein_alloc();

        CHECK(rein_parse(nullptr, "x.rein", false) == 0);
        CHECK(rein_parse(cfg, nullptr, false) == 0);
        CHECK(rein_wait(nullptr) == 0);
        rein_destroy(nullptr);
        rein_free(nullptr);
        rein_array_free(nullptr);

        CHECK(std::string(rein_get(nullptr, "A", "x", "fb")) == "fb");
        CHECK(rein_get_int(nullptr, "A", "x", 4) == 4);
        CHECK(rein_get_float(nullptr, "A", "x", 4.5f) == 4.5f);
        CHECK(rein_get_bool(nullptr, "A", "x", 1) == 1);
        CHECK(rein_get_array(nullptr, "A", "x", ';', nullptr) == nullptr);
        CHECK(rein_get_subkeys(nullptr, "A", "x", nullptr) == nullptr);
        CHECK(std::string(rein_get_subkey(nullptr, "A", "x", "y", "fb")) == "fb");

        int ints[2];
        float floats[2];
        CHECK(rein_get_int_array(nullptr, "A", "x", ';', ints, 2) == 0);
        CHECK(rein_get_float_array(nullptr, "A", "x", ';', floats, 2) == 0);
        rein_destroy(cfg);
    }

    TEST_CASE("the fallback pointer is returned as is")
    {
        loaded_config c("[A]\nx = 1\n");

        const char *fb = "my fallback";
        CHECK(rein_get(c.cfg, "A", "missing", fb) == fb);
        CHECK(rein_get(c.cfg, "A", "missing", nullptr) == nullptr);
    }
}
