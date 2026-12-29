#include "test_util.h"

#include <ftw.h>
#include <stdarg.h>

static void **blocks;
static size_t block_count, block_cap;

static rein_config_t **configs;
static size_t config_count, config_cap;

static char *dir;

static void *checked(void *p)
{
    if (!p)
    {
        perror("rein tests");
        abort();
    }
    return p;
}

void *tmp_alloc(size_t size)
{
    if (block_count == block_cap)
    {
        block_cap = block_cap ? block_cap * 2 : 64;
        blocks = checked(realloc(blocks, block_cap * sizeof(*blocks)));
    }
    return blocks[block_count++] = checked(calloc(1, size ? size : 1));
}

char *str_fmt(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    int n = vsnprintf(NULL, 0, fmt, args);
    va_end(args);

    char *s = tmp_alloc((size_t)n + 1);
    va_start(args, fmt);
    vsnprintf(s, (size_t)n + 1, fmt, args);
    va_end(args);
    return s;
}

void text_add(text_t *t, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    int n = vsnprintf(NULL, 0, fmt, args);
    va_end(args);

    size_t need = t->len + (size_t)n + 1;
    if (need > t->cap)
    {
        size_t cap = t->cap ? t->cap : 1024;
        while (cap < need)
            cap *= 2;
        char *grown = tmp_alloc(cap);
        if (t->len)
            memcpy(grown, t->data, t->len);
        t->data = grown;
        t->cap = cap;
    }

    va_start(args, fmt);
    vsnprintf(t->data + t->len, (size_t)n + 1, fmt, args);
    va_end(args);
    t->len += (size_t)n;
}

const char *fx_dir(void)
{
    if (!dir)
    {
        char tpl[] = "/tmp/rein_test_XXXXXX";
        const char *made = checked(mkdtemp(tpl));
        dir = checked(strdup(made));
    }
    return dir;
}

char *fx_path(const char *name)
{
    return str_fmt("%s/%s", fx_dir(), name);
}

char *fx_write(const char *name, const char *content)
{
    char *p = fx_path(name);
    FILE *f = checked(fopen(p, "w"));
    fputs(content, f);
    fclose(f);
    return p;
}

void fx_subdir(const char *name)
{
    mkdir(fx_path(name), 0755);
}

char *read_text(const char *path)
{
    text_t t = {0};
    text_add(&t, "%s", "");
    char buf[512];
    FILE *f = fopen(path, "r");
    while (f && fgets(buf, sizeof(buf), f))
        text_add(&t, "%s", buf);
    if (f)
        fclose(f);
    return t.data;
}

char *fx_copy_in(const char *name, const char *src)
{
    return fx_write(name, read_text(src));
}

loaded_t load_config(const char *text, int usage_async)
{
    char *p = fx_write("main.rein", text);
    if (config_count == config_cap)
    {
        config_cap = config_cap ? config_cap * 2 : 4;
        configs = checked(realloc(configs, config_cap * sizeof(*configs)));
    }

    loaded_t l;
    l.cfg = checked(rein_alloc());
    configs[config_count++] = l.cfg;
    l.ok = rein_parse(l.cfg, p, usage_async) != 0;
    rein_wait(l.cfg);
    return l;
}

static int remove_entry(const char *path, const struct stat *st, int type, struct FTW *ftw)
{
    (void)st;
    (void)type;
    (void)ftw;
    return remove(path);
}

HOOK_AFTER_EACH(cleanup)
{
    while (config_count)
        rein_destroy(configs[--config_count]);
    free(configs);
    configs = NULL;
    config_cap = 0;

    if (dir)
        nftw(dir, remove_entry, 16, FTW_DEPTH | FTW_PHYS);
    free(dir);
    dir = NULL;

    while (block_count)
        free(blocks[--block_count]);
    free(blocks);
    blocks = NULL;
    block_cap = 0;
}
