#ifndef DOCODE_H
#define DOCODE_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct DoVM DoVM;
typedef void (*DoOutput)(const char *text, void *user);
// One independent session. Callback strings are borrowed until callback return.
DoVM *do_new(DoOutput output, void *user);
void do_free(DoVM *);
void do_args(DoVM *, int argc, const char *const *argv);
int do_run(DoVM *, const char *source);
int do_execute(DoVM *, const void *data, size_t size);
int do_build(DoVM *, const char *source, const char *path);
const char *do_error(DoVM *);
int do_exited(DoVM *);
#ifdef __cplusplus
}
#endif
#endif
