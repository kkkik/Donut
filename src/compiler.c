#include "code.h"
static void unique(Context *c, Node *head, Node *n, bool all) {
  for (Node *m = head; m != n; m = m->next)
    if ((all || m->tag == CLASS || m->tag == FUNCTION) && EQ(m->t.s, n->t.s))
      fail(c, n->t.p, "duplicate declaration '%s'", n->t.s);
}
static void check(Context *c, Node *head, bool top, bool fn) {
  for (Node *n = head; n; n = n->next) {
    if (n->tag == RETURN && !fn)
      fail(c, n->t.p, "return outside function");
    if (n->tag == IF || n->tag == WHILE) {
      check(c, n->b, false, fn);
      check(c, n->c, false, fn);
    }
    if (n->tag != CLASS && n->tag != FUNCTION)
      continue;
    if (!top)
      fail(c, n->t.p, "nested declarations are unsupported");
    unique(c, head, n, false);
    if (n->tag == CLASS) {
      if (n->hint && EQ(n->hint, n->t.s))
        fail(c, n->t.p, "class cannot inherit itself");
      for (Node *m = n->a; m; m = m->next)
        unique(c, n->a, m, true);
      check(c, n->a, true, false);
    } else {
      for (Node *m = n->a; m; m = m->next) {
        unique(c, n->a, m, true);
        if (EQ(m->t.s, "self"))
          fail(c, m->t.p, "reserved receiver");
      }
      check(c, n->b, false, true);
    }
  }
}
const char *analyze(Context *c, Node *r) {
  check(c, r->a, true, false);
  if (r->tag == SCRIPT)
    return NULL;
  if (!EQ(r->t.s, r->b->t.s))
    fail(c, r->b->t.p, "program name mismatch");
  const char *entry = NULL;
  for (Node *f = r->a; f; f = f->next) {
    for (Node *s = f->b; s; s = s->next)
      if (s->tag == VAR && EQ(s->t.s, r->c->t.s)) {
        if (entry)
          fail(c, r->c->t.p, "ambiguous entry '%s'", r->c->t.s);
        entry = f->t.s;
        break;
      }
  }
  if (!entry)
    fail(c, r->c->t.p, "unknown entry '%s'", r->c->t.s);
  return entry;
}
typedef struct {
  Context *c;
  Code *code;
  int depth;
} Builder;
static Ins *emit(Builder *b, Node *n, Op op, int arg, const char *s) {
  if (b->code->count >= LIMIT)
    fail(b->c, n->t.p, "instruction limit");
  Ins *i = b->code->ins + b->code->count++;
  *i = (Ins){op, n->t.p, arg, s ? s : "", n->hidden};
  return i;
}
static void value(Builder *, Node *);
static int values(Builder *b, Node *n) {
  int count = 0;
  for (; n; n = n->next) {
    value(b, n);
    count++;
  }
  return count;
}
static void value(Builder *b, Node *n) {
  if (++b->depth > 256)
    fail(b->c, n->t.p, "expression depth limit");
  char *s = n->t.s;
  Op op;
  int count;
  switch (n->tag) {
  case LITERAL:
    op = n->t.k == STRING  ? O_TEXT
         : n->t.k == INT   ? O_INT
         : n->t.k == FLOAT ? O_REAL
         : EQ(s, "None")   ? O_NONE
                           : O_BOOL;
    emit(b, n, op, EQ(s, "true"), s);
    break;
  case LOAD:
    emit(b, n, O_LOAD, 0, s);
    break;
  case FIELD:
    value(b, n->a);
    emit(b, n, O_GET, 0, s);
    break;
  case BINARY:
    value(b, n->a);
    value(b, n->b);
    emit(b, n, O_BINARY, 0, s);
    break;
  case UNARY:
    value(b, n->a);
    emit(b, n, O_UNARY, 0, s);
    break;
  case METHOD:
    value(b, n->a);
    count = values(b, n->b);
    emit(b, n, O_SEND, count, s);
    break;
  case CALL:
  case LIST:
  case DICT:
    count = values(b, n->a);
    emit(b, n,
         n->tag == LIST   ? O_LIST
         : n->tag == DICT ? O_DICT
                          : O_CALL,
         count, s);
    break;
  default:
    fail(b->c, n->t.p, "expected a value");
  }
  b->depth--;
}
static void body(Builder *b, Node *head, bool members) {
  Code *code = b->code;
  for (Node *n = head; n; n = n->next) {
    char *s = n->t.s;
    Ins *skip = NULL;
    int start = code->count;
    switch (n->tag) {
    case FUNCTION:
      skip = emit(b, n, O_DEF, 0, s);
      for (Node *a = n->a; a; a = a->next)
        emit(b, a, O_PARAM, 0, a->t.s);
      body(b, n->b, false);
      emit(b, n, O_NONE, 0, NULL);
      emit(b, n, O_RETURN, 0, NULL);
      skip->arg = code->count;
      break;
    case CLASS:
      if (n->hint)
        emit(b, n, O_EXTENDS, 0, n->hint);
      emit(b, n, O_CLASS, 0, s);
      body(b, n->a, true);
      emit(b, n, O_ENDCLASS, 0, NULL);
      break;
    case VAR:
    case STORE:
      if (members)
        skip = emit(b, n, O_FIELD, 0, s);
      if (n->b)
        value(b, n->b);
      value(b, n->a);
      if (n->hint)
        emit(b, n, O_CHECK, 0, n->hint);
      if (members) {
        emit(b, n, O_RETURN, 0, NULL);
        skip->arg = code->count;
      } else
        emit(b, n, n->tag == STORE ? O_SET : O_SAVE, 0, s);
      break;
    case RETURN:
      value(b, n->a);
      emit(b, n, O_RETURN, 0, NULL);
      break;
    case WHILE:
    case IF:
      value(b, n->a);
      skip = emit(b, n, O_FALSE, 0, NULL);
      body(b, n->b, false);
      if (n->tag == WHILE)
        emit(b, n, O_JUMP, start, NULL);
      if (n->c) {
        Ins *end = emit(b, n, O_JUMP, 0, NULL);
        skip->arg = code->count;
        body(b, n->c, false);
        skip = end;
      }
      skip->arg = code->count;
      break;
    default:
      value(b, n);
      emit(b, n, O_POP, 0, NULL);
    }
  }
}
Code *lower(Context *c, Node *r, const char *entry) {
  Code *code = alloc_mem(c, sizeof(Code));
  code->ins = alloc_mem(c, LIMIT * sizeof(Ins));
  Builder b = {c, code, 0};
  body(&b, r->a, false);
  if (entry) {
    emit(&b, r->c, O_CALL, 0, entry);
    emit(&b, r->c, O_POP, 0, NULL);
  }
  emit(&b, r, O_HALT, 0, NULL);
  return code;
}
Bytes compile_source(Context *c, const char *src) {
  Node *r = parse(c, src);
  const char *entry = analyze(c, r);
  return encode(c, lower(c, r, entry));
}
