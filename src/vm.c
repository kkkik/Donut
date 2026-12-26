#include "vm.h"
void push(DoVM *v, V *x) {
  if (v->sp == STACK_MAX)
    error_at(v, "stack limit");
  v->stack[v->sp++] = x;
}
static V *pop(DoVM *v, int base) {
  if (v->sp <= base)
    error_at(v, "stack underflow");
  return v->stack[--v->sp];
}
static bool truth(DoVM *v, V *x) {
  if (x->type != BOOL)
    error_at(v, "condition requires bool");
  return x->num;
}
static V *binary(DoVM *v, const char *s, V *x, V *y) {
  bool ints = x->type == INTEGER && y->type == INTEGER;
  if (EQ(s, "==") || EQ(s, "!=")) {
    bool eq = x == y;
    if ((x->type == INTEGER || x->type == REAL) &&
        (y->type == INTEGER || y->type == REAL))
      eq = ints ? x->num == y->num : numeric(v, x) == numeric(v, y);
    else if (x->type == y->type) {
      if (x->type == TEXT)
        eq = EQ(x->str, y->str);
      if (x->type == NIL || x->type == BOOL)
        eq = x->num == y->num;
    }
    return boolean(v, EQ(s, "==") ? eq : !eq);
  }
  if (EQ(s, "+") && x->type == TEXT && y->type == TEXT) {
    V *z = string_n(v, NULL, x->len + y->len);
    memcpy(z->str, x->str, x->len);
    memcpy(z->str + x->len, y->str, y->len);
    return z;
  }
  if (ints && !EQ(s, "/")) {
    int64_t a = x->num, b = y->num, r = 0;
    bool overflow;
    if (EQ(s, "+"))
      overflow = __builtin_add_overflow(a, b, &r);
    else if (EQ(s, "-"))
      overflow = __builtin_sub_overflow(a, b, &r);
    else if (EQ(s, "*"))
      overflow = __builtin_mul_overflow(a, b, &r);
    else if (EQ(s, "%")) {
      if (!b)
        error_at(v, "division by zero");
      return number(v, b == -1 ? 0 : a % b);
    } else if (EQ(s, "<"))
      return boolean(v, a < b);
    else if (EQ(s, ">"))
      return boolean(v, a > b);
    else if (EQ(s, "<="))
      return boolean(v, a <= b);
    else if (EQ(s, ">="))
      return boolean(v, a >= b);
    else
      error_at(v, "unknown operator");
    if (overflow)
      error_at(v, "integer overflow");
    return number(v, r);
  }
  double a = numeric(v, x), b = numeric(v, y);
  if (EQ(s, "+"))
    return realval(v, a + b);
  if (EQ(s, "-"))
    return realval(v, a - b);
  if (EQ(s, "*"))
    return realval(v, a * b);
  if (EQ(s, "/")) {
    if (b == 0)
      error_at(v, "division by zero");
    return realval(v, a / b);
  }
  if (EQ(s, "<"))
    return boolean(v, a < b);
  if (EQ(s, ">"))
    return boolean(v, a > b);
  if (EQ(s, "<="))
    return boolean(v, a <= b);
  if (EQ(s, ">="))
    return boolean(v, a >= b);
  error_at(v, "invalid operator '%s'", s);
}
static V *member(DoVM *v, V *x, const char *s, V *owner, bool field) {
  if (x->type != OBJECT)
    error_at(v, "expected object");
  for (V *k = x->klass; k; k = k->klass) {
    V *m = lookup(k, s);
    if (!m)
      continue;
    if (m->hidden && m->owner != owner)
      error_at(v, "private member '%s'", s);
    if (m->field != field)
      error_at(v, "invalid member access '%s'", s);
    return m;
  }
  error_at(v, "unknown member '%s'", s);
}
static V *execute(DoVM *, Code *, int, V *, V *);
V *invoke(DoVM *v, V *f, V *self, int argc, V **args) {
  int saved = v->sp;
  if (++v->depth > 96)
    error_at(v, "call depth limit");
  push(v, f);
  V *result;
  if (f->type == TYPE) {
    if (argc)
      error_at(v, "constructor takes no arguments");
    V *x = newval(v, OBJECT);
    x->klass = f;
    push(v, x);
    V *bases[64];
    int count = 0;
    for (V *k = f; k; k = k->klass) {
      if (count == 64)
        error_at(v, "inheritance depth limit");
      bases[count++] = k;
    }
    while (count) {
      V *k = bases[--count];
      for (int j = 0; j < k->len; j++) {
        Slot m = k->slots[j];
        if (m.val->field) {
          V *init = invoke(v, m.val, x, 0, NULL);
          bind_value(v, x, m.key->str, init);
        }
      }
    }
    result = x;
  } else {
    if (f->type != FUNC)
      error_at(v, "value is not callable");
    V *locals = newval(v, MAP);
    push(v, locals);
    if (self)
      bind_value(v, locals, "self", self);
    int pc = f->pc, j = 0;
    while (pc < f->code->count && f->code->ins[pc].op == O_PARAM) {
      if (j == argc)
        error_at(v, "missing argument");
      bind_value(v, locals, f->code->ins[pc++].text, args[j++]);
    }
    if (j != argc)
      error_at(v, "too many arguments");
    result = execute(v, f->code, pc, locals, f->owner);
  }
  v->sp = saved;
  v->depth--;
  return result;
}
static V *execute(DoVM *v, Code *c, int pc, V *locals, V *owner) {
  int base = v->sp;
  V *klass = NULL, *parent = NULL;
  while (pc < c->count) {
    Ins i = c->ins[pc++];
    v->ctx.pos = i.p;
    const char *s = i.text;
    int a = i.arg;
    if (++v->steps > 10000000)
      error_at(v, "instruction limit");
    if (v->used > v->threshold && !klass && !parent)
      collect(v);
    V *x, *y, *f, *r;
    char *end;
    switch (i.op) {
    case O_NONE:
      push(v, newval(v, NIL));
      break;
    case O_BOOL:
      push(v, boolean(v, a != 0));
      break;
    case O_INT: {
      errno = 0;
      long long n = strtoll(s, &end, 10);
      if (errno || *end || s == end)
        error_at(v, "invalid integer");
      push(v, number(v, n));
      break;
    }
    case O_REAL: {
      double d = strtod(s, &end);
      if (*end || s == end)
        error_at(v, "invalid float");
      push(v, realval(v, d));
      break;
    }
    case O_TEXT:
      push(v, string(v, s));
      break;
    case O_LOAD:
      x = lookup(locals, s);
      if (!x)
        x = lookup(v->globals, s);
      if (!x)
        error_at(v, "unknown name '%s'", s);
      push(v, x);
      break;
    case O_SAVE:
      bind_value(v, locals, s, pop(v, base));
      break;
    case O_POP:
      pop(v, base);
      break;
    case O_CHECK:
      x = pop(v, base);
      if (!EQ(s, type_name(x)))
        error_at(v, "expected %s, got %s", s, type_name(x));
      push(v, x);
      break;
    case O_GET:
      x = pop(v, base);
      member(v, x, s, owner, true);
      r = lookup(x, s);
      if (!r)
        error_at(v, "uninitialized field '%s'", s);
      push(v, r);
      break;
    case O_SET:
      y = pop(v, base);
      x = pop(v, base);
      member(v, x, s, owner, true);
      bind_value(v, x, s, y);
      break;
    case O_BINARY:
      y = pop(v, base);
      x = pop(v, base);
      push(v, binary(v, s, x, y));
      break;
    case O_UNARY:
      x = pop(v, base);
      push(v, EQ(s, "!") ? boolean(v, !truth(v, x))
                         : binary(v, "-", number(v, 0), x));
      break;
    case O_FALSE:
      if (!truth(v, pop(v, base)))
        pc = a;
      break;
    case O_JUMP:
      pc = a;
      break;
    case O_LIST:
    case O_DICT: {
      bool dict = i.op == O_DICT;
      if (a > v->sp - base || (dict && a % 2))
        error_at(v, "invalid container operands");
      r = newval(v, dict ? MAP : ARRAY);
      for (int j = v->sp - a; j < v->sp; j++) {
        x = v->stack[j];
        if (dict) {
          if (x->type != TEXT)
            error_at(v, "expected string key");
          bind_value(v, r, x->str, v->stack[++j]);
        } else
          append(v, r, NULL, x);
      }
      v->sp -= a;
      push(v, r);
      break;
    }
    case O_EXTENDS:
      parent = lookup(v->globals, s);
      if (!parent || parent->type != TYPE)
        error_at(v, "unknown base '%s'", s);
      break;
    case O_CLASS:
      klass = newval(v, TYPE);
      klass->klass = parent;
      parent = NULL;
      bind_value(v, v->globals, s, klass);
      break;
    case O_ENDCLASS:
      klass = NULL;
      break;
    case O_DEF:
    case O_FIELD:
      f = newval(v, FUNC);
      f->owner = klass;
      f->field = i.op == O_FIELD;
      f->hidden = i.hidden;
      f->pc = pc;
      f->code = c;
      if (klass)
        for (V *k = klass->klass; k; k = k->klass) {
          V *old = lookup(k, s);
          if (old && (old->field || f->field || old->hidden))
            error_at(v, "cannot override '%s'", s);
        }
      bind_value(v, klass ? klass : v->globals, s, f);
      pc = a;
      break;
    case O_CALL:
    case O_SEND: {
      bool send = i.op == O_SEND;
      if (a > v->sp - base - (int)send)
        error_at(v, "missing call operands");
      V **args = v->stack + v->sp - a;
      x = send ? args[-1] : NULL;
      f = send ? (x->type == OBJECT ? member(v, x, s, owner, false) : NULL)
               : lookup(v->globals, s);
      r = f ? invoke(v, f, x, a, args) : native(v, x, s, a, args);
      v->sp -= a + send;
      push(v, r);
      break;
    }
    case O_RETURN:
      if (!v->depth)
        error_at(v, "unexpected return");
      return pop(v, base);
    case O_HALT:
      if (v->depth || base != v->sp)
        error_at(v, "unbalanced bytecode");
      return NULL;
    default:
      error_at(v, "unexpected instruction");
    }
  }
  error_at(v, "missing return");
}
void run_code(DoVM *v, Code *c) {
  if (!v->globals)
    v->globals = newval(v, MAP);
  execute(v, c, 0, v->globals, NULL);
}
