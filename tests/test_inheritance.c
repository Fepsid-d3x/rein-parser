#include "test_util.h"

TEST(section_inheritance__basic_inheritance)
{
    loaded_t c = load("\n"
                      "[Character]\n"
                      "health = 100\n"
                      "speed = 5.0\n"
                      "\n"
                      "[Player : [Character]]\n"
                      "name = Hero\n"
                      "speed = 8.5\n"
                      "\n"
                      "[Enemy : [Character]]\n"
                      "name = Goblin\n"
                      "health = 40\n");

    rein_config_t *cfg = c.cfg;

    ASSERT_INT(100, rein_get_int(cfg, "Player", "health", 0));      // inherited  //
    TEST_ASSERT(rein_get_float(cfg, "Player", "speed", 0) == 8.5f); // overridden //
    ASSERT_INT(40, rein_get_int(cfg, "Enemy", "health", 0));        // overridden //
    TEST_ASSERT(rein_get_float(cfg, "Enemy", "speed", 0) == 5.0f);  // inherited  //
    ASSERT_STR("Hero", rein_get(c.cfg, "Player", "name", ""));
}

TEST(section_inheritance__parent_declared_after_child)
{
    loaded_t c = load("\n"
                      "[Child : [Base]]\n"
                      "own = 1\n"
                      "\n"
                      "[Base]\n"
                      "shared = 2\n");

    ASSERT_INT(2, rein_get_int(c.cfg, "Child", "shared", 0));
    ASSERT_INT(1, rein_get_int(c.cfg, "Child", "own", 0));
}

TEST(section_inheritance__unknown_parent_is_ignored)
{
    loaded_t c = load("[Child : [Ghost]]\nown = 1\n");

    TEST_ASSERT(c.ok);
    ASSERT_INT(1, rein_get_int(c.cfg, "Child", "own", 0));
}

void run_inheritance(void)
{
    SUITE_START();
    RUN(section_inheritance__basic_inheritance);
    RUN(section_inheritance__parent_declared_after_child);
    RUN(section_inheritance__unknown_parent_is_ignored);
    SUITE_END();
}
