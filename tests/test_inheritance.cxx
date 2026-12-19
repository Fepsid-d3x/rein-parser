#include "doctest.h"
#include "test_util.h"

TEST_SUITE("section inheritance")
{
    TEST_CASE("basic inheritance")
    {
        loaded_config c(R"(
            [Character]
            health = 100
            speed = 5.0

            [Player : [Character]]
            name = Hero
            speed = 8.5

            [Enemy : [Character]]
            name = Goblin
            health = 40
        )");

        auto *cfg = c.cfg;

        CHECK(rein_get_int(cfg, "Player", "health", 0) == 100);   // inherited  //
        CHECK(rein_get_float(cfg, "Player", "speed", 0) == 8.5f); // overridden //
        CHECK(rein_get_int(cfg, "Enemy", "health", 0) == 40);     // overridden //
        CHECK(rein_get_float(cfg, "Enemy", "speed", 0) == 5.0f);  // inherited  //
        CHECK(c.str("Player", "name") == "Hero");
    }

    TEST_CASE("parent declared after child")
    {
        loaded_config c(R"(
            [Child : [Base]]
            own = 1

            [Base]
            shared = 2
        )");

        CHECK(rein_get_int(c.cfg, "Child", "shared", 0) == 2);
        CHECK(rein_get_int(c.cfg, "Child", "own", 0) == 1);
    }

    TEST_CASE("unknown parent is ignored")
    {
        loaded_config c("[Child : [Ghost]]\nown = 1\n");

        CHECK(c.ok);
        CHECK(rein_get_int(c.cfg, "Child", "own", 0) == 1);
    }
}
