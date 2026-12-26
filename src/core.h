#ifndef DONUT_CORE_H
#define DONUT_CORE_H
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define EQ(x, y) (strcmp((x), (y)) == 0)
#define LIMIT 65536
typedef struct {
  int line, col;
} Pos;
typedef struct Block Block;
typedef struct {
  jmp_buf abort;
  Block *blocks;
  size_t bytes;
  char error[512];
  Pos pos;
} Context;
void *alloc_mem(Context *, size_t);
char *copy_n(Context *, const char *, size_t);
void restore_arena(Context *, Block *, size_t);
void clear(Context *);
_Noreturn void fail(Context *, Pos, const char *, ...);
typedef enum { END, NAME, KW, INT, FLOAT, STRING, SYMBOL } Kind;
typedef struct {
  Kind k;
  char *s;
  Pos p;
} Token;
Token *lex(Context *, const char *);
typedef enum {
  SCRIPT,
  PROGRAM,
  FUNCTION,
  CLASS,
  VAR,
  STORE,
  RETURN,
  IF,
  WHILE,
  LITERAL,
  LOAD,
  CALL,
  METHOD,
  FIELD,
  LIST,
  DICT,
  BINARY,
  UNARY
} Tag;
typedef struct Node Node;
struct Node {
  Tag tag;
  Token t;
  char *hint;
  bool hidden;
  Node *a, *b, *c, *next;
};
Node *parse(Context *, const char *);
#endif
