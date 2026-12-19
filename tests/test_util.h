#pragma once
#include "../rein.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#ifndef REIN_TEST_DIR
#define REIN_TEST_DIR "tests"
#endif

struct rein_fixture
{
    std::string dir;
    std::vector<std::string> files;
    std::vector<std::string> dirs;

    rein_fixture()
    {
        char tpl[] = "/tmp/rein_test_XXXXXX";
        dir = mkdtemp(tpl);
    }

    ~rein_fixture()
    {
        for (auto &f : files)
            std::remove(f.c_str());
        for (size_t i = dirs.size(); i-- > 0;)
            rmdir(dirs[i].c_str());
        rmdir(dir.c_str());
    }

    std::string subdir(const std::string &name)
    {
        std::string p = dir + "/" + name;
        mkdir(p.c_str(), 0755);
        dirs.push_back(p);
        return p;
    }

    std::string path(const std::string &name)
    {
        std::string p = dir + "/" + name;
        files.push_back(p);
        return p;
    }

    std::string write(const std::string &name, const std::string &content)
    {
        std::string p = path(name);
        FILE *f = fopen(p.c_str(), "w");
        fputs(content.c_str(), f);
        fclose(f);
        return p;
    }

    std::string copy_in(const std::string &name, const std::string &src)
    {
        std::string content;
        char buf[256];
        FILE *f = fopen(src.c_str(), "r");
        while (f && fgets(buf, sizeof(buf), f))
            content += buf;
        if (f)
            fclose(f);
        return write(name, content);
    }
};

inline std::string read_text(const std::string &path)
{
    std::string s;
    char b[512];
    FILE *f = fopen(path.c_str(), "r");
    while (f && fgets(b, sizeof(b), f))
        s += b;
    if (f)
        fclose(f);
    return s;
}

inline std::string cstr(const char *s)
{
    return s ? s : "<null>";
}

struct loaded_config
{
    rein_fixture fx;
    rein_config_t *cfg = nullptr;
    bool ok = false;

    explicit loaded_config(const std::string &text, bool usage_async = false)
    {
        std::string p = fx.write("main.rein", text);
        cfg = rein_alloc();
        ok = rein_parse(cfg, p.c_str(), usage_async) != 0;
        rein_wait(cfg);
    }

    ~loaded_config()
    {
        rein_destroy(cfg);
    }

    std::string str(const char *sec, const char *key, const char *fallback = "")
    {
        return rein_get(cfg, sec, key, fallback);
    }
};
