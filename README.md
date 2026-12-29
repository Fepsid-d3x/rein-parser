# REIN_Parser

![C](https://img.shields.io/badge/C-11-blue) [![CLUT](https://img.shields.io/badge/tests-CLUT-green)](tests/)

---

Single-header `.ini`-style config parser for C11.

REIN (RabbitEngine INI) is a small, practical take on the classic `.ini` format. Instead of hand-rolling string parsing for every config you ship, you describe sections and key/value pairs in a `.rein` file and load them at runtime - sections can inherit from one another, values can reference variables or other keys, and typed getters convert on read

```rein
@set accent = "blue"

[Player]
name  = Hero
speed = 8.5
color = ${accent}
```

---

## Features

- **Sections** - `[SectionName]`, including **inheritance** via `[Child : [Parent]]`
- **Typed getters** - values are stored as strings; `rein_get_int / float / bool` and the array getters convert on read and return your fallback if the value is missing or can't be parsed (a numeric prefix is accepted - `1.2.3` reads as `1` - but an out-of-range integer falls back)
- **Variables** - `@set VAR = value` and substitution via `${Section.key}` or `${VAR}`
- **System env access** - `${SYSENV:VAR}` always reads from the OS, never from `@set`
- **`@include`** - split a config across multiple files (recursive, depth-limited)
- **Subkeys** - `key[subkey] = value` and multi-level `key[a][b] = value`, with dedicated getters
- **Multi-line values** - trailing `\` continuation, or raw blocks via `"R( ... )R"`
- **Escapes** - `\"` `\\` `\n` `\t` `\r` `\xHH` inside quoted values, `$$` for a literal `$`
- **Async parsing** - background-thread loading via the `usage_async` flag (pthreads / Win32 threads)
- **Writer API** - build, load and edit configs programmatically
- **No size limits** - sections, keys, values and lines grow on demand; strings live in one arena and are freed together
- **No dependencies** - mmap-based reads, plain C11 and the standard library

---

## Setup

Define the implementation macro in **exactly one** `.c` file, then include the header. Everywhere else, just include it. Link pthreads on Unix (`-pthread`).

```c
#define REIN_IMPLEMENTATION
#include "rein.h"
```

```sh
cc -std=c11 -pthread main.c -o app
```

---

## Examples

### Loading a file

`rein_alloc` gives you a zero-initialised config (or `NULL` if out of memory), `rein_parse` fills it (returns `0` on failure, including out of memory), and `rein_destroy` frees it. Strings returned by `rein_get`, `rein_get_subkey` and `rein_get_subkey_multi` point into the config and stay valid until `rein_destroy` / `rein_free` (or the next `rein_parse` on the same config, which drops the old contents).

A config can also live on the stack or inside your own struct: zero-initialise it (`rein_config_t cfg = {0};`) and release it with `rein_free(&cfg)`.

```c
rein_config_t *cfg = rein_alloc();

if (!cfg) return;

if (!rein_parse(cfg, "example.rein", false))
{
    printf("failed to parse example.rein\n");
    rein_destroy(cfg);
    return;
}

// ... read values ... //

rein_destroy(cfg);
```

### Reading values

Direct lookups, with a safe fallback if the key is missing:

```c
const char *name = rein_get(cfg, "App", "name", "unknown");
int    port      = rein_get_int(cfg, "Server", "port", 8080);
float  timeout   = rein_get_float(cfg, "Server", "timeout", 5.0f);
int    debug     = rein_get_bool(cfg, "App", "debug", 0);   // true / yes / 1, false / no / 0 (any case)
```

Array getters split a value on a delimiter. A single value such as `port = 9000` is simply a one-element array.

The numeric getters write into a buffer you provide (at most `max_out` items) and return how many were read:

```c
float backoff[8];
int n = rein_get_float_array(cfg, "Server", "backoff_times", ';', backoff, 8);
```

`rein_get_array` returns a NULL-terminated `char **` (one block from `REIN_MALLOC`) with every item trimmed and empty items dropped. It returns `NULL` if there is nothing to return. Release it with `rein_array_free`:

```c
int t = 0;
char **tags = rein_get_array(cfg, "App", "tags", ';', &t);   // out_count may be NULL
for (int i = 0; i < t; ++i)
    puts(tags[i]);
rein_array_free(tags);                                        // NULL is fine
```

### Comments and quoting

`#` starts a comment, so values that contain `#` (hex colors, for example) **must be quoted**:

```rein
accent = "#89b4fa"     # kept
broken = #89b4fa       # value is empty - everything after # is a comment
```

### Escapes

Inside a double-quoted value these backslash escapes are decoded:

| Escape | Result |
|---|---|
| `\"` | a double quote (it does **not** end the string or start a comment) |
| `\\` | a backslash |
| `\n` `\t` `\r` | newline, tab, carriage return |
| `\xHH` | the byte with hex value `HH` (two digits, not `00`), e.g. `\x1b` for ESC |

```rein
title  = "say \"hi\" # not a comment"
path   = "C:\\Games\\Rein\\"          # C:\Games\Rein\
banner = "line 1\nline 2"
```

Anything else that follows a backslash is not an escape and is kept as it is, so `"C:\dir\file"` still reads as written.

- **Unquoted values and raw blocks have no backslash escapes.** A backslash is an ordinary character there (`a = C:\temp\new` is literal), except a trailing `\` on an unquoted line, which continues the value on the next line. Use a raw block `"R( ... )R"` when you want text with many backslashes and no escaping at all.
- **`$$` is a literal `$`** in every kind of value, including unquoted ones and raw blocks, so `$${HOME}` reads as the text `${HOME}` instead of being expanded.
- Expanded variables are inserted verbatim: a `${VAR}` whose value contains `\n` or `$$` is not decoded a second time.

> **Upgrading from an older version:** quoted values were previously taken literally. `"C:\new"` now contains a newline, and `$$` used to be two dollar signs. Write `"C:\\new"`, use a raw block or drop the quotes. A value such as `"C:\dir\"` (closing quote right after a backslash) is still read as before, but write it as `"C:\\dir\\"`.

### Variables, includes, and env vars

`colors.rein`:
```rein
[Colors]
red = 225; 0; 0; 1
```

`example.rein`:
```rein
@include "colors.rein"     # path is relative to the including file

@set PROJECT_NAME = "My Awesome App"
@set VERSION      = 1.4.2

[App]
name       = ${PROJECT_NAME}
full_name  = ${PROJECT_NAME} v${VERSION}
color_name = ${Colors.red}

# ${SYSENV:HOME} always reads from the OS - never from @set
home_dir   = ${SYSENV:HOME}
```

`${VAR}` checks `@set` first and falls back to the OS environment. `${Section.key}` only sees keys that were parsed above it (keys inherited from a parent section count). The **last** dot splits section from key, so `${a.b.key}` reads `key` from section `a.b`. An unknown variable expands to an empty string and prints a warning to `stderr`.

`@include` paths are relative to the including file; absolute paths are used as they are. If an included file can't be opened, `rein_parse` returns `0` (everything else is still loaded). A UTF-8 byte order mark at the start of a file is ignored. Lines can be of any length.

### Section inheritance

A child section pulls in every key from its parent and overrides only what it needs. Chains (`A <- B <- C`) work whatever the declaration order; cycles and unknown parents are reported on `stderr` and ignored:

```rein
[Character]
name   = none
health = 100
speed  = 5.0
level  = 1

[Player : [Character]]
name  = Hero
speed = 8.5

[Enemy : [Character]]
name   = Goblin
health = 40
```

```c
int   player_health = rein_get_int(cfg, "Player", "health", 0);     // 100, inherited
float player_speed  = rein_get_float(cfg, "Player", "speed", 0);    // 8.5, overridden
```

### Subkeys

Useful for grouped data like animation frames:

```rein
[Animation]
animation["idle"] = 0; 64; 4; 16; 16; true
animation["run"]  = 0; 16; 6; 16; 16; true

[Stats]
hero[warrior][hp] = 120
```

```c
const char *idle = rein_get_subkey(cfg, "Animation", "animation", "idle", "");

int    count = 0;
char **names = rein_get_subkeys(cfg, "Animation", "animation", &count);   // "idle", "run"
// ... use names[0 .. count-1] ... //
rein_array_free(names);

// multi-level: hero[warrior][hp] //
const char *levels[] = { "warrior", "hp" };
const char *hp = rein_get_subkey_multi(cfg, "Stats", "hero", levels, 2, "0");
```

Quotes around a subkey are optional - `animation["idle"]` and `animation[idle]` are the same key. `rein_get_subkeys` returns the distinct first-level subkeys (a `NULL`-terminated array, same ownership rules as `rein_get_array`): `hero[warrior][hp]` and `hero[warrior][mp]` both contribute `warrior`.

### Async loading

```c
rein_config_t *cfg = rein_alloc();
rein_parse(cfg, "big_config.rein", true);   // returns immediately

init_renderer();
load_textures();

if (!rein_wait(cfg)) puts("load failed");   // block until parsing is done
int w = rein_get_int(cfg, "Window", "width", 1280);

rein_destroy(cfg);
```

Always call `rein_wait` before reading values. It is safe to call on a synchronous parse and safe to call more than once, and it returns `1` if the parse succeeded or `0` if it failed (for an async parse `rein_parse` itself only reports that the worker started). `rein_destroy` waits for a running parse on its own.

### Writer API

Build a config from scratch and save it back out:

```c
rein_document_t *doc = rein_doc_create_new_config("generated.rein", false);
if (!doc) return;

rein_doc_add_comment(doc, "auto-generated config");
rein_doc_add_global_var(doc, "VERSION", "1.0.0", "");
rein_doc_add_section(doc, "App", "");
rein_doc_add_value(doc, "App", "name", "My App", "");
rein_doc_add_value(doc, "App", "version", "${VERSION}", "");

rein_doc_save(doc);
rein_doc_free(doc);
```

The last argument of the `add_*` functions is an optional trailing comment (`""` or `NULL` for none). The `add_*` / `remove_*` functions return nothing; on out of memory they print a message to `stderr` and leave the document unchanged. Values containing spaces, `#` or `=` are quoted automatically.

You can also load an existing file and edit it in place with `rein_doc_load` / `rein_doc_remove_value` / `rein_doc_remove_section`, then `rein_doc_save` or `rein_doc_save_as`. `rein_doc_load` fills a `rein_document_t` that is either zero-initialised (`rein_document_t doc = {0};`) or set up with `rein_doc_init`, and replaces its previous contents. Release such a document with `rein_doc_clear` (`rein_doc_free` is for documents created by `rein_doc_create_new_config`). It keeps only header comments and blank lines - trailing comments on values and sections are dropped. It reads continuation lines, raw blocks, `[Child : [Parent]]` and keys of the implicit `Default` section; `@set` / `@include` that appear after the first section are moved above it on save (a warning is printed). Values are quoted and escaped as needed (`\"`, `\\`, `\n`, `\t`, `\r`, `\xHH`), so **any text round-trips**; `${...}` inside a value stays live - write `$$` for a literal dollar sign. Saving is **atomic**: the file is written to a temporary file next to the target (`<file>.tmp.<pid>.<n>`), flushed to disk and renamed over the target, so a failed or interrupted save leaves the old file untouched. Symlinks are followed and the mode of an existing file is kept.

---

## API Reference

All functions live in `rein.h`. Define `REIN_IMPLEMENTATION` in one translation unit and link with `-pthread` on Unix.

### Reading

| Function | Returns |
|---|---|
| `rein_alloc()` / `rein_destroy(cfg)` | allocate (`NULL` on out of memory) / free a `rein_config_t` |
| `rein_free(cfg)` | free everything a config owns and reset it to empty (for zero-initialised configs on the stack); waits for a running async parse |
| `rein_parse(cfg, path, usage_async)` | `1` on success, `0` on failure (with `usage_async`: `1` once the worker has started) |
| `rein_wait(cfg)` | blocks until an async parse is done; `1` if the parse succeeded, `0` if it failed |
| `rein_get(cfg, section, key, fallback)` | `const char *` |
| `rein_get_int / rein_get_float / rein_get_bool` | `int / float / int` (fallback on missing or unparsable value; `rein_get_bool` is case-insensitive) |
| `rein_get_array(cfg, section, key, delim, &count)` | `char **`, NULL-terminated, `NULL` if empty; free with `rein_array_free` |
| `rein_array_free(arr)` | free an array from `rein_get_array` / `rein_get_subkeys` |
| `rein_get_int_array / rein_get_float_array(cfg, section, key, delim, out, max_out)` | element count, `out` is your `int* / float*` buffer |
| `rein_get_subkey(cfg, section, key, subkey, fallback)` | `const char *` |
| `rein_get_subkeys(cfg, section, key, &count)` | `char **` of first-level subkeys, `NULL` if none; free with `rein_array_free` |
| `rein_get_subkey_multi(cfg, section, key, levels, level_count, fallback)` | `const char *` |

### Writer

| Function | Purpose |
|---|---|
| `rein_doc_create_new_config(path, usage_async)` | heap-allocate a new document |
| `rein_doc_init(doc, path)` | initialise a document you allocated yourself (stack or struct member) |
| `rein_doc_clear(doc)` | free everything a document owns and reset it to empty |
| `rein_doc_add_comment / rein_doc_add_blank` | header comment / blank line |
| `rein_doc_add_include(doc, path, comment)` | `@include "path"` |
| `rein_doc_add_global_var(doc, name, value, comment)` | `@set name = value` |
| `rein_doc_add_section(doc, name, comment)` | `[name]` |
| `rein_doc_add_value(doc, section, key, value, comment)` | `key = value` (overwrites an existing key) |
| `rein_doc_add_subkey_value / rein_doc_add_subkey_multi_value` | `key[sub] = value` / `key[a][b] = value` |
| `rein_doc_remove_value / rein_doc_remove_subkey_value / rein_doc_remove_section` | removal |
| `rein_doc_set_section_parent(doc, section, parent)` | write the section as `[section : [parent]]` |
| `rein_doc_save(doc)` / `rein_doc_save_as(doc, path)` | write to file, `1` on success |
| `rein_doc_load(doc, path)` | load an existing file for editing |
| `rein_doc_free(doc)` | `rein_doc_clear` + `REIN_FREE`, for documents from `rein_doc_create_new_config` |

### Custom allocators and logging

You can plug in your own allocator and logger. Define the macros before including `rein.h` in the file that has `REIN_IMPLEMENTATION`:

```c
#include "my_alloc.h"   // declares my_malloc, my_realloc, my_free, my_log

#define REIN_MALLOC(size)     my_malloc(size)
#define REIN_REALLOC(p, size) my_realloc((p), (size))
#define REIN_FREE(p)          my_free(p)
#define REIN_LOG(...)         my_log(__VA_ARGS__)

#define REIN_IMPLEMENTATION
#include "rein.h"
```

| Macro | Default | Notes |
|---|---|---|
| `REIN_MALLOC(size)` | `malloc` | returns `NULL` on failure |
| `REIN_CALLOC(n, size)` | `calloc` | optional: if only `REIN_MALLOC` is replaced, it is `REIN_MALLOC` + `memset` |
| `REIN_REALLOC(p, size)` | `realloc` | must accept `p == NULL` |
| `REIN_FREE(p)` | `free` | must accept `NULL` |
| `REIN_LOG(fmt, ...)` | `stderr` with a `[rein]: ` prefix | `printf`-style, messages have no trailing newline |

- Replace `REIN_MALLOC`, `REIN_REALLOC` and `REIN_FREE` together: a block from one heap must not be freed by another.
- With `usage_async` the hooks are called from the worker thread, so they must be thread-safe.
- Free library results with the library (`rein_array_free`, `rein_destroy`, `rein_doc_free`), not with `free`.
- On Unix, saving calls `realpath`, which allocates with the libc `malloc` internally; that block is released right away with `free`.
- To silence the library: `#define REIN_LOG(...) ((void)0)`.

### Memory and limits

There are no fixed capacity limits: the number of sections, keys and variables, and the length of keys, values and lines, are bounded only by available memory. Parsed strings are stored in a single append-only arena, so pointers returned by the getters never move while the config is alive. If an allocation fails, `rein_parse` returns `0` (and `rein_alloc` returns `NULL`).

The only tunables are compile-time macros you may define before including `rein.h`:

| Macro | Default | Meaning |
|---|---|---|
| `REIN_MAX_INCLUDE_DEPTH` | 8 | maximum `@include` nesting (protects against include loops) |
| `REIN_ARENA_CHUNK` | 16384 | arena growth step in bytes (not a limit on string size) |

A fully parsed config is read-only: after `rein_wait` the getters can be called from several threads at once.

---

## Tests

Tests use [CLUT](tests/clut.h), a single-header C testing library (bundled in `tests/`), so the whole test suite is plain C11 and needs only a C compiler and a POSIX system. Run from the project root:

```sh
cc -std=c11 -D_XOPEN_SOURCE=700 -pthread tests/rein_impl.c tests/test_*.c -o rein_tests
./rein_tests
```

To run the tests under AddressSanitizer / UBSanitizer (ThreadSanitizer: use `-fsanitize=thread` instead), add the flag:

```sh
cc -std=c11 -D_XOPEN_SOURCE=700 -g -fsanitize=address,undefined -pthread tests/rein_impl.c tests/test_*.c -o rein_tests
./rein_tests
```

Or use the script (`--asan`, `--tsan`; a substring after `--` selects tests by name):

```sh
tests/build_tests.sh
tests/build_tests.sh --asan -- include
```

---

## Performance

Thanks to mmap-based (zero-copy) reads and an arena for strings and hash-indexed sections, REIN parses very quickly. On small configs it's comparable to classic INI parsers; on larger files with many `@include` directives, mmap gives a noticeable edge over approaches that read the whole file into memory.

---

## Where REIN is especially useful

- When minimal size and zero dependencies matter
- In game engines and tools written in C
- When a config needs to be split across multiple files (`@include`)
- When you need presets via section inheritance

## Where REIN falls short

- No built-in support for datetime
- Limited support for deep nesting (dot-sections are a better fit)
- No built-in schema validation
- Values are strings converted on read, not stored typed