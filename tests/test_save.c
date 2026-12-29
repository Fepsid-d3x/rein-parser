#include "test_util.h"

#include <dirent.h>

static int dir_entries(const char *path, char first[256])
{
    int count = 0;
    DIR *d = opendir(path);
    if (!d)
        return -1;
    for (struct dirent *e = readdir(d); e; e = readdir(d))
    {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
            continue;
        if (first && count == 0)
            snprintf(first, 256, "%s", e->d_name);
        ++count;
    }
    closedir(d);
    return count;
}

TEST(atomic_save__an_existing_file_is_replaced_and_no_temporary_file_is_left_behind)
{
    char only[256] = "";
    const char *p = fx_write("c.rein", "[Old]\nx = 1\n");
    rein_document_t *doc = rein_doc_create_new_config(p, false);
    rein_doc_add_value(doc, "New", "y", "2", "");
    TEST_ASSERT(rein_doc_save(doc));
    rein_doc_free(doc);

    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT(rein_parse(cfg, p, false));
    ASSERT_INT(2, rein_get_int(cfg, "New", "y", 0));
    ASSERT_STR("<gone>", rein_get(cfg, "Old", "x", "<gone>"));
    rein_destroy(cfg);
    ASSERT_INT(1, dir_entries(fx_dir(), only));
    ASSERT_STR("c.rein", only);
}

TEST(atomic_save__the_mode_of_an_existing_file_is_kept)
{
    const char *p = fx_write("c.rein", "[A]\nx = 1\n");
    TEST_ASSERT(chmod(p, 0640) == 0);
    rein_document_t *doc = rein_doc_create_new_config(p, false);
    rein_doc_add_value(doc, "A", "x", "2", "");
    TEST_ASSERT(rein_doc_save(doc));
    rein_doc_free(doc);
    struct stat st;
    TEST_ASSERT(stat(p, &st) == 0);
    TEST_ASSERT((st.st_mode & 07777) == 0640);
}

TEST(atomic_save__a_new_file_gets_the_usual_mode_0666_umask_not_0600)
{
    const char *p = fx_path("new.rein");
    rein_document_t *doc = rein_doc_create_new_config(p, false);
    rein_doc_add_value(doc, "A", "x", "1", "");
    TEST_ASSERT(rein_doc_save(doc));
    rein_doc_free(doc);
    mode_t m = umask(0);
    umask(m);
    struct stat st;
    TEST_ASSERT(stat(p, &st) == 0);
    TEST_ASSERT((st.st_mode & 0777) == (0666 & ~m));
}

TEST(atomic_save__saving_through_a_symlink_updates_the_target_and_keeps_the_link)
{
    const char *real = fx_write("real.rein", "[A]\nx = 1\n");
    const char *link = fx_path("link.rein");
    TEST_ASSERT(symlink(real, link) == 0);

    rein_document_t *doc = rein_doc_create_new_config(link, false);
    rein_doc_add_value(doc, "B", "y", "9", "");
    TEST_ASSERT(rein_doc_save(doc));
    rein_doc_free(doc);

    struct stat st;
    TEST_ASSERT(lstat(link, &st) == 0);
    TEST_ASSERT(S_ISLNK(st.st_mode));
    rein_config_t *cfg = rein_alloc();
    TEST_ASSERT(rein_parse(cfg, real, false));
    ASSERT_INT(9, rein_get_int(cfg, "B", "y", 0));
    rein_destroy(cfg);
    ASSERT_INT(2, dir_entries(fx_dir(), NULL)); // real + link, no temporary file //
}

TEST(atomic_save__a_failed_save_returns_0_and_leaves_nothing_behind)
{
    char only[256] = "";
    const char *sub = str_fmt("%s/sub", fx_dir());
    TEST_ASSERT(mkdir(sub, 0755) == 0); // renaming a file over a directory must fail //

    rein_document_t *doc = rein_doc_create_new_config(sub, false);
    rein_doc_add_value(doc, "A", "x", "1", "");
    TEST_ASSERT_FALSE(rein_doc_save(doc));
    rein_doc_free(doc);

    ASSERT_INT(1, dir_entries(fx_dir(), only));
    ASSERT_STR("sub", only);
    rmdir(sub);
}

TEST(atomic_save__unwritable_location_and_missing_path_are_errors)
{
    rein_document_t *doc = rein_doc_create_new_config("/nonexistent_dir_xyz/out.rein", false);
    rein_doc_add_value(doc, "A", "x", "1", "");
    TEST_ASSERT_FALSE(rein_doc_save(doc));
    rein_doc_free(doc);

    doc = rein_doc_create_new_config(NULL, false);
    TEST_ASSERT_FALSE(rein_doc_save(doc));
    rein_doc_free(doc);
}

void run_save(void)
{
    SUITE_START();
    RUN(atomic_save__an_existing_file_is_replaced_and_no_temporary_file_is_left_behind);
    RUN(atomic_save__the_mode_of_an_existing_file_is_kept);
    RUN(atomic_save__a_new_file_gets_the_usual_mode_0666_umask_not_0600);
    RUN(atomic_save__saving_through_a_symlink_updates_the_target_and_keeps_the_link);
    RUN(atomic_save__a_failed_save_returns_0_and_leaves_nothing_behind);
    RUN(atomic_save__unwritable_location_and_missing_path_are_errors);
    SUITE_END();
}
