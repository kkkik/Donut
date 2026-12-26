#include "vm.h"
// A bounded two-pass writer. The first pass computes the exact byte count.
typedef struct {
  DoVM *v;
  char *out;
  size_t len;
} Writer;
static void put(Writer *w, const char *s, size_t n) {
  if (n > 4194304 - w->len)
    error_at(w->v, "JSON size limit");
  if (w->out)
    memcpy(w->out + w->len, s, n);
  w->len += n;
}
static void encode_value(Writer *w, V *x, int depth) {
  if (depth > 64)
    error_at(w->v, "cyclic or deep JSON");
  if (x->type == TEXT) {
    put(w, "\"", 1);
    for (unsigned char *p = (unsigned char *)x->str; *p; p++) {
      if (*p < 32) {
        char b[7];
        snprintf(b, 7, "\\u%04x", *p);
        put(w, b, 6);
      } else {
        if (*p == '"' || *p == '\\')
          put(w, "\\", 1);
        put(w, (char *)p, 1);
      }
    }
    put(w, "\"", 1);
  } else if (x->type == MAP || x->type == ARRAY) {
    bool map = x->type == MAP;
    put(w, map ? "{" : "[", 1);
    for (int i = 0; i < x->len; i++) {
      if (i)
        put(w, ",", 1);
      if (map) {
        encode_value(w, x->slots[i].key, depth + 1);
        put(w, ":", 1);
      }
      encode_value(w, x->slots[i].val, depth + 1);
    }
    put(w, map ? "}" : "]", 1);
  } else if (x->type == NIL)
    put(w, "null", 4);
  else if (x->type == BOOL)
    put(w, x->num ? "true" : "false", x->num ? 4 : 5);
  else if (x->type == INTEGER || x->type == REAL) {
    char b[64];
    int n = x->type == INTEGER ? snprintf(b, 64, "%lld", (long long)x->num)
                               : snprintf(b, 64, "%.17g", x->real);
    put(w, b, n);
    if (x->type == REAL && !strpbrk(b, ".eE"))
      put(w, ".0", 2);
  } else
    error_at(w->v, "cannot encode %s", type_name(x));
}
typedef struct {
  DoVM *v;
  const char *p;
} Reader;
static void ws(Reader *r) { r->p += strspn(r->p, " \t\n\r"); }
static bool eat(Reader *r, char c) {
  ws(r);
  if (*r->p != c)
    return false;
  r->p++;
  return true;
}
static int hex4(Reader *r) {
  int n = 0;
  for (int i = 0; i < 4; i++) {
    int b = (unsigned char)*r->p;
    if (!isxdigit(b))
      error_at(r->v, "bad unicode escape");
    r->p++;
    n = n * 16 + (isdigit(b) ? b - '0' : tolower(b) - 'a' + 10);
  }
  return n;
}
static V *read_string(Reader *r) {
  DoVM *v = r->v;
  if (!eat(r, '"'))
    error_at(v, "expected JSON string");
  const char *start = r->p;
  while (*r->p && *r->p != '"') {
    if (*r->p == '\\' && r->p[1])
      r->p++;
    r->p++;
  }
  if (!*r->p)
    error_at(v, "unterminated JSON string");
  const char *end = r->p;
  r->p = start;
  V *x = string_n(v, NULL, end - start);
  char *q = x->str;
  while (r->p < end) {
    unsigned char ch = *r->p++;
    if (ch < 32)
      error_at(v, "JSON control character");
    if (ch != '\\') {
      *q++ = ch;
      continue;
    }
    ch = *r->p++;
    if (ch != 'u') {
      const char *esc = "\"\\/bfnrt";
      const char *e = strchr(esc, ch);
      if (!e)
        error_at(v, "bad JSON escape");
      *q++ = "\"\\/\b\f\n\r\t"[e - esc];
      continue;
    }
    int n = hex4(r);
    if (n >= 0xd800 && n < 0xdc00 && r->p[0] == '\\' && r->p[1] == 'u') {
      r->p += 2;
      int lo = hex4(r);
      if (lo < 0xdc00 || lo > 0xdfff)
        error_at(v, "invalid surrogate");
      n = 65536 + (n - 0xd800) * 1024 + lo - 0xdc00;
    }
    if (!n || (n >= 0xd800 && n <= 0xdfff))
      error_at(v, "unsupported Unicode scalar");
    if (n < 128)
      *q++ = n;
    else {
      if (n >= 65536)
        *q++ = 240 | (n >> 18);
      if (n >= 2048)
        *q++ = (n >= 65536 ? 128 : 224) | ((n >> 12) & 63);
      *q++ = (n >= 2048 ? 128 : 192) | ((n >> 6) & 63);
      *q++ = 128 | (n & 63);
    }
  }
  r->p++;
  v->used -= x->len - (q - x->str);
  x->len = (int)(q - x->str);
  return x;
}
static void digits(Reader *r) {
  if (!isdigit((unsigned char)*r->p))
    error_at(r->v, "invalid JSON number");
  while (isdigit((unsigned char)*r->p))
    r->p++;
}
static V *read_value(Reader *r, int depth) {
  DoVM *v = r->v;
  if (depth > 64)
    error_at(v, "JSON depth limit");
  ws(r);
  if (*r->p == '"')
    return read_string(r);
  if (*r->p == '[' || *r->p == '{') {
    bool map = *r->p++ == '{';
    char close = map ? '}' : ']';
    V *x = newval(v, map ? MAP : ARRAY);
    if (!eat(r, close)) {
      do {
        if (map) {
          V *k = read_string(r);
          if (!eat(r, ':'))
            error_at(v, "expected colon");
          V *y = read_value(r, depth + 1);
          bind_value(v, x, k->str, y);
        } else
          append(v, x, NULL, read_value(r, depth + 1));
      } while (eat(r, ','));
      if (!eat(r, close))
        error_at(v, "expected '%c'", close);
    }
    return x;
  }
  if (!strncmp(r->p, "true", 4)) {
    r->p += 4;
    return boolean(v, true);
  }
  if (!strncmp(r->p, "false", 5)) {
    r->p += 5;
    return boolean(v, false);
  }
  if (!strncmp(r->p, "null", 4)) {
    r->p += 4;
    return newval(v, NIL);
  }
  const char *start = r->p;
  bool real = false;
  if (*r->p == '-')
    r->p++;
  if (*r->p == '0')
    r->p++;
  else
    digits(r);
  if (*r->p == '.') {
    r->p++;
    real = true;
    digits(r);
  }
  if (*r->p == 'e' || *r->p == 'E') {
    r->p++;
    real = true;
    if (*r->p == '-' || *r->p == '+')
      r->p++;
    digits(r);
  }
  if (real)
    return realval(v, strtod(start, NULL));
  errno = 0;
  long long n = strtoll(start, NULL, 10);
  if (errno)
    error_at(v, "JSON integer overflow");
  return number(v, n);
}
V *json(DoVM *v, V *x, bool encode) {
  if (encode) {
    Writer w = {v, NULL, 0};
    encode_value(&w, x, 0);
    V *r = string_n(v, NULL, w.len);
    w.out = r->str;
    w.len = 0;
    encode_value(&w, x, 0);
    return r;
  }
  Reader r = {v, as_text(v, x)};
  V *result = read_value(&r, 0);
  ws(&r);
  if (*r.p)
    error_at(v, "trailing JSON data");
  return result;
}
