#include "vm.h"
#include <time.h>
#ifndef DONUT_IOS
#include <sys/wait.h>
#endif
const char *as_text(DoVM *v, V *x) {
  if (x->type != TEXT)
    error_at(v, "expected str");
  return x->str;
}
int64_t as_int(DoVM *v, V *x) {
  if (x->type != INTEGER)
    error_at(v, "expected int");
  return x->num;
}
static int index_of(DoVM *v, V *x, V *i) {
  int64_t k = as_int(v, i);
  if (k < 0 || k >= x->len)
    error_at(v, "index out of bounds");
  return (int)k;
}
#ifndef DONUT_IOS
static V *file_io(DoVM *v, const char *path, const char *data) {
  FILE *f = v->file = fopen(path, data ? "wb" : "rb");
  if (!f)
    error_at(v, "cannot open '%s'", path);
  V *r;
  if (data) {
    size_t len = strlen(data);
    if (fwrite(data, 1, len, f) != len)
      error_at(v, "write failed");
    r = number(v, len);
  } else {
    if (fseek(f, 0, SEEK_END))
      error_at(v, "cannot seek");
    long len = ftell(f);
    if (len < 0 || len > 4194304)
      error_at(v, "file size limit");
    rewind(f);
    r = string_n(v, NULL, len);
    if (fread(r->str, 1, len, f) != (size_t)len || memchr(r->str, 0, len))
      error_at(v, "expected text file");
  }
  v->file = NULL;
  if (fclose(f))
    error_at(v, "file close failed");
  return r;
}
#endif
#define CALL(name, count) (n == (count) && EQ(s, name))
V *native(DoVM *v, V *x, const char *s, int n, V **a) {
  if (!x) {
    if (CALL("Text", 1))
      return display(v, a[0]);
    if (CALL("print", 1)) {
      write_text(v, display(v, a[0])->str);
      return newval(v, NIL);
    }
    if (CALL("args", 0)) {
      V *r = newval(v, ARRAY);
      for (int i = 0; i < v->argc; i++)
        append(v, r, NULL, string(v, v->argv[i]));
      return r;
    }
    if (CALL("exit", 1)) {
      v->status = (int)as_int(v, a[0]) & 255;
      v->exited = true;
      longjmp(v->ctx.abort, 1);
    }
#ifndef DONUT_IOS
    if (CALL("input", 0) || CALL("input", 1)) {
      if (n)
        write_text(v, as_text(v, a[0]));
      char line[4096];
      if (!fgets(line, sizeof line, stdin))
        return newval(v, NIL);
      return string_n(v, line, strcspn(line, "\r\n"));
    }
    if (CALL("read_file", 1))
      return file_io(v, as_text(v, a[0]), NULL);
    if (CALL("write_file", 2))
      return file_io(v, as_text(v, a[0]), as_text(v, a[1]));
    if (CALL("env", 1)) {
      char *e = getenv(as_text(v, a[0]));
      return e ? string(v, e) : newval(v, NIL);
    }
    if (CALL("system", 1)) {
      int status = system(as_text(v, a[0]));
      return number(v, status >= 0 && WIFEXITED(status) ? WEXITSTATUS(status)
                                                        : -1);
    }
#else
    if (EQ(s, "system") || EQ(s, "env") || EQ(s, "input") ||
        EQ(s, "read_file") || EQ(s, "write_file"))
      error_at(v, "'%s' unavailable on iOS", s);
#endif
    if (CALL("sqrt", 1))
      return realval(v, sqrt(numeric(v, a[0])));
    if (CALL("pow", 2))
      return realval(v, pow(numeric(v, a[0]), numeric(v, a[1])));
    if (CALL("abs", 1))
      return realval(v, fabs(numeric(v, a[0])));
    if (CALL("time", 0))
      return number(v, time(NULL));
    if (CALL("json_encode", 1) || CALL("json_decode", 1))
      return json(v, a[0], EQ(s, "json_encode"));
  } else {
    if (CALL("len", 0) &&
        (x->type == TEXT || x->type == ARRAY || x->type == MAP))
      return number(v, x->len);
    if (x->type == ARRAY) {
      if (CALL("append", 1)) {
        append(v, x, NULL, a[0]);
        return x;
      }
      if (CALL("get", 1))
        return x->slots[index_of(v, x, a[0])].val;
      if (CALL("set", 2)) {
        x->slots[index_of(v, x, a[0])].val = a[1];
        return x;
      }
      if (CALL("pop", 0)) {
        if (!x->len)
          error_at(v, "empty list");
        return x->slots[--x->len].val;
      }
    } else if (x->type == MAP) {
      if (CALL("set", 2)) {
        bind_value(v, x, as_text(v, a[0]), a[1]);
        return x;
      }
      if (CALL("get", 1) || CALL("has", 1)) {
        V *r = lookup(x, as_text(v, a[0]));
        if (EQ(s, "has"))
          return boolean(v, r != NULL);
        return r ? r : newval(v, NIL);
      }
      if (CALL("keys", 0)) {
        V *r = newval(v, ARRAY);
        for (int i = 0; i < x->len; i++)
          append(v, r, NULL, x->slots[i].key);
        return r;
      }
    } else if (x->type == TEXT) {
      if (CALL("upper", 0) || CALL("lower", 0)) {
        V *r = string(v, x->str);
        for (int j = 0; j < x->len; j++) {
          unsigned char b = x->str[j];
          r->str[j] = *s == 'u' ? toupper(b) : tolower(b);
        }
        return r;
      }
      if (CALL("contains", 1))
        return boolean(v, strstr(x->str, as_text(v, a[0])) != NULL);
    }
  }
  return http_native(v, x, s, n, a);
}
