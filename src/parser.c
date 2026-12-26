#include "core.h"
typedef struct {
  Context *ctx;
  Token *cur;
  int depth;
} Parser;
static bool is(Token t, const char *s) { return t.k != STRING && EQ(t.s, s); }
static bool take(Parser *p, const char *s) {
  if (!is(*p->cur, s))
    return false;
  p->cur++;
  return true;
}
static void want(Parser *p, const char *s) {
  if (!take(p, s))
    fail(p->ctx, p->cur->p, "expected '%s', got '%s'", s, p->cur->s);
}
static Token name(Parser *p) {
  if (p->cur->k != NAME)
    fail(p->ctx, p->cur->p, "expected name");
  return *p->cur++;
}
static Node *node(Parser *p, Tag tag, Token t) {
  Node *n = alloc_mem(p->ctx, sizeof(Node));
  n->tag = tag;
  n->t = t;
  return n;
}
static void enter(Parser *p) {
  if (++p->depth > 100)
    fail(p->ctx, p->cur->p, "nesting limit");
}
static Node *expr(Parser *, int), *stmt(Parser *);
static Node *items(Parser *p, const char *end, bool dict) {
  Node *head = NULL, **tail = &head;
  if (!take(p, end)) {
    do {
      *tail = expr(p, 0);
      tail = &(*tail)->next;
      if (dict) {
        want(p, ":");
        *tail = expr(p, 0);
        tail = &(*tail)->next;
      }
    } while (take(p, ","));
    want(p, end);
  }
  return head;
}
static int prec(Token t) {
  if (t.k != SYMBOL)
    return 0;
  if (is(t, "==") || is(t, "!="))
    return 1;
  if (strchr("<>", t.s[0]))
    return 2;
  if (is(t, "+") || is(t, "-"))
    return 3;
  if (strchr("*/%", t.s[0]))
    return 4;
  return 0;
}
static Node *expr(Parser *p, int min) {
  enter(p);
  Token t = *p->cur;
  Node *n = NULL;
  if (take(p, "-") || take(p, "!")) {
    n = node(p, UNARY, t);
    n->a = expr(p, 5);
  } else if (take(p, "(")) {
    n = expr(p, 0);
    want(p, ")");
  } else if (take(p, "[")) {
    n = node(p, LIST, t);
    n->a = items(p, "]", false);
  } else if (take(p, "{")) {
    n = node(p, DICT, t);
    n->a = items(p, "}", true);
  } else if (t.k == NAME) {
    p->cur++;
    n = node(p, LOAD, t);
    if (take(p, "(")) {
      n->tag = CALL;
      n->a = items(p, ")", false);
    }
  } else if (t.k == STRING || t.k == INT || t.k == FLOAT || is(t, "true") ||
             is(t, "false") || is(t, "None")) {
    p->cur++;
    n = node(p, LITERAL, t);
  } else
    fail(p->ctx, t.p, "expected expression");
  int chain = 0;
  for (;;) {
    if (++chain > 128)
      fail(p->ctx, t.p, "expression too long");
    if (take(p, "->")) {
      Node *m = node(p, FIELD, name(p));
      m->a = n;
      if (take(p, "(")) {
        m->tag = METHOD;
        m->b = items(p, ")", false);
      }
      n = m;
      continue;
    }
    int op = prec(*p->cur);
    if (op <= min)
      break;
    Node *m = node(p, BINARY, *p->cur++);
    m->a = n;
    m->b = expr(p, op);
    n = m;
  }
  p->depth--;
  return n;
}
static Node *sequence(Parser *p, bool block, bool members) {
  Node *head = NULL, **tail = &head;
  if (block)
    want(p, "{");
  while (p->cur->k != END && !(block && is(*p->cur, "}"))) {
    bool hidden = members && take(p, "private");
    Node *n = stmt(p);
    n->hidden = hidden;
    if (members && n->tag != VAR && n->tag != FUNCTION)
      fail(p->ctx, n->t.p, "expected field or method");
    *tail = n;
    tail = &n->next;
    if (!take(p, ","))
      break;
  }
  if (block)
    want(p, "}");
  return head;
}
static Node *function(Parser *p, bool shortform) {
  want(p, "<");
  Node *n = node(p, FUNCTION, name(p));
  want(p, ">");
  if (!shortform) {
    want(p, "(");
    Node **tail = &n->a;
    if (!take(p, ")")) {
      do {
        *tail = node(p, LOAD, name(p));
        tail = &(*tail)->next;
      } while (take(p, ","));
      want(p, ")");
    }
  }
  want(p, ":");
  if (!shortform)
    n->b = sequence(p, true, false);
  else {
    n->b = stmt(p);
    Node **tail = &n->b->next;
    while (is(*p->cur, ",") && p->cur[1].k == NAME) {
      p->cur++;
      Token owner = name(p);
      if (!EQ(owner.s, n->t.s))
        fail(p->ctx, owner.p, "expected continuation of %s", n->t.s);
      want(p, "->");
      *tail = stmt(p);
      tail = &(*tail)->next;
    }
  }
  return n;
}
static Node *stmt(Parser *p) {
  enter(p);
  Token t = *p->cur;
  Node *n;
  if (take(p, "def"))
    n = function(p, false);
  else if (take(p, "class")) {
    n = node(p, CLASS, name(p));
    if (take(p, "extends"))
      n->hint = name(p).s;
    n->a = sequence(p, true, true);
  } else if (take(p, "return")) {
    n = node(p, RETURN, t);
    n->a = expr(p, 0);
  } else if (take(p, "if") || take(p, "while")) {
    n = node(p, is(t, "if") ? IF : WHILE, t);
    n->a = expr(p, 0);
    n->b = sequence(p, true, false);
    if (n->tag == IF && take(p, "else"))
      n->c = sequence(p, true, false);
  } else if (t.k == NAME && (is(p->cur[1], ":") ||
                             (is(p->cur[1], "->") && p->cur[2].k == NAME &&
                              is(p->cur[3], ":")))) {
    p->cur++;
    n = node(p, VAR, t);
    if (take(p, "->")) {
      n->tag = STORE;
      n->b = node(p, LOAD, t);
      n->t = name(p);
    }
    want(p, ":");
    Token h = *p->cur;
    if (h.k == NAME &&
        (is(h, "str") || is(h, "bool") || is(h, "int") || is(h, "float") ||
         is(h, "list") || is(h, "dict")) &&
        !is(p->cur[1], "("))
      n->hint = (p->cur++)->s;
    n->a = expr(p, 0);
  } else if (is(t, "print") && !is(p->cur[1], "(")) {
    p->cur++;
    n = node(p, CALL, t);
    n->a = expr(p, 0);
  } else
    n = expr(p, 0);
  p->depth--;
  return n;
}
Node *parse(Context *c, const char *source) {
  Parser state = {c, lex(c, source), 0};
  Parser *p = &state;
  Node *n = node(p, SCRIPT, *p->cur);
  if (take(p, "package")) {
    n->tag = PROGRAM;
    n->hint = name(p).s;
    want(p, "program");
    want(p, "is");
    n->t = name(p);
    want(p, "so");
    want(p, ":");
    Node **tail = &n->a;
    do {
      want(p, "def");
      *tail = function(p, true);
      tail = &(*tail)->next;
    } while (take(p, ","));
    want(p, "so");
    want(p, "do");
    n->b = node(p, LOAD, name(p));
    want(p, "->");
    want(p, "def");
    want(p, ":");
    n->c = node(p, LOAD, name(p));
  } else
    n->a = sequence(p, false, false);
  if (p->cur->k != END)
    fail(c, p->cur->p, "unexpected '%s', expected comma or end", p->cur->s);
  return n;
}
