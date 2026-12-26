#include "vm.h"
static void reserve(DoVM *v, size_t n) {
  if (n > 64 * 1024 * 1024 - v->used)
    error_at(v, "heap limit");
  v->used += n;
}
V *newval(DoVM *v, Type type) {
  reserve(v, sizeof(V));
  V *x = calloc(1, sizeof(V));
  if (!x)
    error_at(v, "out of memory");
  x->next = v->heap;
  v->heap = x;
  x->type = type;
  return x;
}
V *number(DoVM *v, int64_t n) {
  V *x = newval(v, INTEGER);
  x->num = n;
  return x;
}
V *boolean(DoVM *v, bool b) {
  V *x = newval(v, BOOL);
  x->num = b;
  return x;
}
V *realval(DoVM *v, double d) {
  if (!isfinite(d))
    error_at(v, "non-finite float");
  V *x = newval(v, REAL);
  x->real = d;
  return x;
}
V *string_n(DoVM *v, const char *s, size_t n) {
  if (n > 4 * 1024 * 1024)
    error_at(v, "string limit");
  V *x = newval(v, TEXT);
  reserve(v, n + 1);
  x->str = calloc(1, n + 1);
  if (!x->str)
    error_at(v, "out of memory");
  if (s)
    memcpy(x->str, s, n);
  x->len = (int)n;
  x->string_bytes = n + 1;
  return x;
}
V *string(DoVM *v, const char *s) { return string_n(v, s, strlen(s)); }
void append(DoVM *v, V *x, V *k, V *item) {
  if (x->len >= LIMIT)
    error_at(v, "collection limit");
  if (x->len == x->cap) {
    int cap = x->cap ? 2 * x->cap : 4;
    reserve(v, (cap - x->cap) * sizeof(Slot));
    Slot *s = realloc(x->slots, cap * sizeof(Slot));
    if (!s)
      error_at(v, "out of memory");
    x->slots = s;
    x->cap = cap;
  }
  x->slots[x->len++] = (Slot){k, item};
}
static Slot *find(V *x, const char *k) {
  if (!x || !x->slots)
    return NULL;
  for (int i = 0; i < x->len; i++)
    if (x->slots[i].key && EQ(x->slots[i].key->str, k))
      return x->slots + i;
  return NULL;
}
V *lookup(V *x, const char *k) {
  Slot *s = find(x, k);
  return s ? s->val : NULL;
}
void bind_value(DoVM *v, V *x, const char *k, V *item) {
  Slot *s = find(x, k);
  if (s)
    s->val = item;
  else
    append(v, x, string(v, k), item);
}
// Mark iteratively so cyclic and deeply nested containers never recurse.
static void mark(V **gray, V *x) {
  if (x && !x->mark) {
    x->mark = true;
    x->gray = *gray;
    *gray = x;
  }
}
void collect(DoVM *v) {
  V *gray = NULL;
  mark(&gray, v->globals);
  for (int i = 0; i < v->sp; i++)
    mark(&gray, v->stack[i]);
  while (gray) {
    V *x = gray;
    gray = x->gray;
    mark(&gray, x->klass);
    mark(&gray, x->owner);
    if (x->slots)
      for (int j = 0; j < x->len; j++) {
        mark(&gray, x->slots[j].key);
        mark(&gray, x->slots[j].val);
      }
  }
  V **link = &v->heap;
  while (*link) {
    V *x = *link;
    if (x->mark) {
      x->mark = false;
      link = &x->next;
    } else {
      *link = x->next;
      v->used -= sizeof(V) + x->cap * sizeof(Slot) + x->string_bytes;
      free(x->slots);
      free(x->str);
      free(x);
    }
  }
  v->threshold = v->used * 2 + 128 * 1024;
}
const char *type_name(V *x) {
  static const char *names[] = {"None",  "bool",     "int",   "float",
                                "str",   "list",     "dict",  "object",
                                "class", "function", "Server"};
  return names[x->type];
}
double numeric(DoVM *v, V *x) {
  if (x->type == REAL)
    return x->real;
  if (x->type == INTEGER)
    return (double)x->num;
  error_at(v, "expected number, got %s", type_name(x));
}
V *display(DoVM *v, V *x) {
  char buf[80];
  switch (x->type) {
  case TEXT:
    return x;
  case INTEGER:
    snprintf(buf, sizeof buf, "%lld", (long long)x->num);
    return string(v, buf);
  case REAL:
    snprintf(buf, sizeof buf, "%.15g", x->real);
    return string(v, buf);
  case BOOL:
    return string(v, x->num ? "true" : "false");
  default:
    return string(v, type_name(x));
  }
}
