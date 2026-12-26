#include "vm.h"
DoVM *do_new(DoOutput cb, void *user) {
  DoVM *v = calloc(1, sizeof(DoVM));
  if (v) {
    v->output = cb;
    v->user = user;
    v->listener = v->peer = -1;
  }
  return v;
}
void do_free(DoVM *v) {
  if (!v)
    return;
  release_io(v);
  v->sp = 0;
  v->globals = NULL;
  collect(v);
  clear(&v->ctx);
  free(v);
}
void do_args(DoVM *v, int argc, const char *const *argv) {
  v->argc = argc;
  v->argv = argv;
}
void write_text(DoVM *v, const char *s) {
  if (v->output)
    v->output(s, v->user);
  else {
    fputs(s, stdout);
    fflush(stdout);
  }
}
const char *do_error(DoVM *v) { return v->ctx.error; }
int do_exited(DoVM *v) { return v->exited; }
static void reset(DoVM *v) {
  v->ctx.error[0] = 0;
  v->ctx.pos = (Pos){1, 1};
  v->exited = false;
  v->status = 0;
  v->sp = v->steps = v->depth = 0;
}
int do_execute(DoVM *v, const void *data, size_t size) {
  reset(v);
  Block *mark = v->ctx.blocks;
  size_t bytes_before = v->ctx.bytes;
  volatile bool retained = false;
  if (setjmp(v->ctx.abort)) {
    if (!retained)
      restore_arena(&v->ctx, mark, bytes_before);
    release_io(v);
    return v->exited ? v->status : 1;
  }
  if (!data)
    error_at(v, "missing bytecode");
  Bytes bytes = {(unsigned char *)data, size};
  Code *c = decode(&v->ctx, bytes);
  // Functions keep references into decoded code across REPL submissions.
  for (int i = 0; i < c->count; ++i)
    if (c->ins[i].op == O_DEF || c->ins[i].op == O_FIELD)
      retained = true;
  run_code(v, c);
  if (!retained)
    restore_arena(&v->ctx, mark, bytes_before);
  return 0;
}
static int process(DoVM *v, const char *source, const char *path) {
  reset(v);
  Context *c = calloc(1, sizeof(Context));
  if (!c) {
    strcpy(v->ctx.error, "1:1: out of memory");
    return 1;
  }
  if (setjmp(c->abort)) {
    strcpy(v->ctx.error, c->error);
    clear(c);
    free(c);
    return 1;
  }
  Bytes b = compile_source(c, source);
  int rc = 0;
  if (path) {
    FILE *f = fopen(path, "wb");
    if (!f)
      fail(c, c->pos, "cannot open output");
    size_t n = fwrite(b.data, 1, b.size, f);
    if (fclose(f) || n != b.size)
      fail(c, c->pos, "write failed");
  } else
    rc = do_execute(v, b.data, b.size);
  clear(c);
  free(c);
  return rc;
}
int do_run(DoVM *v, const char *src) { return process(v, src, NULL); }
int do_build(DoVM *v, const char *src, const char *path) {
  return process(v, src, path);
}
