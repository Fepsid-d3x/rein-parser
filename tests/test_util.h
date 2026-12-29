#ifndef REIN_TEST_UTIL_H
#define REIN_TEST_UTIL_H

#include "../rein.h"
#include "clut.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#ifndef REIN_TEST_DIR
#define REIN_TEST_DIR "tests"
#endif

CLUT_HOOK_PROTOTYPE(cleanup, after_each);

#define SUITE_START()                                                                              \
    do                                                                                             \
    {                                                                                              \
        SUITE_BEGIN();                                                                             \
        USE_HOOK_AFTER_EACH(cleanup);                                                              \
    } while (0)

int test_selected(const char *name);
#define RUN(name)                                                                                  \
    do                                                                                             \
    {                                                                                              \
        if (test_selected(#name))                                                                  \
            RUN_TEST(name);                                                                        \
    } while (0)

void *tmp_alloc(size_t size);
char *str_fmt(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

typedef struct
{
    char *data;
    size_t len;
    size_t cap;
} text_t;

void text_add(text_t *t, const char *fmt, ...) __attribute__((format(printf, 2, 3)));

const char *fx_dir(void);
char *fx_path(const char *name);
char *fx_write(const char *name, const char *content);
void fx_subdir(const char *name);
char *fx_copy_in(const char *name, const char *src);
char *read_text(const char *path);

typedef struct
{
    rein_config_t *cfg;
    int ok;
} loaded_t;

loaded_t load_config(const char *text, int usage_async);
#define load(text) load_config((text), 0)

#define ASSERT_STR(expected, actual) TEST_ASSERT_EQUAL_STRING((expected), (actual))
#define ASSERT_INT(expected, actual) TEST_ASSERT_EQUAL_INT((expected), (actual))
#define ASSERT_CONTAINS(text, part) TEST_ASSERT(strstr((text), (part)) != NULL)
#define ASSERT_NOT_CONTAINS(text, part) TEST_ASSERT(strstr((text), (part)) == NULL)

#define ASSERT_STRINGS(arr, ...)                                                                   \
    do                                                                                             \
    {                                                                                              \
        const char *expected_[] = {__VA_ARGS__};                                                   \
        size_t count_ = sizeof(expected_) / sizeof(expected_[0]);                                  \
        TEST_ASSERT_NOT_NULL(arr);                                                                 \
        for (size_t i_ = 0; i_ < count_; ++i_)                                                     \
        {                                                                                          \
            TEST_ASSERT_NOT_NULL((arr)[i_]);                                                       \
            ASSERT_STR(expected_[i_], (arr)[i_]);                                                  \
        }                                                                                          \
        TEST_ASSERT_NULL((arr)[count_]);                                                           \
    } while (0)

#endif
