#define CLUT_IMPLEMENTATION
#include "test_util.h"

static const char *filter;

int test_selected(const char *name)
{
    return !filter || strstr(name, filter) != NULL;
}

void run_arrays(void);
void run_async(void);
void run_async_extra(void);
void run_basic(void);
void run_escapes(void);
void run_getters(void);
void run_include(void);
void run_include_extra(void);
void run_inheritance(void);
void run_inheritance_chains(void);
void run_lifecycle(void);
void run_multiline(void);
void run_save(void);
void run_subkeys(void);
void run_syntax(void);
void run_variables(void);
void run_variables_extra(void);
void run_writer(void);
void run_writer_extra(void);

int main(int argc, char **argv)
{
    filter = argc > 1 ? argv[1] : NULL;

    RUNNER_BEGIN();
    run_arrays();
    run_async();
    run_async_extra();
    run_basic();
    run_escapes();
    run_getters();
    run_include();
    run_include_extra();
    run_inheritance();
    run_inheritance_chains();
    run_lifecycle();
    run_multiline();
    run_save();
    run_subkeys();
    run_syntax();
    run_variables();
    run_variables_extra();
    run_writer();
    run_writer_extra();
    return RUNNER_END();
}
