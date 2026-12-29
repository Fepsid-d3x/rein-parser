////////////////////////////////
// BSD 2-Clause License       //
//                            //
// Copyright (c) 2026, Fepsid //
////////////////////////////////////////////////////////////////////////////////////////
// rein.h - single-header REIN (RabbitEngineINI) config parser (C11)                  //
//                                                                                    //
// memory model:                                                                      //
//   everything is heap-allocated and grows on demand: there are no fixed key/value   //
//   buffers and no section/key count limits. All parsed strings live in one arena    //
//   owned by the config, so pointers returned by rein_get*() stay valid until        //
//   rein_free() / rein_destroy().                                                    //
//                                                                                    //
// async:                                                                             //
//   pass usage_async=true to rein_parse(); call rein_wait(cfg) before using data     //
///////////////////////////////////////////////////////////////////////////////////////////////
// usage:                                                                                    //
// #define REIN_IMPLEMENTATION                                                               //
// #include "rein.h"                                                                         //
//                                                                                           //
// void hc_load_physics(const char* path)                                                    //
// {                                                                                         //
//     rein_config_t* cfg = rein_alloc();                                                    //
//     if (!cfg)                                                                             //
//     {                                                                                     //
//         printf("out of memory parsing: (%s)", path);                                      //
//         return;                                                                           //
//     }                                                                                     //
//                                                                                           //
//     if (!rein_parse(cfg, path, false))                                                    //
//     {                                                                                     //
//         printf("failed to parse: (%s)", path);                                            //
//         rein_destroy(cfg);                                                                //
//         return;                                                                           //
//     }                                                                                     //
//                                                                                           //
//     rein_wait(cfg); // no-op for sync parses, required for usage_async=true //            //
//                                                                                           //
//     float damp_lin = rein_get_float(cfg, "physics", "linear_damping",  g_damping.linear); //
//     float damp_ang = rein_get_float(cfg, "physics", "angular_damping", g_damping.angular);//
//     physics_world_set_damping(damp_lin, damp_ang);                                        //
//                                                                                           //
//     int n = 0;                                                                            //
//     char **layers = rein_get_array(cfg, "physics", "layers", ',', &n);                    //
//     for (int i = 0; i < n; ++i) add_layer(layers[i]);                                     //
//     rein_array_free(layers);                                                              //
//                                                                                           //
//     rein_destroy(cfg);                                                                    //
// }                                                                                         //
//                                                                                           //
// A config on the stack must be zero-initialised:  rein_config_t cfg = {0};                 //
// (same for rein_document_t) and released with rein_free() / rein_doc_clear().              //
////////////////////////////////////////////////////////////////////////////////////////////////

#ifndef REIN_H
#define REIN_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdbool.h>
#include <stdint.h>
#include <errno.h>
#include <limits.h>
#include <stdarg.h>

#if __STDC_VERSION__ >= 201112L && !defined(__STDC_NO_ATOMICS__)
#include <stdatomic.h>
#define REIN_ATOMIC(T) _Atomic T
#define REIN_ALOAD(x) atomic_load_explicit(&(x), memory_order_acquire)
#define REIN_ASTORE(x, v) atomic_store_explicit(&(x), (v), memory_order_release)
#else
#define REIN_ATOMIC(T) T
#define REIN_ALOAD(x) (x)
#define REIN_ASTORE(x, v) ((x) = (v))
#endif

#if defined(__unix__) || defined(__linux__) || defined(__APPLE__)
#define REIN_HAS_MMAP 1
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#elif defined(_WIN32)
#define REIN_HAS_WIN_MMAP 1
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <io.h>
#endif

#if defined(REIN_HAS_MMAP)
#define REIN_HAS_PTHREAD 1
#include <pthread.h>
#elif defined(REIN_HAS_WIN_MMAP)
#define REIN_HAS_WINTHREADS 1
#endif

#ifdef __cplusplus
extern "C"
{
#endif

#ifndef REIN_CALLOC
#ifdef REIN_MALLOC
#define REIN__DEFAULT_CALLOC
#define REIN_CALLOC(n, size) rein__calloc((n), (size))
#else
#define REIN_CALLOC(n, size) calloc((n), (size))
#endif
#endif
#ifndef REIN_MALLOC
#define REIN_MALLOC(size) malloc(size)
#endif
#ifndef REIN_REALLOC
#define REIN_REALLOC(p, size) realloc((p), (size))
#endif
#ifndef REIN_FREE
#define REIN_FREE(p) free(p)
#endif
#ifndef REIN_LOG
#define REIN__DEFAULT_LOG
#define REIN_LOG(...) rein__log(__VA_ARGS__)
#endif

#ifndef REIN_MAX_INCLUDE_DEPTH
#define REIN_MAX_INCLUDE_DEPTH 8
#endif
#ifndef REIN_ARENA_CHUNK
#define REIN_ARENA_CHUNK 16384
#endif

    // public types //

    typedef struct rein_arena_chunk_t
    {
        struct rein_arena_chunk_t *next;
        size_t cap;
        size_t used;
    } rein_arena_chunk_t;

    typedef struct rein_arena_t
    {
        rein_arena_chunk_t *head;
    } rein_arena_t;

    typedef struct rein_hmap_t
    {
        uint32_t *slots;
        uint32_t cap;
    } rein_hmap_t;

    typedef struct rein_entry_t
    {
        const char *key;
        const char *val;
    } rein_entry_t;

    typedef struct rein_section_t
    {
        const char *name;
        const char *parent;
        rein_entry_t *entries;
        int entry_count;
        int entry_cap;
        rein_hmap_t map;
    } rein_section_t;

    // optional @include hook: write the file to open into `out`, return 0 to reject //
    typedef int (*rein_include_resolver_t)(const char *base_dir,
                                           const char *include,
                                           char *out,
                                           size_t out_cap);

    typedef struct rein_config_t
    {
        // kept across rein_parse() / rein_free(); NULL = plain filesystem paths //
        rein_include_resolver_t include_resolver;
        rein_arena_t arena;
        rein_section_t **sections;
        int section_count;
        int section_cap;
        rein_hmap_t section_map;
        rein_section_t vars;
        bool oom;

        bool _usage_async;
        REIN_ATOMIC(int) _async_done;
        REIN_ATOMIC(int) _async_ok;
        bool _async_joined;
#if defined(REIN_HAS_PTHREAD)
        pthread_t _async_thread;
#elif defined(REIN_HAS_WINTHREADS)
    HANDLE _async_thread;
#endif
    } rein_config_t;

    int rein_parse(rein_config_t *cfg, const char *path, bool usage_async);

    int rein_wait(rein_config_t *cfg);

    void rein_free(rein_config_t *cfg);

    rein_config_t *rein_alloc(void);
    void rein_destroy(rein_config_t *cfg);

    const char *
    rein_get(const rein_config_t *cfg, const char *section, const char *key, const char *fallback);

    float
    rein_get_float(const rein_config_t *cfg, const char *section, const char *key, float fallback);

    int rein_get_int(const rein_config_t *cfg, const char *section, const char *key, int fallback);

    int rein_get_bool(const rein_config_t *cfg, const char *section, const char *key, int fallback);

    char **rein_get_array(
        const rein_config_t *cfg, const char *section, const char *key, char delim, int *out_count);

    void rein_array_free(char **arr);

    int rein_get_float_array(const rein_config_t *cfg,
                             const char *section,
                             const char *key,
                             char delim,
                             float *out,
                             int max_out);

    int rein_get_int_array(const rein_config_t *cfg,
                           const char *section,
                           const char *key,
                           char delim,
                           int *out,
                           int max_out);

    // subkey helpers /////////
    //   key[subkey] = value //
    const char *rein_get_subkey(const rein_config_t *cfg,
                                const char *section,
                                const char *key,
                                const char *subkey,
                                const char *fallback);

    // first-level subkey names of `key`, same ownership rules as rein_get_array() //
    char **rein_get_subkeys(const rein_config_t *cfg,
                            const char *section,
                            const char *key,
                            int *out_count);

    // multi-level subkey helpers ////////////
    //  key[a][b][c] = value                //////////////////////////////
    // "Simplicity is the ultimate sophistication." - Leonardo da Vinci //
    const char *rein_get_subkey_multi(const rein_config_t *cfg,
                                      const char *section,
                                      const char *key,
                                      const char *const *levels,
                                      int level_count,
                                      const char *fallback);

    inline static bool rein__to_bool(const char *s)
    {
        return (!strcmp(s, "true") || !strcmp(s, "yes") || !strcmp(s, "1")) ? true : false;
    }

    // writer api types //
    typedef enum
    {
        REIN_DIR_BLANK = 0,
        REIN_DIR_COMMENT = 1,
        REIN_DIR_INCLUDE = 2,
        REIN_DIR_SET = 3
    } rein_directive_kind_t;

    // every string below is malloc'ed by the writer; NULL is the same as "" //
    typedef struct rein_directive_t
    {
        rein_directive_kind_t kind;
        char *operand;
        char *value;
        char *comment;
    } rein_directive_t;

    typedef struct rein_doc_entry_t
    {
        char *key;
        char *value;
        char *comment;
    } rein_doc_entry_t;

    typedef struct rein_doc_section_t
    {
        char *name;
        char *parent; // NULL = no inheritance //
        char *comment;
        rein_doc_entry_t *entries;
        int entry_count;
        int entry_cap;
    } rein_doc_section_t;

    typedef struct rein_document_t
    {
        char *path;
        rein_directive_t *directives;
        int directive_count;
        int directive_cap;
        rein_doc_section_t *sections;
        int section_count;
        int section_cap;
        bool usage_async;
    } rein_document_t;

    // writer api declarations //
    void rein_doc_init(rein_document_t *doc, const char *path);

    // frees everything the document owns and resets it to the empty state //
    void rein_doc_clear(rein_document_t *doc);

    // rein_doc_create_new_config //////
    //  heap-allocate a new document //
    rein_document_t *rein_doc_create_new_config(const char *path, bool usage_async);

    void rein_doc_free(rein_document_t *doc);
    void rein_doc_add_include(rein_document_t *doc, const char *inc_path, const char *comment);
    void rein_doc_add_global_var(rein_document_t *doc,
                                 const char *name,
                                 const char *value,
                                 const char *comment);
    void rein_doc_add_comment(rein_document_t *doc, const char *text);
    void rein_doc_add_blank(rein_document_t *doc);
    void rein_doc_add_section(rein_document_t *doc, const char *name, const char *comment);
    void rein_doc_add_value(rein_document_t *doc,
                            const char *section,
                            const char *key,
                            const char *value,
                            const char *comment);
    void rein_doc_remove_value(rein_document_t *doc, const char *section, const char *key);
    void rein_doc_remove_section(rein_document_t *doc, const char *name);

    void rein_doc_set_section_parent(rein_document_t *doc, const char *section, const char *parent);

    void rein_doc_add_subkey_value(rein_document_t *doc,
                                   const char *section,
                                   const char *key,
                                   const char *subkey,
                                   const char *value,
                                   const char *comment);
    void rein_doc_add_subkey_multi_value(rein_document_t *doc,
                                         const char *section,
                                         const char *key,
                                         const char *const *levels,
                                         int level_count,
                                         const char *value,
                                         const char *comment);
    void rein_doc_remove_subkey_value(rein_document_t *doc,
                                      const char *section,
                                      const char *key,
                                      const char *subkey);
    int rein_doc_save(const rein_document_t *doc);
    int rein_doc_save_as(const rein_document_t *doc, const char *path);
    int rein_doc_load(rein_document_t *doc, const char *path);

#ifdef REIN_IMPLEMENTATION

#if defined(REIN_HAS_MMAP) && !defined(__cplusplus)
    extern int(fileno)(FILE *);
    extern int(fsync)(int);
    extern char *(realpath)(const char *, char *);
#endif

#ifdef REIN__DEFAULT_LOG
    static void rein__log(const char *fmt, ...)
    {
        fprintf(stderr, "[rein]: ");

        va_list args;
        va_start(args, fmt);
        vfprintf(stderr, fmt, args);
        va_end(args);
        fprintf(stderr, "\n");
    }
#endif

#ifdef REIN__DEFAULT_CALLOC
    static void *rein__calloc(size_t n, size_t size)
    {
        if (size && n > SIZE_MAX / size)
            return NULL;
        void *p = REIN_MALLOC(n * size);
        if (p)
            memset(p, 0, n * size);
        return p;
    }
#endif

    static char *rein__dupn(const char *s, size_t n)
    {
        char *p = (char *)REIN_MALLOC(n + 1);
        if (!p)
            return NULL;
        memcpy(p, s, n);
        p[n] = '\0';
        return p;
    }

    static char *rein__dup(const char *s)
    {
        return s ? rein__dupn(s, strlen(s)) : NULL;
    }

    static void *rein__grow(void *arr, int count, int *cap, size_t elem)
    {
        if (count < *cap)
            return arr;
        int nc = *cap ? *cap * 2 : 8;
        if (nc <= *cap || (size_t)nc > SIZE_MAX / elem)
            return NULL;
        void *n = REIN_REALLOC(arr, (size_t)nc * elem);
        if (!n)
            return NULL;
        *cap = nc;
        return n;
    }

    static char *rein__arena_str(rein_arena_t *a, const char *s, size_t n)
    {
        size_t need = n + 1;
        if (need < n)
            return NULL;
        rein_arena_chunk_t *c = a->head;
        if (!c || c->cap - c->used < need)
        {
            size_t cap = need > REIN_ARENA_CHUNK ? need : REIN_ARENA_CHUNK;
            if (cap > SIZE_MAX - sizeof(rein_arena_chunk_t))
                return NULL;
            rein_arena_chunk_t *nc =
                (rein_arena_chunk_t *)REIN_MALLOC(sizeof(rein_arena_chunk_t) + cap);
            if (!nc)
                return NULL;
            nc->cap = cap;
            nc->used = 0;
            if (need > REIN_ARENA_CHUNK && c)
            {
                nc->next = c->next;
                c->next = nc;
            }
            else
            {
                nc->next = c;
                a->head = nc;
            }
            c = nc;
        }
        char *p = (char *)(c + 1) + c->used;
        memcpy(p, s, n);
        p[n] = '\0';
        c->used += need;
        return p;
    }

    static void rein__arena_free(rein_arena_t *a)
    {
        rein_arena_chunk_t *c = a->head;
        while (c)
        {
            rein_arena_chunk_t *next = c->next;
            REIN_FREE(c);
            c = next;
        }
        a->head = NULL;
    }

    typedef struct rein_buf_t
    {
        char *d;
        size_t len;
        size_t cap;
        bool failed;
    } rein_buf_t;

    static bool rein__buf_reserve(rein_buf_t *b, size_t extra)
    {
        if (b->failed)
            return false;
        size_t need = b->len + extra + 1;
        if (need < b->len)
        {
            b->failed = true;
            return false;
        }
        if (need <= b->cap)
            return true;
        size_t cap = b->cap ? b->cap : 64;
        while (cap < need)
        {
            if (cap > SIZE_MAX / 2)
            {
                b->failed = true;
                return false;
            }
            cap *= 2;
        }
        char *nd = (char *)REIN_REALLOC(b->d, cap);
        if (!nd)
        {
            b->failed = true;
            return false;
        }
        b->d = nd;
        b->cap = cap;
        return true;
    }

    static void rein__buf_addn(rein_buf_t *b, const char *s, size_t n)
    {
        if (!rein__buf_reserve(b, n))
            return;
        memcpy(b->d + b->len, s, n);
        b->len += n;
        b->d[b->len] = '\0';
    }

    static void rein__buf_addc(rein_buf_t *b, char c)
    {
        rein__buf_addn(b, &c, 1);
    }

    static void rein__buf_clear(rein_buf_t *b)
    {
        b->len = 0;
        if (b->d)
            b->d[0] = '\0';
    }

    static void rein__buf_setstr(rein_buf_t *b, const char *s)
    {
        rein__buf_clear(b);
        rein__buf_addn(b, s, strlen(s));
    }

    static const char *rein__buf_str(const rein_buf_t *b)
    {
        return b->d ? b->d : "";
    }

    static void rein__buf_free(rein_buf_t *b)
    {
        REIN_FREE(b->d);
        b->d = NULL;
        b->len = b->cap = 0;
    }

    static char *rein__trim_inplace(char *s)
    {
        while (*s && isspace((unsigned char)*s))
            ++s;
        if (*s == '\0')
            return s;
        char *end = s + strlen(s) - 1;
        while (end > s && isspace((unsigned char)*end))
            --end;
        *(end + 1) = '\0';
        return s;
    }

    static void rein__strip_comment(char *line)
    {
        bool in_quote = false;
        for (char *p = line; *p; ++p)
        {
            if (in_quote && *p == '\\' && p[1] != '\0')
            {
                ++p;
                continue;
            }
            if (*p == '"')
                in_quote = !in_quote;
            if (!in_quote && *p == '#')
            {
                *p = '\0';
                return;
            }
        }
    }

    static char *rein__strip_quotes(char *val)
    {
        if (!val)
            return val;
        size_t len = strlen(val);
        if (len >= 2 && val[0] == '"' && val[len - 1] == '"')
        {
            val[len - 1] = '\0';
            return val + 1;
        }
        return val;
    }

    static size_t rein__decode_escape(const char *p, char *out)
    {
        switch (p[1])
        {
        case '"':
            *out = '"';
            return 2;
        case '\\':
            *out = '\\';
            return 2;
        case 'n':
            *out = '\n';
            return 2;
        case 't':
            *out = '\t';
            return 2;
        case 'r':
            *out = '\r';
            return 2;
        case 'x':
            if (isxdigit((unsigned char)p[2]) && isxdigit((unsigned char)p[3]))
            {
                int hi = p[2] <= '9' ? p[2] - '0' : (p[2] | 0x20) - 'a' + 10;
                int lo = p[3] <= '9' ? p[3] - '0' : (p[3] | 0x20) - 'a' + 10;
                int v = hi * 16 + lo;
                if (v != 0)
                {
                    *out = (char)v;
                    return 4;
                }
            }
            return 0;
        default:
            return 0;
        }
    }

    static char *rein__unquote(char *val, bool *quoted)
    {
        *quoted = false;
        size_t len = strlen(val);
        if (len < 2 || val[0] != '"' || val[len - 1] != '"')
            return val;
        size_t bs = 0;
        for (size_t i = len - 2; i >= 1 && val[i] == '\\'; --i)
            ++bs;
        val[len - 1] = '\0';
        *quoted = (bs % 2 == 0);
        return val + 1;
    }

    static void rein__normalize_key(char *key)
    {
        if (!key)
            return;
        char *r = strchr(key, '[');
        if (!r)
            return;
        char *w = r;
        while (*r)
        {
            if (*r == '[')
            {
                *w++ = *r++;
                if (*r == '"')
                {
                    char *q = strstr(r + 1, "\"]");
                    if (q)
                    {
                        size_t n = (size_t)(q - (r + 1));
                        memmove(w, r + 1, n);
                        w += n;
                        r = q + 1;
                    }
                }
                continue;
            }
            *w++ = *r++;
        }
        *w = '\0';
    }

    static void rein__split_header(char *inner, char **name, char **parent)
    {
        *parent = NULL;
        for (char *c = strchr(inner, ':'); c; c = strchr(c + 1, ':'))
        {
            char *q = c + 1;
            while (*q == ' ' || *q == '\t')
                ++q;
            if (*q != '[')
                continue;
            *c = '\0';
            ++q;
            char *pb = strchr(q, ']');
            if (pb)
                *pb = '\0';
            *name = rein__trim_inplace(inner);
            *parent = rein__trim_inplace(q);
            return;
        }
        *name = rein__trim_inplace(inner);
    }

    typedef const char *(*rein_keyfn_t)(const void *ctx, int idx);

    static uint32_t rein__hash(const char *s, size_t n)
    {
        uint32_t h = 2166136261u; // FNV-1a //
        for (size_t i = 0; i < n; ++i)
        {
            h ^= (unsigned char)s[i];
            h *= 16777619u;
        }
        return h;
    }

    static int rein__find(const rein_hmap_t *m,
                          int count,
                          const void *ctx,
                          rein_keyfn_t kf,
                          const char *key,
                          size_t klen)
    {
        if (!m->cap)
        {
            for (int i = 0; i < count; ++i)
            {
                const char *k = kf(ctx, i);
                if (strncmp(k, key, klen) == 0 && k[klen] == '\0')
                    return i;
            }
            return -1;
        }
        uint32_t mask = m->cap - 1;
        uint32_t h = rein__hash(key, klen) & mask;
        for (;;)
        {
            uint32_t s = m->slots[h];
            if (!s)
                return -1;
            const char *k = kf(ctx, (int)s - 1);
            if (strncmp(k, key, klen) == 0 && k[klen] == '\0')
                return (int)s - 1;
            h = (h + 1) & mask;
        }
    }

    static bool
    rein__map_rebuild(rein_hmap_t *m, uint32_t newcap, int count, const void *ctx, rein_keyfn_t kf)
    {
        uint32_t *slots = (uint32_t *)REIN_CALLOC(newcap, sizeof(uint32_t));
        if (!slots)
            return false;
        uint32_t mask = newcap - 1;
        for (int i = 0; i < count; ++i)
        {
            const char *k = kf(ctx, i);
            uint32_t h = rein__hash(k, strlen(k)) & mask;
            while (slots[h])
                h = (h + 1) & mask;
            slots[h] = (uint32_t)i + 1;
        }
        REIN_FREE(m->slots);
        m->slots = slots;
        m->cap = newcap;
        return true;
    }

    static bool rein__map_add(rein_hmap_t *m, int count_after, const void *ctx, rein_keyfn_t kf)
    {
        if (!m->cap)
        {
            if (count_after <= 8)
                return true;
            return rein__map_rebuild(m, 32, count_after, ctx, kf);
        }
        if ((uint64_t)count_after * 2 > m->cap)
        {
            if (m->cap > (UINT32_MAX >> 1))
                return false;
            return rein__map_rebuild(m, m->cap * 2, count_after, ctx, kf);
        }
        uint32_t mask = m->cap - 1;
        const char *k = kf(ctx, count_after - 1);
        uint32_t h = rein__hash(k, strlen(k)) & mask;
        while (m->slots[h])
            h = (h + 1) & mask;
        m->slots[h] = (uint32_t)count_after;
        return true;
    }

    static const char *rein__entry_key(const void *ctx, int i)
    {
        return ((const rein_entry_t *)ctx)[i].key;
    }

    static const char *rein__section_key(const void *ctx, int i)
    {
        return ((rein_section_t *const *)ctx)[i]->name;
    }

    static int rein__sec_find(const rein_section_t *s, const char *key, size_t klen)
    {
        return rein__find(&s->map, s->entry_count, s->entries, rein__entry_key, key, klen);
    }

    // key / val must already be owned by an arena //
    static bool rein__sec_push(rein_section_t *s, const char *key, const char *val)
    {
        void *g = rein__grow(s->entries, s->entry_count, &s->entry_cap, sizeof(rein_entry_t));
        if (!g)
            return false;
        s->entries = (rein_entry_t *)g;
        s->entries[s->entry_count].key = key;
        s->entries[s->entry_count].val = val;
        s->entry_count++;
        return rein__map_add(&s->map, s->entry_count, s->entries, rein__entry_key);
    }

    // set or overwrite a key //
    static bool rein__sec_set(rein_arena_t *a,
                              rein_section_t *s,
                              const char *key,
                              size_t klen,
                              const char *val,
                              size_t vlen)
    {
        int i = rein__sec_find(s, key, klen);
        char *v = rein__arena_str(a, val, vlen);
        if (!v)
            return false;
        if (i >= 0)
        {
            s->entries[i].val = v;
            return true;
        }
        char *k = rein__arena_str(a, key, klen);
        if (!k)
            return false;
        return rein__sec_push(s, k, v);
    }

    static int rein__find_section_idx(const rein_config_t *cfg, const char *name, size_t n)
    {
        return rein__find(
            &cfg->section_map, cfg->section_count, cfg->sections, rein__section_key, name, n);
    }

    static rein_section_t *
    rein__find_section_n(const rein_config_t *cfg, const char *name, size_t n)
    {
        int i = rein__find_section_idx(cfg, name, n);
        return i >= 0 ? cfg->sections[i] : NULL;
    }

    static rein_section_t *rein__find_section(const rein_config_t *cfg, const char *name)
    {
        return rein__find_section_n(cfg, name, strlen(name));
    }

    static rein_section_t *rein__get_or_create_section(rein_config_t *cfg, const char *name)
    {
        rein_section_t *s = rein__find_section(cfg, name);
        if (s)
            return s;

        void *g = rein__grow(
            cfg->sections, cfg->section_count, &cfg->section_cap, sizeof(rein_section_t *));
        if (!g)
        {
            cfg->oom = true;
            return NULL;
        }
        cfg->sections = (rein_section_t **)g;

        s = (rein_section_t *)REIN_CALLOC(1, sizeof(rein_section_t));
        if (!s)
        {
            cfg->oom = true;
            return NULL;
        }
        s->name = rein__arena_str(&cfg->arena, name, strlen(name));
        if (!s->name)
        {
            REIN_FREE(s);
            cfg->oom = true;
            return NULL;
        }

        cfg->sections[cfg->section_count++] = s;
        if (!rein__map_add(&cfg->section_map, cfg->section_count, cfg->sections, rein__section_key))
        {
            cfg->oom = true;
            return NULL;
        }
        return s;
    }

    static const char *rein__lookup_inherited(
        const rein_config_t *cfg, const char *section, size_t slen, const char *key, size_t klen)
    {
        const rein_section_t *s = rein__find_section_n(cfg, section, slen);
        for (int depth = 0; s && depth <= cfg->section_count; ++depth)
        {
            int i = rein__sec_find(s, key, klen);
            if (i >= 0)
                return s->entries[i].val;
            if (!s->parent)
                break;
            s = rein__find_section(cfg, s->parent);
        }
        return NULL;
    }

    static void rein__expand(rein_config_t *cfg, rein_buf_t *out, const char *val, bool unescape)
    {
        size_t vlen = strlen(val);
        size_t src = 0;

        while (src < vlen)
        {
            if (val[src] == '$' && src + 1 < vlen && val[src + 1] == '$')
            {
                rein__buf_addc(out, '$');
                src += 2;
                continue;
            }
            if (unescape && val[src] == '\\' && src + 1 < vlen)
            {
                char e;
                size_t used = rein__decode_escape(val + src, &e);
                if (used)
                {
                    rein__buf_addc(out, e);
                    src += used;
                    continue;
                }
            }
            if (val[src] == '$' && src + 1 < vlen && val[src + 1] == '{')
            {
                const char *brace_end = strchr(val + src + 2, '}');
                if (brace_end)
                {
                    const char *name = val + src + 2;
                    size_t nlen = (size_t)(brace_end - name);
                    const char *resolved = NULL;
                    bool is_sysenv = false;
                    char *tmp = NULL;

                    // ${SYSENV:VAR} always os environment, never @set //
                    if (nlen > 7 && memcmp(name, "SYSENV:", 7) == 0)
                    {
                        is_sysenv = true;
                        tmp = rein__dupn(name + 7, nlen - 7);
                        if (tmp)
                            resolved = getenv(tmp);
                        else
                            cfg->oom = true;
                    }
                    else
                    {
                        const char *dot = NULL;
                        for (const char *p = name + nlen; p > name;)
                            if (*--p == '.')
                            {
                                dot = p;
                                break;
                            }

                        if (dot)
                        {
                            resolved = rein__lookup_inherited(cfg,
                                                              name,
                                                              (size_t)(dot - name),
                                                              dot + 1,
                                                              (size_t)(name + nlen - (dot + 1)));
                        }
                        else
                        {
                            // @set takes priority over OS environment //
                            int vi = rein__sec_find(&cfg->vars, name, nlen);
                            if (vi >= 0)
                                resolved = cfg->vars.entries[vi].val;
                            else
                            {
                                tmp = rein__dupn(name, nlen);
                                if (tmp)
                                    resolved = getenv(tmp);
                                else
                                    cfg->oom = true;
                            }
                        }
                    }
                    REIN_FREE(tmp);

                    if (!resolved && !is_sysenv)
                        REIN_LOG("unresolved variable ${%.*s}", (int)nlen, name);

                    if (resolved)
                        rein__buf_addn(out, resolved, strlen(resolved));
                    src = (size_t)(brace_end - val) + 1;
                    continue;
                }
            }
            rein__buf_addc(out, val[src]);
            src++;
        }
    }

    static void
    rein__inherit_from(rein_config_t *cfg, rein_section_t *child, const rein_section_t *parent)
    {
        for (int j = 0; j < parent->entry_count; ++j)
        {
            const rein_entry_t *pe = &parent->entries[j];
            if (rein__sec_find(child, pe->key, strlen(pe->key)) >= 0)
                continue;
            if (!rein__sec_push(child, pe->key, pe->val))
            {
                cfg->oom = true;
                return;
            }
        }
    }

    static void rein__resolve_inheritance(rein_config_t *cfg)
    {
        int n = cfg->section_count;
        if (n == 0)
            return;
        unsigned char *state = (unsigned char *)REIN_CALLOC((size_t)n, 1);
        int *stack = (int *)REIN_MALLOC((size_t)n * sizeof(int));
        if (!state || !stack)
        {
            REIN_FREE(state);
            REIN_FREE(stack);
            cfg->oom = true;
            return;
        }

        for (int i = 0; i < n && !cfg->oom; ++i)
        {
            if (state[i] == 2)
                continue;

            int sp = 0;
            int cur = i;
            while (cur >= 0 && state[cur] == 0)
            {
                state[cur] = 1;
                stack[sp++] = cur;
                const rein_section_t *s = cfg->sections[cur];
                if (!s->parent)
                {
                    cur = -1;
                    break;
                }
                int p = rein__find_section_idx(cfg, s->parent, strlen(s->parent));
                if (p < 0)
                {
                    REIN_LOG("section '%s' inherits unknown section '%s'", s->name, s->parent);
                    cur = -1;
                    break;
                }
                if (p == cur)
                {
                    REIN_LOG("section '%s' inherits from itself", s->name);
                    cur = -1;
                    break;
                }
                cur = p;
            }
            if (cur >= 0 && state[cur] == 1)
                REIN_LOG("inheritance cycle at section '%s'", cfg->sections[cur]->name);

            // ancestors first, so every parent is already complete when its child merges it //
            for (int k = sp - 1; k >= 0 && !cfg->oom; --k)
            {
                rein_section_t *child = cfg->sections[stack[k]];
                if (child->parent)
                {
                    int p = rein__find_section_idx(cfg, child->parent, strlen(child->parent));
                    if (p >= 0 && cfg->sections[p] != child)
                        rein__inherit_from(cfg, child, cfg->sections[p]);
                }
                state[stack[k]] = 2;
            }
        }
        REIN_FREE(state);
        REIN_FREE(stack);
    }

    typedef struct rein_src_t
    {
        const char *buf;
        size_t len;
        size_t pos;
        FILE *fp;
#if defined(REIN_HAS_WIN_MMAP)
        HANDLE hfile;
        HANDLE hmap;
#elif defined(REIN_HAS_MMAP)
        int fd;
#endif
        rein_buf_t line;
    } rein_src_t;

    static bool rein__src_open(rein_src_t *s, const char *path)
    {
        memset(s, 0, sizeof(*s));
#if defined(REIN_HAS_MMAP)
        s->fd = -1;
        s->fd = open(path, O_RDONLY);
        if (s->fd < 0)
            goto stdio_fallback;
        struct stat st;
        if (fstat(s->fd, &st) == 0 && S_ISDIR(st.st_mode))
        {
            close(s->fd);
            s->fd = -1;
            return false;
        }
        if (fstat(s->fd, &st) != 0 || st.st_size == 0)
        {
            close(s->fd);
            s->fd = -1;
            goto stdio_fallback;
        }
        s->len = (size_t)st.st_size;
        s->buf = (const char *)mmap(NULL, s->len, PROT_READ, MAP_PRIVATE, s->fd, 0);
        if (s->buf == MAP_FAILED)
        {
            s->buf = NULL;
            close(s->fd);
            s->fd = -1;
            goto stdio_fallback;
        }
#ifdef MADV_SEQUENTIAL
        madvise((void *)s->buf, s->len, MADV_SEQUENTIAL);
#endif
        return true;

    stdio_fallback:
#elif defined(REIN_HAS_WIN_MMAP)
        s->hfile = INVALID_HANDLE_VALUE;
        s->hfile = CreateFileA(
            path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (s->hfile == INVALID_HANDLE_VALUE)
            goto stdio_fallback;
        LARGE_INTEGER fsz = {0};
        GetFileSizeEx(s->hfile, &fsz);
        s->len = (size_t)fsz.QuadPart;
        if (s->len == 0)
        {
            CloseHandle(s->hfile);
            s->hfile = INVALID_HANDLE_VALUE;
            goto stdio_fallback;
        }
        s->hmap = CreateFileMappingA(s->hfile, NULL, PAGE_READONLY, 0, 0, NULL);
        if (!s->hmap)
        {
            CloseHandle(s->hfile);
            s->hfile = INVALID_HANDLE_VALUE;
            goto stdio_fallback;
        }
        s->buf = (const char *)MapViewOfFile(s->hmap, FILE_MAP_READ, 0, 0, 0);
        if (!s->buf)
        {
            CloseHandle(s->hmap);
            s->hmap = NULL;
            CloseHandle(s->hfile);
            s->hfile = INVALID_HANDLE_VALUE;
            goto stdio_fallback;
        }
        return true;

    stdio_fallback:
#endif
        s->fp = fopen(path, "r");
        return s->fp != NULL;
    }

    static char *rein__src_readline(rein_src_t *s)
    {
        rein__buf_clear(&s->line);
        if (s->buf)
        {
            if (s->pos >= s->len)
                return NULL;
            size_t start = s->pos;
            const char *nl = (const char *)memchr(s->buf + start, '\n', s->len - start);
            size_t end = nl ? (size_t)(nl - s->buf) : s->len;
            s->pos = nl ? end + 1 : s->len;
            if (end > start && s->buf[end - 1] == '\r')
                --end;
            rein__buf_addn(&s->line, s->buf + start, end - start);
            return s->line.failed ? NULL : s->line.d;
        }
        else
        {
            if (!s->fp)
                return NULL;
            char chunk[512];
            bool got = false;
            while (fgets(chunk, (int)sizeof(chunk), s->fp))
            {
                got = true;
                size_t n = strlen(chunk);
                rein__buf_addn(&s->line, chunk, n);
                if (n > 0 && chunk[n - 1] == '\n')
                    break;
            }
            if (!got || s->line.failed)
                return NULL;
            while (s->line.len > 0 &&
                   (s->line.d[s->line.len - 1] == '\n' || s->line.d[s->line.len - 1] == '\r'))
                s->line.d[--s->line.len] = '\0';
            return s->line.d;
        }
    }

    static void rein__src_close(rein_src_t *s)
    {
#if defined(REIN_HAS_MMAP)
        if (s->buf)
        {
            munmap((void *)s->buf, s->len);
            s->buf = NULL;
        }
        if (s->fd >= 0)
        {
            close(s->fd);
            s->fd = -1;
        }
#elif defined(REIN_HAS_WIN_MMAP)
        if (s->buf)
        {
            UnmapViewOfFile(s->buf);
            s->buf = NULL;
        }
        if (s->hmap)
        {
            CloseHandle(s->hmap);
            s->hmap = NULL;
        }
        if (s->hfile != INVALID_HANDLE_VALUE)
        {
            CloseHandle(s->hfile);
            s->hfile = INVALID_HANDLE_VALUE;
        }
#endif
        if (s->fp)
        {
            fclose(s->fp);
            s->fp = NULL;
        }
        rein__buf_free(&s->line);
    }

    static char *rein__dir_of(const char *path)
    {
        const char *slash = strrchr(path, '/');
#ifdef _WIN32
        const char *bslash = strrchr(path, '\\');
        if (!slash || (bslash && bslash > slash))
            slash = bslash;
#endif
        return slash ? rein__dupn(path, (size_t)(slash - path) + 1) : rein__dupn("", 0);
    }

    static void rein__emit(rein_config_t *cfg,
                           rein_section_t **cur,
                           rein_buf_t *tmp,
                           const char *key,
                           const char *val,
                           bool unescape)
    {
        rein__buf_clear(tmp);
        rein__expand(cfg, tmp, val, unescape);
        if (tmp->failed)
        {
            cfg->oom = true;
            return;
        }

        rein_section_t *sec = *cur;
        if (!sec)
        {
            sec = rein__get_or_create_section(cfg, "Default");
            if (!sec)
                return;
            *cur = sec;
        }
        if (!rein__sec_set(&cfg->arena, sec, key, strlen(key), rein__buf_str(tmp), tmp->len))
            cfg->oom = true;
    }

    static int rein__parse_file(rein_config_t *cfg, const char *path, int depth)
    {
        if (depth > REIN_MAX_INCLUDE_DEPTH)
        {
            // a include loop is reported but is not a parse failure //
            REIN_LOG("@include depth limit reached at: %s", path);
            return 1;
        }

        rein_src_t src;
        if (!rein__src_open(&src, path))
        {
            REIN_LOG("failed to open: %s", path);
            return 0;
        }

        // base directory for relative @includes //
        char *base_dir = rein__dir_of(path);
        if (!base_dir)
        {
            cfg->oom = true;
            rein__src_close(&src);
            return 0;
        }

        rein_section_t *cur = NULL;

        rein_buf_t tmp = {0, 0, 0, false};

        // backslash-multiline state //
        rein_buf_t ml_key = {0, 0, 0, false};
        rein_buf_t ml_val = {0, 0, 0, false};
        int in_multiline = 0;

        // raw-string state //
        rein_buf_t raw_key = {0, 0, 0, false};
        rein_buf_t raw_val = {0, 0, 0, false};
        int in_raw = 0;

        int ok = 1;
        bool first_line = true;

        char *line;
        while (!cfg->oom && (line = rein__src_readline(&src)) != NULL)
        {
            // skip a UTF-8 byte order mark //
            if (first_line)
            {
                first_line = false;
                if ((unsigned char)line[0] == 0xEF && (unsigned char)line[1] == 0xBB &&
                    (unsigned char)line[2] == 0xBF)
                    line += 3;
            }

            // raw-string block //
            if (in_raw)
            {
                char *end_pos = strstr(line, ")R\"");
                if (end_pos)
                {
                    *end_pos = '\0';
                    rein__buf_addn(&raw_val, line, strlen(line));
                    if (raw_val.failed || raw_key.failed)
                        cfg->oom = true;
                    else
                        rein__emit(cfg,
                                   &cur,
                                   &tmp,
                                   rein__buf_str(&raw_key),
                                   rein__buf_str(&raw_val),
                                   false);
                    rein__buf_clear(&raw_key);
                    rein__buf_clear(&raw_val);
                    in_raw = 0;
                }
                else
                {
                    rein__buf_addn(&raw_val, line, strlen(line));
                    rein__buf_addc(&raw_val, '\n');
                    if (raw_val.failed)
                        cfg->oom = true;
                }
                continue;
            }

            // backslash multiline continuation //
            if (in_multiline)
            {
                rein__strip_comment(line);
                char *cl = rein__trim_inplace(line);
                size_t cl_len = strlen(cl);
                int continues = (cl_len > 0 && cl[cl_len - 1] == '\\');
                if (continues)
                {
                    cl[cl_len - 1] = '\0';
                    cl_len--;
                }
                cl = rein__trim_inplace(cl);

                rein__buf_addc(&ml_val, ' ');
                rein__buf_addn(&ml_val, cl, strlen(cl));
                if (ml_val.failed)
                {
                    cfg->oom = true;
                    continue;
                }

                if (!continues)
                {
                    bool q;
                    char *v = rein__unquote(rein__trim_inplace(ml_val.d), &q);
                    rein__emit(cfg, &cur, &tmp, rein__buf_str(&ml_key), v, q);
                    rein__buf_clear(&ml_key);
                    rein__buf_clear(&ml_val);
                    in_multiline = 0;
                }
                continue;
            }

            rein__strip_comment(line);
            char *clean = rein__trim_inplace(line);
            if (!clean || *clean == '\0')
                continue;

            // @include "other.rein" //
            if (strncmp(clean, "@include", 8) == 0)
            {
                char *inc = rein__trim_inplace(clean + 8);
                inc = rein__strip_quotes(inc);
                char *inc_path = NULL;
                if (cfg->include_resolver)
                {
                    char resolved[4096];
                    if (!cfg->include_resolver(base_dir, inc, resolved, sizeof(resolved)))
                    {
                        REIN_LOG("@include rejected: %s", inc);
                        ok = 0;
                        continue;
                    }
                    inc_path = rein__dup(resolved);
                    if (!inc_path)
                    {
                        cfg->oom = true;
                        ok = 0;
                        break;
                    }
                }
                else
                {
                    // absolute include paths are used as they are, others are relative to this file
                    // //
                    bool is_abs = inc[0] == '/';
#ifdef _WIN32
                    if (inc[0] == '\\' || (isalpha((unsigned char)inc[0]) && inc[1] == ':'))
                        is_abs = true;
#endif
                    size_t bl = is_abs ? 0 : strlen(base_dir);
                    size_t il = strlen(inc);
                    inc_path = (char *)REIN_MALLOC(bl + il + 1);
                    if (!inc_path)
                    {
                        cfg->oom = true;
                        ok = 0;
                        break;
                    }
                    memcpy(inc_path, base_dir, bl);
                    memcpy(inc_path + bl, inc, il + 1);
                }
                if (!rein__parse_file(cfg, inc_path, depth + 1))
                    ok = 0;
                REIN_FREE(inc_path);
                continue;
            }

            // @set VAR = value //
            if (strncmp(clean, "@set", 4) == 0 && (clean[4] == ' ' || clean[4] == '\t'))
            {
                char *rest = rein__trim_inplace(clean + 4);
                char *eq = strchr(rest, '=');
                if (eq)
                {
                    *eq = '\0';
                    char *var_name = rein__trim_inplace(rest);
                    char *var_val = rein__trim_inplace(eq + 1);
                    bool q;
                    var_val = rein__unquote(var_val, &q);
                    rein__buf_clear(&tmp);
                    rein__expand(cfg, &tmp, var_val, q);
                    if (tmp.failed || !rein__sec_set(&cfg->arena,
                                                     &cfg->vars,
                                                     var_name,
                                                     strlen(var_name),
                                                     rein__buf_str(&tmp),
                                                     tmp.len))
                        cfg->oom = true;
                }
                continue;
            }

            /// [Section] or [Child : [Parent]] //
            size_t clen = strlen(clean);
            if (clean[0] == '[' && clean[clen - 1] == ']')
            {
                clean[clen - 1] = '\0';
                char *sec_name, *parent_name;
                rein__split_header(rein__trim_inplace(clean + 1), &sec_name, &parent_name);

                rein_section_t *sec = rein__get_or_create_section(cfg, sec_name);
                if (!sec)
                    break;
                cur = sec;
                if (parent_name && parent_name[0] != '\0')
                {
                    const char *p = rein__arena_str(&cfg->arena, parent_name, strlen(parent_name));
                    if (!p)
                    {
                        cfg->oom = true;
                        break;
                    }
                    sec->parent = p;
                }
                continue;
            }
            //
            char *sep = strchr(clean, '=');
            if (!sep)
                continue;

            *sep = '\0';
            char *key = rein__trim_inplace(clean);
            rein__normalize_key(key);
            char *val = rein__trim_inplace(sep + 1);

            // raw string: "R(  //
            if (strncmp(val, "\"R(", 3) == 0)
            {
                char *end_pos = strstr(val + 3, ")R\"");
                if (end_pos)
                {
                    *end_pos = '\0';
                    rein__emit(cfg, &cur, &tmp, key, val + 3, false);
                }
                else
                {
                    rein__buf_setstr(&raw_key, key);
                    rein__buf_setstr(&raw_val, val + 3);
                    rein__buf_addc(&raw_val, '\n');
                    if (raw_key.failed || raw_val.failed)
                    {
                        cfg->oom = true;
                        continue;
                    }
                    in_raw = 1;
                } //
                continue;
            }

            // multiline continuation //
            size_t vlen = strlen(val);
            if (vlen > 0 && val[vlen - 1] == '\\')
            {
                val[vlen - 1] = '\0';
                rein__buf_setstr(&ml_key, key);
                rein__buf_setstr(&ml_val, rein__trim_inplace(val));
                if (ml_key.failed || ml_val.failed)
                {
                    cfg->oom = true;
                    continue;
                }
                in_multiline = 1;
                continue;
            }

            bool q;
            char *v = rein__unquote(val, &q);
            rein__emit(cfg, &cur, &tmp, key, v, q);
        }

        if (src.line.failed)
            cfg->oom = true;

        // end of file inside a multi-line value: keep what was collected //
        if (in_multiline && !cfg->oom)
        {
            bool q;
            char *v = rein__unquote(rein__trim_inplace(ml_val.d), &q);
            rein__emit(cfg, &cur, &tmp, rein__buf_str(&ml_key), v, q);
        }
        // ... but an unterminated raw string is a syntax error //
        if (in_raw)
        {
            REIN_LOG("unterminated raw string for key '%s' in %s", rein__buf_str(&raw_key), path);
            ok = 0;
        }

        rein__buf_free(&tmp);
        rein__buf_free(&ml_key);
        rein__buf_free(&ml_val);
        rein__buf_free(&raw_key);
        rein__buf_free(&raw_val);
        REIN_FREE(base_dir);
        rein__src_close(&src);
        if (cfg->oom)
            ok = 0;
        return ok;
    }

    // async support //
    typedef struct rein_async_ctx_t
    {
        rein_config_t *cfg;
        char *path;
    } rein_async_ctx_t;

    // parse + resolve inheritance + publish the result //
    static int rein__parse_all(rein_config_t *cfg, const char *path)
    {
        int ok = rein__parse_file(cfg, path, 0);
        if (!cfg->oom)
            rein__resolve_inheritance(cfg);
        if (cfg->oom)
        {
            REIN_LOG("out of memory parsing: %s", path);
            ok = 0;
        }
        REIN_ASTORE(cfg->_async_ok, ok);
        REIN_ASTORE(cfg->_async_done, 1);
        return ok;
    }

#if defined(REIN_HAS_PTHREAD)
    static void *rein__async_worker(void *arg)
    {
        rein_async_ctx_t *ctx = (rein_async_ctx_t *)arg;
        rein__parse_all(ctx->cfg, ctx->path);
        REIN_FREE(ctx->path);
        REIN_FREE(ctx);
        return NULL;
    }
#elif defined(REIN_HAS_WINTHREADS)
    static DWORD WINAPI rein__async_worker(LPVOID arg)
    {
        rein_async_ctx_t *ctx = (rein_async_ctx_t *)arg;
        rein__parse_all(ctx->cfg, ctx->path);
        REIN_FREE(ctx->path);
        REIN_FREE(ctx);
        return 0;
    }
#endif

    int rein_parse(rein_config_t *cfg, const char *path, bool usage_async)
    {
        if (!cfg || !path)
            return 0;
        rein_free(cfg);
        cfg->_usage_async = usage_async;
        cfg->_async_joined = true;
        REIN_ASTORE(cfg->_async_done, 0);
        REIN_ASTORE(cfg->_async_ok, 0);

        if (!usage_async)
            return rein__parse_all(cfg, path);

#if defined(REIN_HAS_PTHREAD) || defined(REIN_HAS_WINTHREADS)
        rein_async_ctx_t *ctx = (rein_async_ctx_t *)REIN_MALLOC(sizeof(rein_async_ctx_t));
        if (!ctx)
            return rein__parse_all(cfg, path);
        ctx->cfg = cfg;
        ctx->path = rein__dup(path);
        if (!ctx->path)
        {
            REIN_FREE(ctx);
            return rein__parse_all(cfg, path);
        }
        cfg->_async_joined = false;
#if defined(REIN_HAS_PTHREAD)
        if (pthread_create(&cfg->_async_thread, NULL, rein__async_worker, ctx) != 0)
#else
        cfg->_async_thread = CreateThread(NULL, 0, rein__async_worker, ctx, 0, NULL);
        if (!cfg->_async_thread)
#endif
        {
            cfg->_async_joined = true;
            REIN_FREE(ctx->path);
            REIN_FREE(ctx);
            return rein__parse_all(cfg, path);
        }
        return 1;
#else
        return rein__parse_all(cfg, path);
#endif
    }

    int rein_wait(rein_config_t *cfg)
    {
        if (!cfg)
            return 0;
        if (cfg->_usage_async && !cfg->_async_joined)
        {
#if defined(REIN_HAS_PTHREAD)
            pthread_join(cfg->_async_thread, NULL);
#elif defined(REIN_HAS_WINTHREADS)
            if (cfg->_async_thread)
            {
                WaitForSingleObject(cfg->_async_thread, INFINITE);
                CloseHandle(cfg->_async_thread);
                cfg->_async_thread = NULL;
            }
#endif
            cfg->_async_joined = true;
        }
        return REIN_ALOAD(cfg->_async_ok);
    }

    static void rein__release_section(rein_section_t *s)
    {
        REIN_FREE(s->entries);
        REIN_FREE(s->map.slots);
    }

    void rein_free(rein_config_t *cfg)
    {
        if (!cfg)
            return;
        rein_wait(cfg);
        for (int i = 0; i < cfg->section_count; ++i)
        {
            rein__release_section(cfg->sections[i]);
            REIN_FREE(cfg->sections[i]);
        }
        REIN_FREE(cfg->sections);
        REIN_FREE(cfg->section_map.slots);
        rein__release_section(&cfg->vars);
        rein__arena_free(&cfg->arena);
        rein_include_resolver_t resolver = cfg->include_resolver;
        memset(cfg, 0, sizeof(*cfg));
        cfg->include_resolver = resolver;
    }

    rein_config_t *rein_alloc(void)
    {
        rein_config_t *cfg = (rein_config_t *)REIN_CALLOC(1, sizeof(rein_config_t));
        if (!cfg)
            REIN_LOG("out of memory");
        return cfg;
    }

    void rein_destroy(rein_config_t *cfg)
    {
        if (!cfg)
            return;
        rein_free(cfg);
        REIN_FREE(cfg);
    }

    const char *
    rein_get(const rein_config_t *cfg, const char *section, const char *key, const char *fallback)
    {
        if (!cfg || !section || !key)
            return fallback;
        const rein_section_t *s = rein__find_section(cfg, section);
        if (!s)
            return fallback;
        int i = rein__sec_find(s, key, strlen(key));
        return i >= 0 ? s->entries[i].val : fallback;
    }

    float
    rein_get_float(const rein_config_t *cfg, const char *section, const char *key, float fallback)
    {
        const char *v = rein_get(cfg, section, key, NULL);
        if (!v || *v == '\0')
            return fallback;
        char *end;
        float r = strtof(v, &end);
        return (end != v) ? r : fallback;
    }

    int rein_get_int(const rein_config_t *cfg, const char *section, const char *key, int fallback)
    {
        const char *v = rein_get(cfg, section, key, NULL);
        if (!v || *v == '\0')
            return fallback;
        char *end;
        errno = 0;
        long r = strtol(v, &end, 10);
        if (end == v)
            return fallback;
        if (errno == ERANGE || r < INT_MIN || r > INT_MAX)
            return fallback;
        return (int)r;
    }

    int rein_get_bool(const rein_config_t *cfg, const char *section, const char *key, int fallback)
    {
        const char *v = rein_get(cfg, section, key, NULL);
        if (!v || *v == '\0')
            return fallback;
        char lower[32];
        int i = 0;
        while (v[i] && i < 31)
        {
            lower[i] = (char)tolower((unsigned char)v[i]);
            ++i;
        }
        lower[i] = '\0';
        if (strcmp(lower, "true") == 0 || strcmp(lower, "yes") == 0 || strcmp(lower, "1") == 0)
            return 1;
        if (strcmp(lower, "false") == 0 || strcmp(lower, "no") == 0 || strcmp(lower, "0") == 0)
            return 0;
        return fallback;
    }

    // next non-empty, trimmed item of "*pp" split by delim //
    static bool rein__next_item(const char **pp, char delim, const char **item, size_t *ilen)
    {
        const char *p = *pp;
        while (*p)
        {
            const char *q = p;
            while (*q && *q != delim)
                ++q;
            const char *a = p, *b = q;
            while (a < b && isspace((unsigned char)*a))
                ++a;
            while (b > a && isspace((unsigned char)b[-1]))
                --b;
            p = *q ? q + 1 : q;
            if (b > a)
            {
                *item = a;
                *ilen = (size_t)(b - a);
                *pp = p;
                return true;
            }
        }
        *pp = p;
        return false;
    }

    // packs n slices into one block: [char *ptrs[n + 1]][string data...] //
    typedef struct rein__slice_t
    {
        const char *p;
        size_t n;
    } rein__slice_t;

    static char **rein__pack_slices(const rein__slice_t *sl, int n, size_t total)
    {
        if (n <= 0)
            return NULL;
        char **arr = (char **)REIN_MALLOC(sizeof(char *) * ((size_t)n + 1) + total);
        if (!arr)
            return NULL;
        char *dst = (char *)(arr + n + 1);
        for (int i = 0; i < n; ++i)
        {
            memcpy(dst, sl[i].p, sl[i].n);
            dst[sl[i].n] = '\0';
            arr[i] = dst;
            dst += sl[i].n + 1;
        }
        arr[n] = NULL;
        return arr;
    }

    char **rein_get_array(
        const rein_config_t *cfg, const char *section, const char *key, char delim, int *out_count)
    {
        if (out_count)
            *out_count = 0;
        const char *v = rein_get(cfg, section, key, NULL);
        if (!v)
            return NULL;

        int n = 0;
        size_t total = 0;
        const char *p = v, *it;
        size_t il;
        while (rein__next_item(&p, delim, &it, &il))
        {
            ++n;
            total += il + 1;
        }
        if (n == 0)
            return NULL;

        rein__slice_t *sl = (rein__slice_t *)REIN_MALLOC(sizeof(rein__slice_t) * (size_t)n);
        if (!sl)
            return NULL;
        p = v;
        for (int i = 0; i < n && rein__next_item(&p, delim, &it, &il); ++i)
        {
            sl[i].p = it;
            sl[i].n = il;
        }
        char **arr = rein__pack_slices(sl, n, total);
        REIN_FREE(sl);
        if (arr && out_count)
            *out_count = n;
        return arr;
    }

    void rein_array_free(char **arr)
    {
        REIN_FREE(arr);
    }

    int rein_get_float_array(const rein_config_t *cfg,
                             const char *section,
                             const char *key,
                             char delim,
                             float *out,
                             int max_out)
    {
        const char *v = rein_get(cfg, section, key, NULL);
        if (!v || !out)
            return 0;
        int count = 0;
        const char *p = v;
        while (*p && count < max_out)
        {
            while (*p == ' ' || *p == '\t')
                ++p;
            if (*p == '\0')
                break;
            char *end;
            float r = strtof(p, &end);
            if (end == p)
            {
                while (*p && *p != delim)
                    ++p;
            }
            else
            {
                out[count++] = r;
                p = end;
            }
            while (*p == ' ' || *p == '\t')
                ++p;
            if (*p == delim)
                ++p;
        }
        return count;
    }

    int rein_get_int_array(const rein_config_t *cfg,
                           const char *section,
                           const char *key,
                           char delim,
                           int *out,
                           int max_out)
    {
        const char *v = rein_get(cfg, section, key, NULL);
        if (!v || !out)
            return 0;
        int count = 0;
        const char *p = v;
        while (*p && count < max_out)
        {
            while (*p == ' ' || *p == '\t')
                ++p;
            if (*p == '\0')
                break;
            char *end;
            errno = 0;
            long r = strtol(p, &end, 10);
            if (end == p)
            {
                while (*p && *p != delim)
                    ++p;
            }
            else
            {
                if (errno != ERANGE && r >= INT_MIN && r <= INT_MAX)
                    out[count++] = (int)r;
                p = end;
            }
            while (*p == ' ' || *p == '\t')
                ++p;
            if (*p == delim)
                ++p;
        }
        return count;
    }

    // subkey helpers key[subkey] = value /
    static size_t rein__composed_len(const char *key, const char *const *levels, int n)
    {
        size_t len = strlen(key);
        for (int i = 0; i < n; ++i)
            len += strlen(levels[i]) + 2;
        return len;
    }

    static void rein__compose(char *dst, const char *key, const char *const *levels, int n)
    {
        size_t pos = strlen(key);
        memcpy(dst, key, pos);
        for (int i = 0; i < n; ++i)
        {
            size_t l = strlen(levels[i]);
            dst[pos++] = '[';
            memcpy(dst + pos, levels[i], l);
            pos += l;
            dst[pos++] = ']';
        }
        dst[pos] = '\0';
    }

    const char *rein_get_subkey(const rein_config_t *cfg,
                                const char *section,
                                const char *key,
                                const char *subkey,
                                const char *fallback)
    {
        if (!subkey)
            return fallback;
        const char *lv[1] = {subkey};
        return rein_get_subkey_multi(cfg, section, key, lv, 1, fallback);
    }

    char **
    rein_get_subkeys(const rein_config_t *cfg, const char *section, const char *key, int *out_count)
    {
        if (out_count)
            *out_count = 0;
        if (!cfg || !section || !key)
            return NULL;
        const rein_section_t *s = rein__find_section(cfg, section);
        if (!s)
            return NULL;

        size_t keylen = strlen(key);
        rein__slice_t *sl = NULL;
        int n = 0, cap = 0;
        size_t total = 0;

        for (int j = 0; j < s->entry_count; ++j)
        {
            const char *k = s->entries[j].key;
            size_t klen = strlen(k);
            if (klen > keylen + 1 && memcmp(k, key, keylen) == 0 && k[keylen] == '[' &&
                k[klen - 1] == ']')
            {
                const char *sub = k + keylen + 1;
                // first level only: hero[a][b] contributes "a" //
                size_t sublen = (size_t)(strchr(sub, ']') - sub);
                if (sublen >= 2 && sub[0] == '"' && sub[sublen - 1] == '"')
                {
                    ++sub;
                    sublen -= 2;
                }
                bool dup = false;
                for (int d = 0; d < n; ++d)
                    if (sl[d].n == sublen && memcmp(sl[d].p, sub, sublen) == 0)
                    {
                        dup = true;
                        break;
                    }
                if (dup)
                    continue;

                void *g = rein__grow(sl, n, &cap, sizeof(rein__slice_t));
                if (!g)
                {
                    REIN_FREE(sl);
                    return NULL;
                }
                sl = (rein__slice_t *)g;
                sl[n].p = sub;
                sl[n].n = sublen;
                ++n;
                total += sublen + 1;
            }
        }

        char **arr = rein__pack_slices(sl, n, total);
        REIN_FREE(sl);
        if (arr && out_count)
            *out_count = n;
        return arr;
    }

    // multi-level subkey helper ///////////////
    //    builds key[a][b][c] and looks it up //
    const char *rein_get_subkey_multi(const rein_config_t *cfg,
                                      const char *section,
                                      const char *key,
                                      const char *const *levels,
                                      int level_count,
                                      const char *fallback)
    {
        if (!cfg || !section || !key)
            return fallback;
        if (level_count < 0)
            level_count = 0;
        size_t len = rein__composed_len(key, levels, level_count);
        char sbuf[256]; // fast path only: longer keys go to the heap //
        char *composite = len < sizeof(sbuf) ? sbuf : (char *)REIN_MALLOC(len + 1);
        if (!composite)
            return fallback;
        rein__compose(composite, key, levels, level_count);
        const char *r = rein_get(cfg, section, composite, fallback);
        if (composite != sbuf)
            REIN_FREE(composite);
        return r;
    }

    static const char *rein__s(const char *s)
    {
        return s ? s : "";
    }

    // comments live on one line: a newline would turn the rest into live config //
    static void rein__oneline(char *s)
    {
        for (; s && *s; ++s)
            if (*s == '\n' || *s == '\r')
                *s = ' ';
    }

    // *dst = copy of src (NULL clears it). On out of memory the old value is kept. //
    static bool rein__str_set(char **dst, const char *src)
    {
        if (!src)
        {
            REIN_FREE(*dst);
            *dst = NULL;
            return true;
        }
        char *n = rein__dup(src);
        if (!n)
        {
            REIN_LOG("out of memory");
            return false;
        }
        REIN_FREE(*dst);
        *dst = n;
        return true;
    }

    static void rein__comment_set(char **dst, const char *src)
    {
        if (rein__str_set(dst, src))
            rein__oneline(*dst);
    }

    static int rein__doc_needs_quotes(const char *v)
    {
        if (!v || *v == '\0')
            return 1;
        size_t len = strlen(v);
        if (v[0] == ' ' || v[0] == '\t')
            return 1;
        if (v[len - 1] == ' ' || v[len - 1] == '\t')
            return 1;
        if (v[len - 1] == '\\')
            return 1; // would be read back as a line continuation //
        if (v[0] == '"')
            return 1;
        for (const char *p = v; *p; ++p)
            if (*p == '#' || *p == '=' || *p == ' ' || *p == '"' || (unsigned char)*p < 0x20 ||
                *p == 0x7f)
                return 1;
        return 0;
    }

    static void rein__doc_write_value(FILE *f, const char *v)
    {
        if (!rein__doc_needs_quotes(v))
        {
            fputs(v, f);
            return;
        }
        fputc('"', f);
        // a quoted string that starts with R( would be read as a raw block: spell the 'R' as \x52
        // //
        if (v[0] == 'R' && v[1] == '(')
        {
            fputs("\\x52", f);
            ++v;
        }
        for (; *v; ++v)
        {
            switch (*v)
            {
            case '"':
                fputs("\\\"", f);
                break;
            case '\\':
                fputs("\\\\", f);
                break;
            case '\n':
                fputs("\\n", f);
                break;
            case '\r':
                fputs("\\r", f);
                break;
            case '\t':
                fputs("\\t", f);
                break;
            default:
                if ((unsigned char)*v < 0x20 || *v == 0x7f)
                    fprintf(f, "\\x%02X", (unsigned)(unsigned char)*v);
                else
                    fputc(*v, f);
            }
        }
        fputc('"', f);
    }

    static void rein__doc_entry_free(rein_doc_entry_t *e)
    {
        REIN_FREE(e->key);
        REIN_FREE(e->value);
        REIN_FREE(e->comment);
    }

    static void rein__doc_section_free(rein_doc_section_t *s)
    {
        for (int i = 0; i < s->entry_count; ++i)
            rein__doc_entry_free(&s->entries[i]);
        REIN_FREE(s->entries);
        REIN_FREE(s->name);
        REIN_FREE(s->parent);
        REIN_FREE(s->comment);
    }

    static void rein__directive_free(rein_directive_t *d)
    {
        REIN_FREE(d->operand);
        REIN_FREE(d->value);
        REIN_FREE(d->comment);
    }

    // the returned pointer is only valid until the next section is added //
    static rein_doc_section_t *rein__doc_find_section(rein_document_t *doc, const char *name)
    {
        for (int i = 0; i < doc->section_count; ++i)
        {
            if (strcmp(rein__s(doc->sections[i].name), name) == 0)
            {
                return &doc->sections[i];
            }
        }
        return NULL;
    }

    static rein_doc_section_t *
    rein__doc_get_or_create_section(rein_document_t *doc, const char *name, const char *comment)
    {
        if (!doc || !name)
            return NULL;
        rein_doc_section_t *s = rein__doc_find_section(doc, name);
        if (s)
            return s;
        void *g = rein__grow(
            doc->sections, doc->section_count, &doc->section_cap, sizeof(rein_doc_section_t));
        if (!g)
        {
            REIN_LOG("out of memory");
            return NULL;
        }
        doc->sections = (rein_doc_section_t *)g;
        s = &doc->sections[doc->section_count];
        memset(s, 0, sizeof(*s));
        if (!rein__str_set(&s->name, name))
            return NULL;
        doc->section_count++;
        if (comment)
            rein__comment_set(&s->comment, comment);
        return s;
    }

    static rein_directive_t *rein__doc_new_directive(rein_document_t *doc,
                                                     rein_directive_kind_t kind)
    {
        void *g = rein__grow(
            doc->directives, doc->directive_count, &doc->directive_cap, sizeof(rein_directive_t));
        if (!g)
        {
            REIN_LOG("out of memory");
            return NULL;
        }
        doc->directives = (rein_directive_t *)g;
        rein_directive_t *d = &doc->directives[doc->directive_count++];
        memset(d, 0, sizeof(*d));
        d->kind = kind;
        return d;
    }

    void rein_doc_clear(rein_document_t *doc)
    {
        if (!doc)
            return;
        for (int i = 0; i < doc->directive_count; ++i)
            rein__directive_free(&doc->directives[i]);
        REIN_FREE(doc->directives);
        for (int i = 0; i < doc->section_count; ++i)
            rein__doc_section_free(&doc->sections[i]);
        REIN_FREE(doc->sections);
        REIN_FREE(doc->path);
        memset(doc, 0, sizeof(*doc));
    }

    void rein_doc_init(rein_document_t *doc, const char *path)
    {
        memset(doc, 0, sizeof(*doc));
        if (path)
            rein__str_set(&doc->path, path);
    }

    rein_document_t *rein_doc_create_new_config(const char *path, bool usage_async)
    {
        rein_document_t *doc = (rein_document_t *)REIN_CALLOC(1, sizeof(rein_document_t));
        if (!doc)
        {
            REIN_LOG("out of memory");
            return NULL;
        }
        if (path)
            rein__str_set(&doc->path, path);
        doc->usage_async = usage_async;
        return doc;
    }

    void rein_doc_free(rein_document_t *doc)
    {
        if (!doc)
            return;
        rein_doc_clear(doc);
        REIN_FREE(doc);
    }

    void rein_doc_add_include(rein_document_t *doc, const char *inc_path, const char *comment)
    {
        if (!doc)
            return;
        rein_directive_t *d = rein__doc_new_directive(doc, REIN_DIR_INCLUDE);
        if (!d)
            return;
        if (inc_path)
            rein__str_set(&d->value, inc_path);
        if (comment)
            rein__comment_set(&d->comment, comment);
    }

    void rein_doc_add_global_var(rein_document_t *doc,
                                 const char *name,
                                 const char *value,
                                 const char *comment)
    {
        if (!doc || !name)
            return;
        for (int i = 0; i < doc->directive_count; ++i)
        {
            if (doc->directives[i].kind == REIN_DIR_SET &&
                strcmp(rein__s(doc->directives[i].operand), name) == 0)
            {
                if (value)
                    rein__str_set(&doc->directives[i].value, value);
                if (comment)
                    rein__comment_set(&doc->directives[i].comment, comment);
                return;
            }
        }
        rein_directive_t *d = rein__doc_new_directive(doc, REIN_DIR_SET);
        if (!d)
            return;
        rein__str_set(&d->operand, name);
        if (value)
            rein__str_set(&d->value, value);
        if (comment)
            rein__comment_set(&d->comment, comment);
    }

    void rein_doc_add_comment(rein_document_t *doc, const char *text)
    {
        if (!doc)
            return;
        rein_directive_t *d = rein__doc_new_directive(doc, REIN_DIR_COMMENT);
        if (!d)
            return;
        if (text)
            rein__comment_set(&d->operand, text);
    }

    void rein_doc_add_blank(rein_document_t *doc)
    {
        if (!doc)
            return;
        rein__doc_new_directive(doc, REIN_DIR_BLANK);
    }

    void rein_doc_add_section(rein_document_t *doc, const char *name, const char *comment)
    {
        rein__doc_get_or_create_section(doc, name, comment);
    }

    void rein_doc_set_section_parent(rein_document_t *doc, const char *section, const char *parent)
    {
        rein_doc_section_t *s = rein__doc_get_or_create_section(doc, section, NULL);
        if (!s)
            return;
        rein__str_set(&s->parent, (parent && parent[0]) ? parent : NULL);
    }

    void rein_doc_add_value(rein_document_t *doc,
                            const char *section,
                            const char *key,
                            const char *value,
                            const char *comment)
    {
        if (!key)
            return;
        rein_doc_section_t *sec = rein__doc_get_or_create_section(doc, section, NULL);
        if (!sec)
            return;
        for (int i = 0; i < sec->entry_count; ++i)
        {
            if (strcmp(rein__s(sec->entries[i].key), key) == 0)
            {
                if (value)
                    rein__str_set(&sec->entries[i].value, value);
                if (comment)
                    rein__comment_set(&sec->entries[i].comment, comment);
                return;
            }
        }
        void *g =
            rein__grow(sec->entries, sec->entry_count, &sec->entry_cap, sizeof(rein_doc_entry_t));
        if (!g)
        {
            REIN_LOG("out of memory");
            return;
        }
        sec->entries = (rein_doc_entry_t *)g;
        rein_doc_entry_t *e = &sec->entries[sec->entry_count];
        memset(e, 0, sizeof(*e));
        if (!rein__str_set(&e->key, key))
            return;
        if (value)
            rein__str_set(&e->value, value);
        if (comment)
            rein__comment_set(&e->comment, comment);
        sec->entry_count++;
    }

    void rein_doc_remove_value(rein_document_t *doc, const char *section, const char *key)
    {
        if (!doc || !section || !key)
            return;
        rein_doc_section_t *sec = rein__doc_find_section(doc, section);
        if (!sec)
            return;
        for (int i = 0; i < sec->entry_count; ++i)
        {
            if (strcmp(rein__s(sec->entries[i].key), key) == 0)
            {
                rein__doc_entry_free(&sec->entries[i]);
                memmove(&sec->entries[i],
                        &sec->entries[i + 1],
                        (size_t)(sec->entry_count - i - 1) * sizeof(rein_doc_entry_t));
                sec->entry_count--;
                return;
            }
        }
    }

    void rein_doc_remove_section(rein_document_t *doc, const char *name)
    {
        if (!doc || !name)
            return;
        for (int i = 0; i < doc->section_count; ++i)
        {
            if (strcmp(rein__s(doc->sections[i].name), name) == 0)
            {
                rein__doc_section_free(&doc->sections[i]);
                memmove(&doc->sections[i],
                        &doc->sections[i + 1],
                        (size_t)(doc->section_count - i - 1) * sizeof(rein_doc_section_t));
                doc->section_count--;
                return;
            }
        }
    }

    // writes the whole document to an open stream //
    static int rein__doc_write_stream(const rein_document_t *doc, FILE *f)
    {
        for (int i = 0; i < doc->directive_count; ++i)
        {
            const rein_directive_t *d = &doc->directives[i];
            switch (d->kind)
            {
            case REIN_DIR_BLANK:
                fprintf(f, "\n");
                break;
            case REIN_DIR_COMMENT:
                fprintf(f, "# %s\n", rein__s(d->operand));
                break;
            case REIN_DIR_INCLUDE:
                fprintf(f, "@include \"%s\"", rein__s(d->value));
                if (d->comment && d->comment[0])
                    fprintf(f, "  # %s", d->comment);
                fputc('\n', f);
                break;
            case REIN_DIR_SET:
                fprintf(f, "@set %s = ", rein__s(d->operand));
                rein__doc_write_value(f, rein__s(d->value));
                if (d->comment && d->comment[0])
                    fprintf(f, "  # %s", d->comment);
                fputc('\n', f);
                break;
            }
        }

        if (doc->directive_count > 0 && doc->section_count > 0 &&
            doc->directives[doc->directive_count - 1].kind != REIN_DIR_BLANK)
        {
            fprintf(f, "\n");
        }

        for (int si = 0; si < doc->section_count; ++si)
        {
            const rein_doc_section_t *sec = &doc->sections[si];
            if (sec->comment && sec->comment[0])
                fprintf(f, "# %s\n", sec->comment);
            if (sec->parent && sec->parent[0])
                fprintf(f, "[%s : [%s]]\n", rein__s(sec->name), sec->parent);
            else
                fprintf(f, "[%s]\n", rein__s(sec->name));
            for (int ki = 0; ki < sec->entry_count; ++ki)
            {
                const rein_doc_entry_t *e = &sec->entries[ki];
                fprintf(f, "%s = ", rein__s(e->key));
                rein__doc_write_value(f, rein__s(e->value));
                if (e->comment && e->comment[0])
                    fprintf(f, "  # %s", e->comment);
                fputc('\n', f);
            }
            if (si + 1 < doc->section_count)
                fprintf(f, "\n");
        }
        return !ferror(f);
    }

    static unsigned long rein__pid(void)
    {
#if defined(REIN_HAS_MMAP)
        return (unsigned long)getpid();
#elif defined(REIN_HAS_WIN_MMAP)
        return (unsigned long)GetCurrentProcessId();
#else
        return 0;
#endif
    }

    static void rein__sync_dir(const char *file_path)
    {
#if defined(REIN_HAS_MMAP)
        size_t n = strlen(file_path);
        char *dir = (char *)REIN_MALLOC(n + 2);
        if (!dir)
            return;
        memcpy(dir, file_path, n + 1);
        char *slash = strrchr(dir, '/');
        if (!slash)
        {
            dir[0] = '.';
            dir[1] = '\0';
        }
        else if (slash == dir)
        {
            dir[1] = '\0';
        }
        else
        {
            *slash = '\0';
        }
        int fd = open(dir, O_RDONLY);
        if (fd >= 0)
        {
            fsync(fd);
            close(fd);
        }
        REIN_FREE(dir);
#else
        (void)file_path;
#endif
    }

    int rein_doc_save_as(const rein_document_t *doc, const char *path)
    {
        if (!doc || !path || !*path)
        {
            REIN_LOG("no path to save to");
            return 0;
        }

        char *target = NULL;
#if defined(REIN_HAS_MMAP)
        char *resolved = realpath(path, NULL); // NULL while the file does not exist yet //
        if (resolved)
        {
            // realpath uses the libc heap, so copy into ours and use plain free //
            target = rein__dup(resolved);
            free(resolved);
            if (!target)
            {
                REIN_LOG("out of memory");
                return 0;
            }
        }
#endif
        const char *dest = target ? target : path;
        size_t tmp_cap = strlen(dest) + 64;
        char *tmp = (char *)REIN_MALLOC(tmp_cap);
        if (!tmp)
        {
            REIN_FREE(target);
            REIN_LOG("out of memory");
            return 0;
        }

        static unsigned counter = 0;
        FILE *f = NULL;
        for (int attempt = 0; attempt < 64 && !f; ++attempt)
        {
            snprintf(tmp, tmp_cap, "%s.tmp.%lu.%u", dest, rein__pid(), counter++);
            f = fopen(tmp, "wx");
            if (!f && errno == EINVAL)
                f = fopen(tmp, "w");
            if (!f && errno != EEXIST)
                break;
        }
        if (!f)
        {
            REIN_LOG("failed to create a temporary file next to: %s", dest);
            REIN_FREE(tmp);
            REIN_FREE(target);
            return 0;
        }

        int ok = rein__doc_write_stream(doc, f);
        if (fflush(f) != 0)
            ok = 0;
#if defined(REIN_HAS_MMAP)
        if (ok && fsync(fileno(f)) != 0)
            ok = 0;
#elif defined(REIN_HAS_WIN_MMAP)
        if (ok && _commit(_fileno(f)) != 0)
            ok = 0;
#endif
        if (fclose(f) != 0)
            ok = 0;

#if defined(REIN_HAS_MMAP)
        if (ok)
        {
            struct stat st;
            if (stat(dest, &st) == 0)
                chmod(tmp, st.st_mode & 07777);
        }
#endif
#if defined(REIN_HAS_WIN_MMAP)
        if (ok && !MoveFileExA(tmp, dest, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            ok = 0;
#else
        if (ok && rename(tmp, dest) != 0)
            ok = 0;
#endif

        if (!ok)
        {
            remove(tmp);
            REIN_LOG("failed to save %s (the previous file is untouched)", dest);
        }
        else
            rein__sync_dir(dest);

        REIN_FREE(tmp);
        REIN_FREE(target);
        return ok;
    }

    int rein_doc_save(const rein_document_t *doc)
    {
        return rein_doc_save_as(doc, doc ? doc->path : NULL);
    }

    static char *rein__doc_decode(char *val)
    {
        bool quoted;
        char *v = rein__unquote(val, &quoted);
        if (!quoted)
            return v;
        char *w = v;
        for (char *r = v; *r;)
        {
            if (*r == '\\' && r[1])
            {
                char e;
                size_t used = rein__decode_escape(r, &e);
                if (used)
                {
                    *w++ = e;
                    r += used;
                    continue;
                }
            }
            *w++ = *r++;
        }
        *w = '\0';
        return v;
    }

    static char *rein__doc_readline(FILE *f, rein_buf_t *buf)
    {
        rein__buf_clear(buf);
        char chunk[512];
        bool got = false;
        while (fgets(chunk, (int)sizeof(chunk), f))
        {
            got = true;
            size_t n = strlen(chunk);
            rein__buf_addn(buf, chunk, n);
            if (n > 0 && chunk[n - 1] == '\n')
                break;
        }
        if (!got || buf->failed)
            return NULL;
        while (buf->len > 0 && (buf->d[buf->len - 1] == '\n' || buf->d[buf->len - 1] == '\r'))
            buf->d[--buf->len] = '\0';
        return buf->d;
    }

    int rein_doc_load(rein_document_t *doc, const char *path)
    {
        if (!doc || !path)
            return 0;
        char *path_copy = rein__dup(path);
        if (!path_copy)
        {
            REIN_LOG("out of memory");
            return 0;
        }
        rein_doc_clear(doc);
        doc->path = path_copy;

        FILE *f = fopen(path_copy, "r");
        if (!f)
        {
            REIN_LOG("failed to open: %s", path_copy);
            return 0;
        }

        rein_buf_t line = {0, 0, 0, false};
        rein_buf_t more = {0, 0, 0, false};
        rein_buf_t acc = {0, 0, 0, false};
        rein_buf_t current_section = {0, 0, 0, false};
        int in_header = 1;
        int first_line = 1;
        int warned_hoist = 0;

        char *rawline;
        while ((rawline = rein__doc_readline(f, &line)) != NULL)
        {
            char *ln = rawline;
            if (first_line)
            {
                first_line = 0;
                if ((unsigned char)ln[0] == 0xEF && (unsigned char)ln[1] == 0xBB &&
                    (unsigned char)ln[2] == 0xBF)
                    ln += 3;
            }

            char *clean = rein__trim_inplace(ln);
            if (*clean == '\0')
            {
                if (in_header)
                    rein_doc_add_blank(doc);
                continue;
            }
            if (clean[0] == '#')
            {
                if (in_header)
                    rein_doc_add_comment(doc, rein__trim_inplace(clean + 1));
                continue;
            }
            rein__strip_comment(clean);
            clean = rein__trim_inplace(clean);
            if (*clean == '\0')
                continue;

            if (strncmp(clean, "@include", 8) == 0)
            {
                char *inc = rein__strip_quotes(rein__trim_inplace(clean + 8));
                if (!in_header && !warned_hoist)
                {
                    warned_hoist = 1;
                    REIN_LOG("@include/@set after the first section are moved above it "
                             "on save: %s",
                             path_copy);
                }
                rein_doc_add_include(doc, inc, NULL);
                continue;
            }
            if (strncmp(clean, "@set", 4) == 0 && (clean[4] == ' ' || clean[4] == '\t'))
            {
                char *rest = rein__trim_inplace(clean + 4);
                char *eq = strchr(rest, '=');
                if (eq)
                {
                    *eq = '\0';
                    char *name = rein__trim_inplace(rest);
                    char *val = rein__doc_decode(rein__trim_inplace(eq + 1));
                    if (!in_header && !warned_hoist)
                    {
                        warned_hoist = 1;
                        REIN_LOG("@include/@set after the first section are moved "
                                 "above it on save: %s",
                                 path_copy);
                    }
                    rein_doc_add_global_var(doc, name, val, NULL);
                }
                continue;
            }
            size_t clen = strlen(clean);
            if (clean[0] == '[' && clean[clen - 1] == ']')
            {
                in_header = 0;
                clean[clen - 1] = '\0';
                char *sec_name, *parent_name;
                rein__split_header(rein__trim_inplace(clean + 1), &sec_name, &parent_name);
                rein__buf_setstr(&current_section, sec_name);
                rein_doc_add_section(doc, rein__buf_str(&current_section), NULL);
                if (parent_name && parent_name[0])
                    rein_doc_set_section_parent(doc, rein__buf_str(&current_section), parent_name);
                continue;
            }
            char *eq = strchr(clean, '=');
            if (!eq)
                continue;

            *eq = '\0';
            char *key = rein__trim_inplace(clean);
            char *val = rein__trim_inplace(eq + 1);
            rein__buf_clear(&acc);

            if (strncmp(val, "\"R(", 3) == 0)
            {
                // raw block, possibly spanning lines //
                char *end = strstr(val + 3, ")R\"");
                if (end)
                {
                    *end = '\0';
                    rein__buf_addn(&acc, val + 3, strlen(val + 3));
                }
                else
                {
                    rein__buf_addn(&acc, val + 3, strlen(val + 3));
                    rein__buf_addc(&acc, '\n');
                    while (rein__doc_readline(f, &more))
                    {
                        char *e2 = strstr(more.d, ")R\"");
                        if (e2)
                        {
                            *e2 = '\0';
                            rein__buf_addn(&acc, more.d, strlen(more.d));
                            break;
                        }
                        rein__buf_addn(&acc, more.d, more.len);
                        rein__buf_addc(&acc, '\n');
                    }
                }
                val = (char *)rein__buf_str(&acc);
            }
            else
            {
                size_t vl = strlen(val);
                if (vl > 0 && val[vl - 1] == '\\')
                {
                    // backslash continuation //
                    val[vl - 1] = '\0';
                    char *first = rein__trim_inplace(val);
                    rein__buf_addn(&acc, first, strlen(first));
                    int continues = 1;
                    while (continues && rein__doc_readline(f, &more))
                    {
                        rein__strip_comment(more.d);
                        char *piece = rein__trim_inplace(more.d);
                        size_t pl = strlen(piece);
                        continues = (pl > 0 && piece[pl - 1] == '\\');
                        if (continues)
                            piece[pl - 1] = '\0';
                        rein__buf_addc(&acc, ' ');
                        char *pt = rein__trim_inplace(piece);
                        rein__buf_addn(&acc, pt, strlen(pt));
                    }
                    val = rein__doc_decode(rein__trim_inplace((char *)rein__buf_str(&acc)));
                }
                else
                    val = rein__doc_decode(val);
            }

            // keys before the first section belong to the implicit "Default" section, as in the
            // parser //
            if (current_section.len == 0)
            {
                in_header = 0;
                rein__buf_setstr(&current_section, "Default");
                rein_doc_add_section(doc, "Default", NULL);
            }
            rein_doc_add_value(doc, rein__buf_str(&current_section), key, val, NULL);
        }

        int ok = !(line.failed || more.failed || acc.failed || current_section.failed);
        if (!ok)
            REIN_LOG("out of memory loading: %s", path_copy);

        rein__buf_free(&line);
        rein__buf_free(&more);
        rein__buf_free(&acc);
        rein__buf_free(&current_section);
        fclose(f);
        return ok;
    }

    // "He who has a why to live can bear almost any how." - Friedrich Nietzsche //
    void rein_doc_add_subkey_multi_value(rein_document_t *doc,
                                         const char *section,
                                         const char *key,
                                         const char *const *levels,
                                         int level_count,
                                         const char *value,
                                         const char *comment)
    {
        if (!key)
            return;
        if (level_count < 0)
            level_count = 0;
        size_t len = rein__composed_len(key, levels, level_count);
        char *composite = (char *)REIN_MALLOC(len + 1);
        if (!composite)
        {
            REIN_LOG("out of memory");
            return;
        }
        rein__compose(composite, key, levels, level_count);
        rein_doc_add_value(doc, section, composite, value, comment);
        REIN_FREE(composite);
    }

    void rein_doc_add_subkey_value(rein_document_t *doc,
                                   const char *section,
                                   const char *key,
                                   const char *subkey,
                                   const char *value,
                                   const char *comment)
    {
        if (!subkey)
            return;
        const char *lv[1] = {subkey};
        rein_doc_add_subkey_multi_value(doc, section, key, lv, 1, value, comment);
    }

    void rein_doc_remove_subkey_value(rein_document_t *doc,
                                      const char *section,
                                      const char *key,
                                      const char *subkey)
    {
        if (!key || !subkey)
            return;
        const char *lv[1] = {subkey};
        size_t len = rein__composed_len(key, lv, 1);
        char *composite = (char *)REIN_MALLOC(len + 1);
        if (!composite)
            return;
        rein__compose(composite, key, lv, 1);
        rein_doc_remove_value(doc, section, composite);
        REIN_FREE(composite);
    }

#endif

#ifdef __cplusplus
}
#endif

#endif

//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// BSD 2-Clause License                                                                                                                                             //
//                                                                                                                                                                  //
// Copyright (c) 2026, Fepsid                                                                                                                                       // 
//                                                                                                                                                                  //
// Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:                   //
// Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.                                     //
// Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation              //
//  and/or other materials provided with the distribution.                                                                                                          //
//                                                                                                                                                                  //
// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,                //
// THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS            //
// BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE           //
// GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,//
// OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.               //
//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////