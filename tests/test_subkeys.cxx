#include "doctest.h"
#include "test_util.h"

#include <vector>

static std::vector<std::string> names_of(char **arr)
{
    std::vector<std::string> v;
    for (int i = 0; arr && arr[i]; ++i)
        v.push_back(arr[i]);
    return v;
}

using strings = std::vector<std::string>;

TEST_SUITE("subkeys")
{
    TEST_CASE("key[subkey] = value is read with rein_get_subkey")
    {
        loaded_config c(R"REIN(
            [Animation]
            animation["idle"] = 0; 64; 4; 16; 16; true
            animation["run"]  = 0; 16; 6; 16; 16; true
        )REIN");

        CHECK(std::string(rein_get_subkey(c.cfg, "Animation", "animation", "idle", "")) ==
              "0; 64; 4; 16; 16; true");
        CHECK(std::string(rein_get_subkey(c.cfg, "Animation", "animation", "run", "")) ==
              "0; 16; 6; 16; 16; true");
    }

    TEST_CASE("quotes around a subkey are optional")
    {
        loaded_config c(R"REIN(
            [S]
            a["quoted"] = 1
            a[bare] = 2
        )REIN");

        CHECK(std::string(rein_get_subkey(c.cfg, "S", "a", "quoted", "")) == "1");
        CHECK(std::string(rein_get_subkey(c.cfg, "S", "a", "bare", "")) == "2");
    }

    TEST_CASE("a quoted and an unquoted subkey with the same name are the same key")
    {
        loaded_config c("[S]\na[\"x\"] = 1\na[x] = 2\n");

        CHECK(std::string(rein_get_subkey(c.cfg, "S", "a", "x", "")) == "2");
        int n = 0;
        char **names = rein_get_subkeys(c.cfg, "S", "a", &n);
        CHECK(n == 1);
        rein_array_free(names);
    }

    TEST_CASE("missing subkeys, keys and sections return the fallback")
    {
        loaded_config c("[S]\na[x] = 1\n");

        CHECK(std::string(rein_get_subkey(c.cfg, "S", "a", "nope", "fb")) == "fb");
        CHECK(std::string(rein_get_subkey(c.cfg, "S", "nope", "x", "fb")) == "fb");
        CHECK(std::string(rein_get_subkey(c.cfg, "Nope", "a", "x", "fb")) == "fb");
        CHECK(std::string(rein_get_subkey(c.cfg, "S", "a", nullptr, "fb")) == "fb");
        CHECK(rein_get_subkey(c.cfg, "S", "a", "nope", nullptr) == nullptr);
    }

    TEST_CASE("a key with subkeys keeps no value of its own")
    {
        loaded_config c("[S]\na[x] = 1\n");

        CHECK(c.str("S", "a", "<none>") == "<none>");
        CHECK(c.str("S", "a[x]", "<none>") == "1");
    }

    TEST_CASE("multi-level subkeys: key[a][b][c]")
    {
        loaded_config c(R"REIN(
            [Stats]
            hero[warrior][hp] = 120
            hero[warrior][mp] = 10
            hero["mage"]["hp"] = 60
            deep[a][b][c] = bottom
        )REIN");

        const char *warrior_hp[] = {"warrior", "hp"};
        const char *warrior_mp[] = {"warrior", "mp"};
        const char *mage_hp[] = {"mage", "hp"};
        const char *abc[] = {"a", "b", "c"};
        const char *missing[] = {"rogue", "hp"};

        CHECK(std::string(rein_get_subkey_multi(c.cfg, "Stats", "hero", warrior_hp, 2, "0")) ==
              "120");
        CHECK(std::string(rein_get_subkey_multi(c.cfg, "Stats", "hero", warrior_mp, 2, "0")) ==
              "10");
        CHECK(std::string(rein_get_subkey_multi(c.cfg, "Stats", "hero", mage_hp, 2, "0")) == "60");
        CHECK(std::string(rein_get_subkey_multi(c.cfg, "Stats", "deep", abc, 3, "")) == "bottom");
        CHECK(std::string(rein_get_subkey_multi(c.cfg, "Stats", "hero", missing, 2, "0")) == "0");
    }

    TEST_CASE("rein_get_subkey_multi with a single level equals rein_get_subkey")
    {
        loaded_config c("[S]\nk[a] = 5\n");

        const char *one[] = {"a"};
        CHECK(std::string(rein_get_subkey_multi(c.cfg, "S", "k", one, 1, "")) == "5");
        CHECK(std::string(rein_get_subkey(c.cfg, "S", "k", "a", "")) == "5");
    }

    TEST_CASE("rein_get_subkey_multi with zero levels is a plain lookup")
    {
        loaded_config c("[S]\nplain = value\n");

        CHECK(std::string(rein_get_subkey_multi(c.cfg, "S", "plain", nullptr, 0, "fb")) == "value");
        CHECK(std::string(rein_get_subkey_multi(c.cfg, "S", "plain", nullptr, -3, "fb")) ==
              "value");
    }

    TEST_CASE("rein_get_subkeys lists first-level subkeys in file order")
    {
        loaded_config c(R"REIN(
            [Animation]
            animation["idle"] = 1
            animation["run"] = 2
            animation["jump"] = 3
        )REIN");

        int n = 0;
        char **names = rein_get_subkeys(c.cfg, "Animation", "animation", &n);

        REQUIRE(names != nullptr);
        CHECK(n == 3);
        CHECK(names_of(names) == strings{"idle", "run", "jump"});
        CHECK(names[3] == nullptr);
        rein_array_free(names);
    }

    TEST_CASE("rein_get_subkeys reports each first-level name once")
    {
        loaded_config c(R"REIN(
            [Stats]
            hero[warrior][hp] = 120
            hero[warrior][mp] = 10
            hero[mage][hp] = 60
            hero[mage] = 1
        )REIN");

        int n = 0;
        char **names = rein_get_subkeys(c.cfg, "Stats", "hero", &n);

        REQUIRE(names != nullptr);
        CHECK(n == 2);
        CHECK(names_of(names) == strings{"warrior", "mage"});
        rein_array_free(names);
    }

    TEST_CASE("rein_get_subkeys does not mix keys that share a prefix")
    {
        loaded_config c("[S]\na[x] = 1\nab[y] = 2\na_b[z] = 3\nplain = 4\n");

        int n = 0;
        char **names = rein_get_subkeys(c.cfg, "S", "a", &n);

        REQUIRE(names != nullptr);
        CHECK(n == 1);
        CHECK(names_of(names) == strings{"x"});
        rein_array_free(names);
    }

    TEST_CASE("rein_get_subkeys returns NULL when there is nothing to list")
    {
        loaded_config c("[S]\nplain = 1\na[x] = 2\n");

        int n = 99;
        CHECK(rein_get_subkeys(c.cfg, "S", "plain", &n) == nullptr);
        CHECK(n == 0);

        n = 99;
        CHECK(rein_get_subkeys(c.cfg, "S", "missing", &n) == nullptr);
        CHECK(n == 0);

        n = 99;
        CHECK(rein_get_subkeys(c.cfg, "Missing", "a", &n) == nullptr);
        CHECK(n == 0);

        char **names = rein_get_subkeys(c.cfg, "S", "a", nullptr);
        REQUIRE(names != nullptr);
        rein_array_free(names);
    }

    TEST_CASE("subkey names may contain spaces and punctuation")
    {
        loaded_config c("[S]\nk[two words] = 1\nk[a-b.c] = 2\n");

        CHECK(std::string(rein_get_subkey(c.cfg, "S", "k", "two words", "")) == "1");
        CHECK(std::string(rein_get_subkey(c.cfg, "S", "k", "a-b.c", "")) == "2");
    }

    TEST_CASE("subkey values support quotes, comments and variables")
    {
        loaded_config c(R"REIN(
            @set BASE = "assets"

            [Paths]
            tex[player] = "${BASE}/player # v2.png"   # trailing comment
            tex[enemy] = ${BASE}/enemy.png
        )REIN");

        CHECK(std::string(rein_get_subkey(c.cfg, "Paths", "tex", "player", "")) ==
              "assets/player # v2.png");
        CHECK(std::string(rein_get_subkey(c.cfg, "Paths", "tex", "enemy", "")) ==
              "assets/enemy.png");
    }

    TEST_CASE("subkeys are inherited and can be overridden per subkey")
    {
        loaded_config c(R"REIN(
            [Base]
            sound[jump] = base_jump.wav
            sound[land] = base_land.wav

            [Child : [Base]]
            sound[jump] = child_jump.wav
        )REIN");

        CHECK(std::string(rein_get_subkey(c.cfg, "Child", "sound", "jump", "")) ==
              "child_jump.wav");
        CHECK(std::string(rein_get_subkey(c.cfg, "Child", "sound", "land", "")) == "base_land.wav");
        CHECK(std::string(rein_get_subkey(c.cfg, "Base", "sound", "jump", "")) == "base_jump.wav");

        int n = 0;
        char **names = rein_get_subkeys(c.cfg, "Child", "sound", &n);
        CHECK(n == 2);
        rein_array_free(names);
    }

    TEST_CASE("a very long subkey is looked up correctly")
    {
        std::string sub(400, 'q');
        loaded_config c("[S]\nk[" + sub + "] = found\n");

        CHECK(std::string(rein_get_subkey(c.cfg, "S", "k", sub.c_str(), "")) == "found");
        CHECK(std::string(rein_get_subkey(c.cfg, "S", "k", (sub + "x").c_str(), "fb")) == "fb");
    }

    TEST_CASE("many subkeys of one key")
    {
        std::string text = "[S]\n";
        for (int i = 0; i < 500; ++i)
            text += "k[" + std::to_string(i) + "] = v" + std::to_string(i) + "\n";
        loaded_config c(text);

        int n = 0;
        char **names = rein_get_subkeys(c.cfg, "S", "k", &n);
        CHECK(n == 500);
        rein_array_free(names);
        CHECK(std::string(rein_get_subkey(c.cfg, "S", "k", "321", "")) == "v321");
    }
}
