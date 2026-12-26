#ifndef DONUT_VM_H
#define DONUT_VM_H
#include "code.h"
#include "docode.h"
typedef enum {
  NIL,
  BOOL,
  INTEGER,
  REAL,
  TEXT,
  ARRAY,
  MAP,
  OBJECT,
  TYPE,
  FUNC,
  SERVER
} Type;
typedef struct Value V;
typedef struct {
  V *key, *val;
} Slot;
struct Value {
  Type type;
  bool mark, hidden, field;
  V *next, *klass, *owner, *gray;
  int64_t num;
  double real;
  char *str;
  Slot *slots;
  int len, cap;
  size_t string_bytes;
  Code *code;
  int pc;
};
#define STACK_MAX 8192
struct DoVM {
  Context ctx;
  V *heap, *globals, *stack[STACK_MAX];
  int sp, depth;
  size_t used, threshold, steps;
  DoOutput output;
  void *user;
  int argc;
  const char *const *argv;
  bool exited;
  int status;
  int listener, peer;
  FILE *file;
};
#define error_at(v, ...) fail(&(v)->ctx, (v)->ctx.pos, __VA_ARGS__)
void run_code(DoVM *, Code *);
void collect(DoVM *);
V *newval(DoVM *, Type);
V *number(DoVM *, int64_t);
V *realval(DoVM *, double);
V *boolean(DoVM *, bool);
V *string_n(DoVM *, const char *, size_t);
V *string(DoVM *, const char *);
V *display(DoVM *, V *);
double numeric(DoVM *, V *);
const char *type_name(V *);
void append(DoVM *, V *, V *, V *);
V *lookup(V *, const char *);
void bind_value(DoVM *, V *, const char *, V *);
void push(DoVM *, V *);
V *invoke(DoVM *, V *, V *, int, V **);
V *native(DoVM *, V *, const char *, int, V **);
void write_text(DoVM *, const char *);
V *json(DoVM *, V *, bool);
V *http_native(DoVM *, V *, const char *, int, V **);
const char *as_text(DoVM *, V *);
int64_t as_int(DoVM *, V *);
void release_io(DoVM *);
#endif
