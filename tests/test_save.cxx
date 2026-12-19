#include "doctest.h"
#include "test_util.h"

#include <algorithm>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/types.h>

static std::vector<std::string> list_dir(const std::string &dir)
{
    std::vector<std::string> names;
    if (DIR *d = opendir(dir.c_str()))
    {
        while (dirent *e = readdir(d))
        {
            std::string n = e->d_name;
            if (n != "." && n != "..")
                names.push_back(n);
        }
        closedir(d);
    }
    std::sort(names.begin(), names.end());
    return names;
}

TEST_SUITE("atomic save")
{

    TEST_CASE("an existing file is replaced and no temporary file is left behind")
    {
        rein_fixture fx;
        std::string p = fx.write("c.rein", "[Old]\nx = 1\n");
        rein_document_t *doc = rein_doc_create_new_config(p.c_str(), false);
        rein_doc_add_value(doc, "New", "y", "2", "");
        REQUIRE(rein_doc_save(doc));
        rein_doc_free(doc);

        rein_config_t *cfg = rein_alloc();
        REQUIRE(rein_parse(cfg, p.c_str(), false));
        CHECK(rein_get_int(cfg, "New", "y", 0) == 2);
        CHECK(std::string(rein_get(cfg, "Old", "x", "<gone>")) == "<gone>");
        rein_destroy(cfg);
        CHECK(list_dir(fx.dir) == std::vector<std::string>{"c.rein"});
    }

    TEST_CASE("the mode of an existing file is kept")
    {
        rein_fixture fx;
        std::string p = fx.write("c.rein", "[A]\nx = 1\n");
        REQUIRE(chmod(p.c_str(), 0640) == 0);
        rein_document_t *doc = rein_doc_create_new_config(p.c_str(), false);
        rein_doc_add_value(doc, "A", "x", "2", "");
        REQUIRE(rein_doc_save(doc));
        rein_doc_free(doc);
        struct stat st;
        REQUIRE(stat(p.c_str(), &st) == 0);
        CHECK((st.st_mode & 07777) == 0640);
    }

    TEST_CASE("a new file gets the usual mode (0666 & ~umask), not 0600")
    {
        rein_fixture fx;
        std::string p = fx.path("new.rein");
        rein_document_t *doc = rein_doc_create_new_config(p.c_str(), false);
        rein_doc_add_value(doc, "A", "x", "1", "");
        REQUIRE(rein_doc_save(doc));
        rein_doc_free(doc);
        mode_t m = umask(0);
        umask(m);
        struct stat st;
        REQUIRE(stat(p.c_str(), &st) == 0);
        CHECK((st.st_mode & 0777) == (0666 & ~m));
    }

    TEST_CASE("saving through a symlink updates the target and keeps the link")
    {
        rein_fixture fx;
        std::string real = fx.write("real.rein", "[A]\nx = 1\n");
        std::string link = fx.path("link.rein");
        REQUIRE(symlink(real.c_str(), link.c_str()) == 0);

        rein_document_t *doc = rein_doc_create_new_config(link.c_str(), false);
        rein_doc_add_value(doc, "B", "y", "9", "");
        REQUIRE(rein_doc_save(doc));
        rein_doc_free(doc);

        struct stat st;
        REQUIRE(lstat(link.c_str(), &st) == 0);
        CHECK(S_ISLNK(st.st_mode));
        rein_config_t *cfg = rein_alloc();
        REQUIRE(rein_parse(cfg, real.c_str(), false));
        CHECK(rein_get_int(cfg, "B", "y", 0) == 9);
        rein_destroy(cfg);
        CHECK(list_dir(fx.dir).size() == 2); // real + link, no temporary file //
    }

    TEST_CASE("a failed save returns 0 and leaves nothing behind")
    {
        rein_fixture fx;
        std::string sub = fx.dir + "/sub";
        REQUIRE(mkdir(sub.c_str(), 0755) == 0); // renaming a file over a directory must fail //

        rein_document_t *doc = rein_doc_create_new_config(sub.c_str(), false);
        rein_doc_add_value(doc, "A", "x", "1", "");
        CHECK_FALSE(rein_doc_save(doc));
        rein_doc_free(doc);

        CHECK(list_dir(fx.dir) == std::vector<std::string>{"sub"});
        rmdir(sub.c_str());
    }

    TEST_CASE("unwritable location and missing path are errors")
    {
        rein_document_t *doc = rein_doc_create_new_config("/nonexistent_dir_xyz/out.rein", false);
        rein_doc_add_value(doc, "A", "x", "1", "");
        CHECK_FALSE(rein_doc_save(doc));
        rein_doc_free(doc);

        doc = rein_doc_create_new_config(nullptr, false);
        CHECK_FALSE(rein_doc_save(doc));
        rein_doc_free(doc);
    }
}
