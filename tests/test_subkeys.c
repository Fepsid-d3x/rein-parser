#include "test_util.h"

TEST(subkeys__key_subkey_value_is_read_with_rein_get_subkey)
{
    loaded_t c = load("\n"
                      "[Animation]\n"
                      "animation[\"idle\"] = 0; 64; 4; 16; 16; true\n"
                      "animation[\"run\"]  = 0; 16; 6; 16; 16; true\n");

    ASSERT_STR("0; 64; 4; 16; 16; true",
               rein_get_subkey(c.cfg, "Animation", "animation", "idle", ""));
    ASSERT_STR("0; 16; 6; 16; 16; true",
               rein_get_subkey(c.cfg, "Animation", "animation", "run", ""));
}

TEST(subkeys__quotes_around_a_subkey_are_optional)
{
    loaded_t c = load("\n"
                      "[S]\n"
                      "a[\"quoted\"] = 1\n"
                      "a[bare] = 2\n");

    ASSERT_STR("1", rein_get_subkey(c.cfg, "S", "a", "quoted", ""));
    ASSERT_STR("2", rein_get_subkey(c.cfg, "S", "a", "bare", ""));
}

TEST(subkeys__a_quoted_and_an_unquoted_subkey_with_the_same_name_are_the_same_key)
{
    loaded_t c = load("[S]\na[\"x\"] = 1\na[x] = 2\n");

    ASSERT_STR("2", rein_get_subkey(c.cfg, "S", "a", "x", ""));
    int n = 0;
    char **names = rein_get_subkeys(c.cfg, "S", "a", &n);
    ASSERT_INT(1, n);
    rein_array_free(names);
}

TEST(subkeys__missing_subkeys_keys_and_sections_return_the_fallback)
{
    loaded_t c = load("[S]\na[x] = 1\n");

    ASSERT_STR("fb", rein_get_subkey(c.cfg, "S", "a", "nope", "fb"));
    ASSERT_STR("fb", rein_get_subkey(c.cfg, "S", "nope", "x", "fb"));
    ASSERT_STR("fb", rein_get_subkey(c.cfg, "Nope", "a", "x", "fb"));
    ASSERT_STR("fb", rein_get_subkey(c.cfg, "S", "a", NULL, "fb"));
    TEST_ASSERT(rein_get_subkey(c.cfg, "S", "a", "nope", NULL) == NULL);
}

TEST(subkeys__a_key_with_subkeys_keeps_no_value_of_its_own)
{
    loaded_t c = load("[S]\na[x] = 1\n");

    ASSERT_STR("<none>", rein_get(c.cfg, "S", "a", "<none>"));
    ASSERT_STR("1", rein_get(c.cfg, "S", "a[x]", "<none>"));
}

TEST(subkeys__multi_level_subkeys_key_a_b_c)
{
    loaded_t c = load("\n"
                      "[Stats]\n"
                      "hero[warrior][hp] = 120\n"
                      "hero[warrior][mp] = 10\n"
                      "hero[\"mage\"][\"hp\"] = 60\n"
                      "deep[a][b][c] = bottom\n");

    const char *warrior_hp[] = {"warrior", "hp"};
    const char *warrior_mp[] = {"warrior", "mp"};
    const char *mage_hp[] = {"mage", "hp"};
    const char *abc[] = {"a", "b", "c"};
    const char *missing[] = {"rogue", "hp"};

    ASSERT_STR("120", rein_get_subkey_multi(c.cfg, "Stats", "hero", warrior_hp, 2, "0"));
    ASSERT_STR("10", rein_get_subkey_multi(c.cfg, "Stats", "hero", warrior_mp, 2, "0"));
    ASSERT_STR("60", rein_get_subkey_multi(c.cfg, "Stats", "hero", mage_hp, 2, "0"));
    ASSERT_STR("bottom", rein_get_subkey_multi(c.cfg, "Stats", "deep", abc, 3, ""));
    ASSERT_STR("0", rein_get_subkey_multi(c.cfg, "Stats", "hero", missing, 2, "0"));
}

TEST(subkeys__rein_get_subkey_multi_with_a_single_level_equals_rein_get_subkey)
{
    loaded_t c = load("[S]\nk[a] = 5\n");

    const char *one[] = {"a"};
    ASSERT_STR("5", rein_get_subkey_multi(c.cfg, "S", "k", one, 1, ""));
    ASSERT_STR("5", rein_get_subkey(c.cfg, "S", "k", "a", ""));
}

TEST(subkeys__rein_get_subkey_multi_with_zero_levels_is_a_plain_lookup)
{
    loaded_t c = load("[S]\nplain = value\n");

    ASSERT_STR("value", rein_get_subkey_multi(c.cfg, "S", "plain", NULL, 0, "fb"));
    ASSERT_STR("value", rein_get_subkey_multi(c.cfg, "S", "plain", NULL, -3, "fb"));
}

TEST(subkeys__rein_get_subkeys_lists_first_level_subkeys_in_file_order)
{
    loaded_t c = load("\n"
                      "[Animation]\n"
                      "animation[\"idle\"] = 1\n"
                      "animation[\"run\"] = 2\n"
                      "animation[\"jump\"] = 3\n");

    int n = 0;
    char **names = rein_get_subkeys(c.cfg, "Animation", "animation", &n);

    TEST_ASSERT(names != NULL);
    ASSERT_INT(3, n);
    ASSERT_STRINGS(names, "idle", "run", "jump");
    TEST_ASSERT(names[3] == NULL);
    rein_array_free(names);
}

TEST(subkeys__rein_get_subkeys_reports_each_first_level_name_once)
{
    loaded_t c = load("\n"
                      "[Stats]\n"
                      "hero[warrior][hp] = 120\n"
                      "hero[warrior][mp] = 10\n"
                      "hero[mage][hp] = 60\n"
                      "hero[mage] = 1\n");

    int n = 0;
    char **names = rein_get_subkeys(c.cfg, "Stats", "hero", &n);

    TEST_ASSERT(names != NULL);
    ASSERT_INT(2, n);
    ASSERT_STRINGS(names, "warrior", "mage");
    rein_array_free(names);
}

TEST(subkeys__rein_get_subkeys_does_not_mix_keys_that_share_a_prefix)
{
    loaded_t c = load("[S]\na[x] = 1\nab[y] = 2\na_b[z] = 3\nplain = 4\n");

    int n = 0;
    char **names = rein_get_subkeys(c.cfg, "S", "a", &n);

    TEST_ASSERT(names != NULL);
    ASSERT_INT(1, n);
    ASSERT_STRINGS(names, "x");
    rein_array_free(names);
}

TEST(subkeys__rein_get_subkeys_returns_null_when_there_is_nothing_to_list)
{
    loaded_t c = load("[S]\nplain = 1\na[x] = 2\n");

    int n = 99;
    TEST_ASSERT(rein_get_subkeys(c.cfg, "S", "plain", &n) == NULL);
    ASSERT_INT(0, n);

    n = 99;
    TEST_ASSERT(rein_get_subkeys(c.cfg, "S", "missing", &n) == NULL);
    ASSERT_INT(0, n);

    n = 99;
    TEST_ASSERT(rein_get_subkeys(c.cfg, "Missing", "a", &n) == NULL);
    ASSERT_INT(0, n);

    char **names = rein_get_subkeys(c.cfg, "S", "a", NULL);
    TEST_ASSERT(names != NULL);
    rein_array_free(names);
}

TEST(subkeys__subkey_names_may_contain_spaces_and_punctuation)
{
    loaded_t c = load("[S]\nk[two words] = 1\nk[a-b.c] = 2\n");

    ASSERT_STR("1", rein_get_subkey(c.cfg, "S", "k", "two words", ""));
    ASSERT_STR("2", rein_get_subkey(c.cfg, "S", "k", "a-b.c", ""));
}

TEST(subkeys__subkey_values_support_quotes_comments_and_variables)
{
    loaded_t c = load("\n"
                      "@set BASE = \"assets\"\n"
                      "\n"
                      "[Paths]\n"
                      "tex[player] = \"${BASE}/player # v2.png\"   # trailing comment\n"
                      "tex[enemy] = ${BASE}/enemy.png\n");

    ASSERT_STR("assets/player # v2.png", rein_get_subkey(c.cfg, "Paths", "tex", "player", ""));
    ASSERT_STR("assets/enemy.png", rein_get_subkey(c.cfg, "Paths", "tex", "enemy", ""));
}

TEST(subkeys__subkeys_are_inherited_and_can_be_overridden_per_subkey)
{
    loaded_t c = load("\n"
                      "[Base]\n"
                      "sound[jump] = base_jump.wav\n"
                      "sound[land] = base_land.wav\n"
                      "\n"
                      "[Child : [Base]]\n"
                      "sound[jump] = child_jump.wav\n");

    ASSERT_STR("child_jump.wav", rein_get_subkey(c.cfg, "Child", "sound", "jump", ""));
    ASSERT_STR("base_land.wav", rein_get_subkey(c.cfg, "Child", "sound", "land", ""));
    ASSERT_STR("base_jump.wav", rein_get_subkey(c.cfg, "Base", "sound", "jump", ""));

    int n = 0;
    char **names = rein_get_subkeys(c.cfg, "Child", "sound", &n);
    ASSERT_INT(2, n);
    rein_array_free(names);
}

TEST(subkeys__a_very_long_subkey_is_looked_up_correctly)
{
    char sub[401];
    memset(sub, 'q', 400);
    sub[400] = '\0';
    loaded_t c = load(str_fmt("[S]\nk[%s] = found\n", sub));

    ASSERT_STR("found", rein_get_subkey(c.cfg, "S", "k", sub, ""));
    ASSERT_STR("fb", rein_get_subkey(c.cfg, "S", "k", str_fmt("%sx", sub), "fb"));
}

TEST(subkeys__many_subkeys_of_one_key)
{
    text_t text = {0};
    text_add(&text, "[S]\n");
    for (int i = 0; i < 500; ++i)
        text_add(&text, "k[%d] = v%d\n", i, i);
    loaded_t c = load(text.data);

    int n = 0;
    char **names = rein_get_subkeys(c.cfg, "S", "k", &n);
    ASSERT_INT(500, n);
    rein_array_free(names);
    ASSERT_STR("v321", rein_get_subkey(c.cfg, "S", "k", "321", ""));
}

void run_subkeys(void)
{
    SUITE_START();
    RUN(subkeys__key_subkey_value_is_read_with_rein_get_subkey);
    RUN(subkeys__quotes_around_a_subkey_are_optional);
    RUN(subkeys__a_quoted_and_an_unquoted_subkey_with_the_same_name_are_the_same_key);
    RUN(subkeys__missing_subkeys_keys_and_sections_return_the_fallback);
    RUN(subkeys__a_key_with_subkeys_keeps_no_value_of_its_own);
    RUN(subkeys__multi_level_subkeys_key_a_b_c);
    RUN(subkeys__rein_get_subkey_multi_with_a_single_level_equals_rein_get_subkey);
    RUN(subkeys__rein_get_subkey_multi_with_zero_levels_is_a_plain_lookup);
    RUN(subkeys__rein_get_subkeys_lists_first_level_subkeys_in_file_order);
    RUN(subkeys__rein_get_subkeys_reports_each_first_level_name_once);
    RUN(subkeys__rein_get_subkeys_does_not_mix_keys_that_share_a_prefix);
    RUN(subkeys__rein_get_subkeys_returns_null_when_there_is_nothing_to_list);
    RUN(subkeys__subkey_names_may_contain_spaces_and_punctuation);
    RUN(subkeys__subkey_values_support_quotes_comments_and_variables);
    RUN(subkeys__subkeys_are_inherited_and_can_be_overridden_per_subkey);
    RUN(subkeys__a_very_long_subkey_is_looked_up_correctly);
    RUN(subkeys__many_subkeys_of_one_key);
    SUITE_END();
}
