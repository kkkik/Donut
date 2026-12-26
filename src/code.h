#ifndef DONUT_CODE_H
#define DONUT_CODE_H
#include "core.h"
typedef enum {
  O_NONE,
  O_BOOL,
  O_INT,
  O_REAL,
  O_TEXT,
  O_LOAD,
  O_SAVE,
  O_CHECK,
  O_GET,
  O_SET,
  O_CALL,
  O_SEND,
  O_BINARY,
  O_UNARY,
  O_LIST,
  O_DICT,
  O_POP,
  O_JUMP,
  O_FALSE,
  O_CLASS,
  O_EXTENDS,
  O_ENDCLASS,
  O_FIELD,
  O_DEF,
  O_PARAM,
  O_RETURN,
  O_HALT
} Op;
typedef struct {
  Op op;
  Pos p;
  int arg;
  const char *text;
  int hidden;
} Ins;
typedef struct {
  int count;
  Ins *ins;
} Code;
typedef struct {
  unsigned char *data;
  size_t size;
} Bytes;
const char *analyze(Context *, Node *);
Code *lower(Context *, Node *, const char *);
Bytes encode(Context *, Code *);
Code *decode(Context *, Bytes);
Bytes compile_source(Context *, const char *);
#endif
