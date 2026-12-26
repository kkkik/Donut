#include "docode.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static int cli(DoVM *v, int argc, char **argv) {
  const char *tool = strrchr(argv[0], '/');
  tool = tool ? tool + 1 : argv[0];
  int vm = !strcmp(tool, "docode");
  if (!vm && argc == 2 && !strcmp(argv[1], "repl")) {
    char line[8192];
    while (1) {
      if (isatty(0)) {
        fputs("do> ", stdout);
        fflush(stdout);
      }
      if (!fgets(line, sizeof line, stdin))
        break;
      int status = do_run(v, line);
      if (do_exited(v))
        return status;
      if (status)
        fprintf(stderr, "%s\n", do_error(v));
    }
    return 0;
  }
  if (argc < (vm ? 2 : 3) ||
      (!vm && strcmp(argv[1], "build") && strcmp(argv[1], "run"))) {
    fprintf(stderr, "usage: donut run FILE.do [args...] | donut build FILE.do "
                    "| donut repl | docode FILE.dobc [args...]\n");
    return 2;
  }
  int index = vm ? 1 : 2;
  char *path = argv[index];
  size_t len = strlen(path);
  if (!vm && (len < 3 || strcmp(path + len - 3, ".do"))) {
    fprintf(stderr, "expected .do extension\n");
    return 2;
  }
  FILE *f = fopen(path, "rb");
  if (!f) {
    perror(path);
    return 1;
  }
  size_t limit = vm ? 4194304 : 1048576;
  char *buf = calloc(1, limit + 1);
  if (!buf) {
    fclose(f);
    return 1;
  }
  size_t n = fread(buf, 1, limit + 1, f);
  int bad = ferror(f) || n > limit || (!vm && memchr(buf, 0, n));
  fclose(f);
  if (bad) {
    fprintf(stderr, "1:1: invalid or oversized file\n");
    free(buf);
    return 1;
  }
  do_args(v, argc - index - 1, (const char *const *)(argv + index + 1));
  int status;
  if (vm)
    status = do_execute(v, buf, n);
  else if (!strcmp(argv[1], "run"))
    status = do_run(v, buf);
  else {
    char *out = malloc(len + 3);
    if (!out) {
      free(buf);
      return 1;
    }
    sprintf(out, "%sbc", path);
    status = do_build(v, buf, out);
    free(out);
  }
  if (*do_error(v))
    fprintf(stderr, "%s:%s\n", path, do_error(v));
  free(buf);
  return status;
}
int main(int argc, char **argv) {
  DoVM *v = do_new(NULL, NULL);
  if (!v)
    return 1;
  int rc = cli(v, argc, argv);
  do_free(v);
  return rc;
}
