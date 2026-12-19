#include "doctest.h"
#include "test_util.h"

#include <atomic>
#include <thread>
#include <vector>

static std::string big_config(int sections)
{
    std::string text = "@set PREFIX = item\n";
    for (int i = 0; i < sections; ++i)
        text += "[S" + std::to_string(i) + "]\nname = ${PREFIX}" + std::to_string(i) +
                "\nvalue = " + std::to_string(i) + "\n";
    return text;
}

TEST_SUITE("async parsing: results")
{
    TEST_CASE("rein_wait returns 1 after a successful async parse")
    {
        rein_fixture fx;
        std::string p = fx.write("a.rein", "[A]\nx = 1\n");

        rein_config_t *cfg = rein_alloc();
        CHECK(rein_parse(cfg, p.c_str(), true));
        CHECK(rein_wait(cfg) == 1);
        CHECK(rein_get_int(cfg, "A", "x", 0) == 1);
        rein_destroy(cfg);
    }

    TEST_CASE("rein_parse only reports that the worker started, rein_wait reports the failure")
    {
        rein_config_t *cfg = rein_alloc();

        CHECK(rein_parse(cfg, "/nonexistent/async.rein", true) == 1);
        CHECK(rein_wait(cfg) == 0);
        CHECK(std::string(rein_get(cfg, "A", "x", "fb")) == "fb");
        rein_destroy(cfg);
    }

    TEST_CASE("rein_wait gives the same answer every time")
    {
        rein_fixture fx;
        std::string good = fx.write("good.rein", "[A]\nx = 1\n");

        rein_config_t *cfg = rein_alloc();
        rein_parse(cfg, good.c_str(), true);
        CHECK(rein_wait(cfg) == 1);
        CHECK(rein_wait(cfg) == 1);
        CHECK(rein_wait(cfg) == 1);

        rein_parse(cfg, "/nonexistent/async.rein", true);
        CHECK(rein_wait(cfg) == 0);
        CHECK(rein_wait(cfg) == 0);
        rein_destroy(cfg);
    }

    TEST_CASE("a failed include is reported by rein_wait")
    {
        rein_fixture fx;
        std::string p = fx.write("main.rein", "[A]\nx = 1\n@include \"missing.rein\"\n");

        rein_config_t *cfg = rein_alloc();
        rein_parse(cfg, p.c_str(), true);
        CHECK(rein_wait(cfg) == 0);
        CHECK(rein_get_int(cfg, "A", "x", 0) == 1);
        rein_destroy(cfg);
    }

    TEST_CASE("rein_wait on a synchronous parse returns the parse result")
    {
        rein_fixture fx;
        std::string good = fx.write("good.rein", "[A]\nx = 1\n");

        rein_config_t *cfg = rein_alloc();
        rein_parse(cfg, good.c_str(), false);
        CHECK(rein_wait(cfg) == 1);

        rein_parse(cfg, "/nonexistent/sync.rein", false);
        CHECK(rein_wait(cfg) == 0);
        rein_destroy(cfg);
    }
}

TEST_SUITE("async parsing: features")
{
    TEST_CASE("includes, variables, inheritance, subkeys and raw blocks all work in the background")
    {
        rein_fixture fx;
        fx.write("inc.rein", "@set FROM_INC = included\n[Extra]\nv = ${FROM_INC}\n");
        std::string p = fx.write("main.rein",
                                 "@include \"inc.rein\"\n"
                                 "[Base]\nhealth = 100\nsound[jump] = jump.wav\n"
                                 "[Player : [Base]]\nname = \"Hero\"\n"
                                 "raw = \"R(a\\nb)R\"\n");

        rein_config_t *cfg = rein_alloc();
        rein_parse(cfg, p.c_str(), true);
        CHECK(rein_wait(cfg) == 1);

        CHECK(std::string(rein_get(cfg, "Extra", "v", "")) == "included");
        CHECK(rein_get_int(cfg, "Player", "health", 0) == 100);
        CHECK(std::string(rein_get_subkey(cfg, "Player", "sound", "jump", "")) == "jump.wav");
        CHECK(std::string(rein_get(cfg, "Player", "name", "")) == "Hero");
        CHECK(std::string(rein_get(cfg, "Player", "raw", "")) == "a\\nb");
        rein_destroy(cfg);
    }

    TEST_CASE("a large file parsed in the background matches a synchronous parse")
    {
        rein_fixture fx;
        std::string p = fx.write("big.rein", big_config(3000));

        rein_config_t *sync_cfg = rein_alloc();
        rein_config_t *async_cfg = rein_alloc();
        CHECK(rein_parse(sync_cfg, p.c_str(), false));
        CHECK(rein_parse(async_cfg, p.c_str(), true));
        CHECK(rein_wait(async_cfg) == 1);

        for (int i = 0; i < 3000; i += 97)
        {
            std::string sec = "S" + std::to_string(i);
            CHECK(std::string(rein_get(async_cfg, sec.c_str(), "name", "?")) ==
                  std::string(rein_get(sync_cfg, sec.c_str(), "name", "!")));
            CHECK(rein_get_int(async_cfg, sec.c_str(), "value", -1) == i);
        }
        rein_destroy(sync_cfg);
        rein_destroy(async_cfg);
    }

    TEST_CASE("the calling thread can do other work while the parse runs")
    {
        rein_fixture fx;
        std::string p = fx.write("big.rein", big_config(2000));

        rein_config_t *cfg = rein_alloc();
        REQUIRE(rein_parse(cfg, p.c_str(), true));

        long checksum = 0;
        for (int i = 0; i < 100000; ++i)
            checksum += i % 7;

        CHECK(rein_wait(cfg) == 1);
        CHECK(checksum > 0);
        CHECK(rein_get_int(cfg, "S1999", "value", -1) == 1999);
        rein_destroy(cfg);
    }
}

TEST_SUITE("async parsing: lifetime")
{
    TEST_CASE("rein_destroy waits for a parse that is still running")
    {
        rein_fixture fx;
        std::string p = fx.write("big.rein", big_config(4000));

        for (int round = 0; round < 5; ++round)
        {
            rein_config_t *cfg = rein_alloc();
            REQUIRE(rein_parse(cfg, p.c_str(), true));
            rein_destroy(cfg);
        }
    }

    TEST_CASE("rein_free waits for a running parse and leaves an empty config")
    {
        rein_fixture fx;
        std::string p = fx.write("big.rein", big_config(2000));

        rein_config_t cfg = {};
        REQUIRE(rein_parse(&cfg, p.c_str(), true));
        rein_free(&cfg);

        CHECK(std::string(rein_get(&cfg, "S0", "name", "gone")) == "gone");
        rein_free(&cfg);
    }

    TEST_CASE("parsing again replaces the previous contents, even after an async parse")
    {
        rein_fixture fx;
        std::string first = fx.write("first.rein", big_config(1500));
        std::string second = fx.write("second.rein", "[Only]\nx = 2\n");

        rein_config_t *cfg = rein_alloc();
        REQUIRE(rein_parse(cfg, first.c_str(), true));
        REQUIRE(rein_parse(cfg, second.c_str(), false));

        CHECK(rein_get_int(cfg, "Only", "x", 0) == 2);
        CHECK(rein_get_int(cfg, "S0", "value", -1) == -1);
        rein_destroy(cfg);
    }

    TEST_CASE("an async parse can be followed by another async parse of the same config")
    {
        rein_fixture fx;
        std::string a = fx.write("a.rein", "[A]\nx = 1\n");
        std::string b = fx.write("b.rein", "[B]\ny = 2\n");

        rein_config_t *cfg = rein_alloc();
        rein_parse(cfg, a.c_str(), true);
        rein_wait(cfg);
        rein_parse(cfg, b.c_str(), true);
        CHECK(rein_wait(cfg) == 1);

        CHECK(rein_get_int(cfg, "B", "y", 0) == 2);
        CHECK(rein_get_int(cfg, "A", "x", -1) == -1);
        rein_destroy(cfg);
    }
}

TEST_SUITE("async parsing: threads")
{
    TEST_CASE("several configs parsed in the background at the same time")
    {
        rein_fixture fx;
        std::vector<rein_config_t *> cfgs;
        std::vector<std::string> paths;
        for (int i = 0; i < 8; ++i)
            paths.push_back(fx.write("c" + std::to_string(i) + ".rein",
                                     "[A]\nid = " + std::to_string(i) + "\n" + big_config(300)));

        for (int i = 0; i < 8; ++i)
        {
            cfgs.push_back(rein_alloc());
            REQUIRE(rein_parse(cfgs[i], paths[i].c_str(), true));
        }
        for (int i = 0; i < 8; ++i)
        {
            CHECK(rein_wait(cfgs[i]) == 1);
            CHECK(rein_get_int(cfgs[i], "A", "id", -1) == i);
            CHECK(rein_get_int(cfgs[i], "S299", "value", -1) == 299);
            rein_destroy(cfgs[i]);
        }
    }

    TEST_CASE("a finished config can be read from many threads at once")
    {
        rein_fixture fx;
        std::string p =
            fx.write("shared.rein", big_config(500) + "[T]\nlist = 1; 2; 3\nk[a][b] = deep\n");

        rein_config_t *cfg = rein_alloc();
        REQUIRE(rein_parse(cfg, p.c_str(), true));
        REQUIRE(rein_wait(cfg) == 1);

        std::atomic<int> bad{0};
        std::vector<std::thread> threads;
        for (int t = 0; t < 6; ++t)
            threads.emplace_back(
                [&]
                {
                    const char *lv[] = {"a", "b"};
                    for (int i = 0; i < 2000; ++i)
                    {
                        int id = i % 500;
                        std::string sec = "S" + std::to_string(id);
                        if (rein_get_int(cfg, sec.c_str(), "value", -1) != id)
                            ++bad;
                        if (std::string(rein_get_subkey_multi(cfg, "T", "k", lv, 2, "")) != "deep")
                            ++bad;
                        int out[4];
                        if (rein_get_int_array(cfg, "T", "list", ';', out, 4) != 3)
                            ++bad;
                    }
                });
        for (auto &th : threads)
            th.join();

        CHECK(bad.load() == 0);
        rein_destroy(cfg);
    }
}
