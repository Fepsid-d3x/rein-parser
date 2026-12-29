#include "test_util.h"

#include <pthread.h>
#include <stdatomic.h>

static const char *big_config(int sections)
{
    text_t text = {0};
    text_add(&text, "@set PREFIX = item\n");
    for (int i = 0; i < sections; ++i)
        text_add(&text, "[S%d]\nname = ${PREFIX}%d\nvalue = %d\n", i, i, i);
    return text.data;
}

TEST(async_parsing_results__rein_wait_returns_1_after_a_successful_async_parse)
{
    const char *p = fx_write("a.rein", "[A]\nx = 1\n");

    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT(rein_parse(cfg, p, true));
    TEST_ASSERT(rein_wait(cfg) == 1);
    ASSERT_INT(1, rein_get_int(cfg, "A", "x", 0));
    rein_destroy(cfg);
}

TEST(
    async_parsing_results__rein_parse_only_reports_that_the_worker_started_rein_wait_reports_the_failure)
{
    rein_config_t *cfg = rein_alloc();

    TEST_ASSERT(rein_parse(cfg, "/nonexistent/async.rein", true) == 1);
    TEST_ASSERT(rein_wait(cfg) == 0);
    ASSERT_STR("fb", rein_get(cfg, "A", "x", "fb"));
    rein_destroy(cfg);
}

TEST(async_parsing_results__rein_wait_gives_the_same_answer_every_time)
{
    const char *good = fx_write("good.rein", "[A]\nx = 1\n");

    rein_config_t *cfg = rein_alloc();
    rein_parse(cfg, good, true);
    TEST_ASSERT(rein_wait(cfg) == 1);
    TEST_ASSERT(rein_wait(cfg) == 1);
    TEST_ASSERT(rein_wait(cfg) == 1);

    rein_parse(cfg, "/nonexistent/async.rein", true);
    TEST_ASSERT(rein_wait(cfg) == 0);
    TEST_ASSERT(rein_wait(cfg) == 0);
    rein_destroy(cfg);
}

TEST(async_parsing_results__a_failed_include_is_reported_by_rein_wait)
{
    const char *p = fx_write("main.rein", "[A]\nx = 1\n@include \"missing.rein\"\n");

    rein_config_t *cfg = rein_alloc();
    rein_parse(cfg, p, true);
    TEST_ASSERT(rein_wait(cfg) == 0);
    ASSERT_INT(1, rein_get_int(cfg, "A", "x", 0));
    rein_destroy(cfg);
}

TEST(async_parsing_results__rein_wait_on_a_synchronous_parse_returns_the_parse_result)
{
    const char *good = fx_write("good.rein", "[A]\nx = 1\n");

    rein_config_t *cfg = rein_alloc();
    rein_parse(cfg, good, false);
    TEST_ASSERT(rein_wait(cfg) == 1);

    rein_parse(cfg, "/nonexistent/sync.rein", false);
    TEST_ASSERT(rein_wait(cfg) == 0);
    rein_destroy(cfg);
}

TEST(
    async_parsing_features__includes_variables_inheritance_subkeys_and_raw_blocks_all_work_in_the_background)
{
    fx_write("inc.rein", "@set FROM_INC = included\n[Extra]\nv = ${FROM_INC}\n");
    const char *p = fx_write("main.rein",
                             "@include \"inc.rein\"\n"
                             "[Base]\nhealth = 100\nsound[jump] = jump.wav\n"
                             "[Player : [Base]]\nname = \"Hero\"\n"
                             "raw = \"R(a\\nb)R\"\n");

    rein_config_t *cfg = rein_alloc();
    rein_parse(cfg, p, true);
    TEST_ASSERT(rein_wait(cfg) == 1);

    ASSERT_STR("included", rein_get(cfg, "Extra", "v", ""));
    ASSERT_INT(100, rein_get_int(cfg, "Player", "health", 0));
    ASSERT_STR("jump.wav", rein_get_subkey(cfg, "Player", "sound", "jump", ""));
    ASSERT_STR("Hero", rein_get(cfg, "Player", "name", ""));
    ASSERT_STR("a\\nb", rein_get(cfg, "Player", "raw", ""));
    rein_destroy(cfg);
}

TEST(async_parsing_features__a_large_file_parsed_in_the_background_matches_a_synchronous_parse)
{
    const char *p = fx_write("big.rein", big_config(3000));

    rein_config_t *sync_cfg = rein_alloc();
    rein_config_t *async_cfg = rein_alloc();
    TEST_ASSERT(rein_parse(sync_cfg, p, false));
    TEST_ASSERT(rein_parse(async_cfg, p, true));
    TEST_ASSERT(rein_wait(async_cfg) == 1);

    for (int i = 0; i < 3000; i += 97)
    {
        const char *sec = str_fmt("S%d", i);
        ASSERT_STR(rein_get(sync_cfg, sec, "name", "!"), rein_get(async_cfg, sec, "name", "?"));
        ASSERT_INT(i, rein_get_int(async_cfg, sec, "value", -1));
    }
    rein_destroy(sync_cfg);
    rein_destroy(async_cfg);
}

TEST(async_parsing_features__the_calling_thread_can_do_other_work_while_the_parse_runs)
{
    const char *p = fx_write("big.rein", big_config(2000));

    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT(rein_parse(cfg, p, true));

    long checksum = 0;
    for (int i = 0; i < 100000; ++i)
        checksum += i % 7;

    TEST_ASSERT(rein_wait(cfg) == 1);
    TEST_ASSERT(checksum > 0);
    ASSERT_INT(1999, rein_get_int(cfg, "S1999", "value", -1));
    rein_destroy(cfg);
}

TEST(async_parsing_lifetime__rein_destroy_waits_for_a_parse_that_is_still_running)
{
    const char *p = fx_write("big.rein", big_config(4000));

    for (int round = 0; round < 5; ++round)
    {
        rein_config_t *cfg = rein_alloc();
        TEST_ASSERT(rein_parse(cfg, p, true));
        rein_destroy(cfg);
    }
}

TEST(async_parsing_lifetime__rein_free_waits_for_a_running_parse_and_leaves_an_empty_config)
{
    const char *p = fx_write("big.rein", big_config(2000));

    rein_config_t cfg = {0};
    TEST_ASSERT(rein_parse(&cfg, p, true));
    rein_free(&cfg);

    ASSERT_STR("gone", rein_get(&cfg, "S0", "name", "gone"));
    rein_free(&cfg);
}

TEST(async_parsing_lifetime__parsing_again_replaces_the_previous_contents_even_after_an_async_parse)
{
    const char *first = fx_write("first.rein", big_config(1500));
    const char *second = fx_write("second.rein", "[Only]\nx = 2\n");

    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT(rein_parse(cfg, first, true));
    TEST_ASSERT(rein_parse(cfg, second, false));

    ASSERT_INT(2, rein_get_int(cfg, "Only", "x", 0));
    ASSERT_INT(-1, rein_get_int(cfg, "S0", "value", -1));
    rein_destroy(cfg);
}

TEST(
    async_parsing_lifetime__an_async_parse_can_be_followed_by_another_async_parse_of_the_same_config)
{
    const char *a = fx_write("a.rein", "[A]\nx = 1\n");
    const char *b = fx_write("b.rein", "[B]\ny = 2\n");

    rein_config_t *cfg = rein_alloc();
    rein_parse(cfg, a, true);
    rein_wait(cfg);
    rein_parse(cfg, b, true);
    TEST_ASSERT(rein_wait(cfg) == 1);

    ASSERT_INT(2, rein_get_int(cfg, "B", "y", 0));
    ASSERT_INT(-1, rein_get_int(cfg, "A", "x", -1));
    rein_destroy(cfg);
}

typedef struct
{
    rein_config_t *cfg;
    atomic_int bad;
} reader_t;

static void *read_many(void *arg)
{
    reader_t *r = arg;
    const char *lv[] = {"a", "b"};
    for (int i = 0; i < 2000; ++i)
    {
        int id = i % 500;
        char sec[16];
        snprintf(sec, sizeof(sec), "S%d", id);
        if (rein_get_int(r->cfg, sec, "value", -1) != id)
            atomic_fetch_add(&r->bad, 1);
        if (strcmp(rein_get_subkey_multi(r->cfg, "T", "k", lv, 2, ""), "deep") != 0)
            atomic_fetch_add(&r->bad, 1);
        int out[4];
        if (rein_get_int_array(r->cfg, "T", "list", ';', out, 4) != 3)
            atomic_fetch_add(&r->bad, 1);
    }
    return NULL;
}

TEST(async_parsing_threads__several_configs_parsed_in_the_background_at_the_same_time)
{
    rein_config_t *cfgs[8];
    const char *paths[8];
    for (int i = 0; i < 8; ++i)
        paths[i] =
            fx_write(str_fmt("c%d.rein", i), str_fmt("[A]\nid = %d\n%s", i, big_config(300)));

    for (int i = 0; i < 8; ++i)
    {
        cfgs[i] = rein_alloc();
        TEST_ASSERT(rein_parse(cfgs[i], paths[i], true));
    }
    for (int i = 0; i < 8; ++i)
    {
        ASSERT_INT(1, rein_wait(cfgs[i]));
        ASSERT_INT(i, rein_get_int(cfgs[i], "A", "id", -1));
        ASSERT_INT(299, rein_get_int(cfgs[i], "S299", "value", -1));
        rein_destroy(cfgs[i]);
    }
}

TEST(async_parsing_threads__a_finished_config_can_be_read_from_many_threads_at_once)
{
    const char *p = fx_write("shared.rein",
                             str_fmt("%s[T]\nlist = 1; 2; 3\nk[a][b] = deep\n", big_config(500)));

    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT(rein_parse(cfg, p, true));
    TEST_ASSERT(rein_wait(cfg) == 1);

    reader_t reader = {.cfg = cfg};
    atomic_init(&reader.bad, 0);
    pthread_t threads[6];
    int started = 0;
    while (started < 6 && pthread_create(&threads[started], NULL, read_many, &reader) == 0)
        ++started;
    for (int t = 0; t < started; ++t)
        pthread_join(threads[t], NULL);

    ASSERT_INT(6, started);
    ASSERT_INT(0, atomic_load(&reader.bad));
    rein_destroy(cfg);
}

void run_async_extra(void)
{
    SUITE_START();
    RUN(async_parsing_results__rein_wait_returns_1_after_a_successful_async_parse);
    RUN(async_parsing_results__rein_parse_only_reports_that_the_worker_started_rein_wait_reports_the_failure);
    RUN(async_parsing_results__rein_wait_gives_the_same_answer_every_time);
    RUN(async_parsing_results__a_failed_include_is_reported_by_rein_wait);
    RUN(async_parsing_results__rein_wait_on_a_synchronous_parse_returns_the_parse_result);
    SUITE_END();
    SUITE_START();
    RUN(async_parsing_features__includes_variables_inheritance_subkeys_and_raw_blocks_all_work_in_the_background);
    RUN(async_parsing_features__a_large_file_parsed_in_the_background_matches_a_synchronous_parse);
    RUN(async_parsing_features__the_calling_thread_can_do_other_work_while_the_parse_runs);
    SUITE_END();
    SUITE_START();
    RUN(async_parsing_lifetime__rein_destroy_waits_for_a_parse_that_is_still_running);
    RUN(async_parsing_lifetime__rein_free_waits_for_a_running_parse_and_leaves_an_empty_config);
    RUN(async_parsing_lifetime__parsing_again_replaces_the_previous_contents_even_after_an_async_parse);
    RUN(async_parsing_lifetime__an_async_parse_can_be_followed_by_another_async_parse_of_the_same_config);
    SUITE_END();
    SUITE_START();
    RUN(async_parsing_threads__several_configs_parsed_in_the_background_at_the_same_time);
    RUN(async_parsing_threads__a_finished_config_can_be_read_from_many_threads_at_once);
    SUITE_END();
}
