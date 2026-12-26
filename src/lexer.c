#include "core.h"
struct Block {
  Block *next;
  max_align_t align;
};
void *alloc_mem(Context *c, size_t n) {
  if (n > 64 * 1024 * 1024 - c->bytes)
    fail(c, c->pos, "allocation limit");
  Block *b = calloc(1, sizeof(Block) + n);
  if (!b)
    fail(c, c->pos, "out of memory");
  c->bytes += n;
  b->next = c->blocks;
  c->blocks = b;
  return b + 1;
}
void restore_arena(Context *c, Block *mark, size_t bytes) {
  while (c->blocks != mark) {
    Block *b = c->blocks;
    c->blocks = b->next;
    free(b);
  }
  c->bytes = bytes;
}
void clear(Context *c) { restore_arena(c, NULL, 0); }
char *copy_n(Context *c, const char *s, size_t n) {
  return memcpy(alloc_mem(c, n + 1), s, n);
}
_Noreturn void fail(Context *c, Pos p, const char *fmt, ...) {
  int n = snprintf(c->error, sizeof c->error, "%d:%d: ", p.line ? p.line : 1,
                   p.col ? p.col : 1);
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(c->error + n, sizeof c->error - n, fmt, ap);
  va_end(ap);
  longjmp(c->abort, 1);
}
static bool keyword(char *s) {
  const char *words[] = {"package", "program", "is",      "so",      "def",
                         "do",      "class",   "extends", "private", "return",
                         "if",      "else",    "while",   "true",    "false",
                         "None",    NULL};
  for (int i = 0; words[i]; i++)
    if (EQ(s, words[i]))
      return true;
  return false;
}
Token *lex(Context *c, const char *source) {
  size_t len = strlen(source);
  if (len > 1024 * 1024)
    fail(c, (Pos){1, 1}, "source exceeds 1 MiB");
  size_t cap = len > LIMIT ? LIMIT : len;
  Token *tokens = alloc_mem(c, (cap + 4) * sizeof(Token));
  int count = 0;
  const unsigned char *s = (const unsigned char *)source, *line = s;
  int row = 1;
  while (1) {
    Pos p = {row, (int)(s - line) + 1};
    c->pos = p;
    if (!*s) {
      tokens[count] = (Token){END, "", p};
      return tokens;
    }
    if (*s == '#') {
      while (*s && *s != '\n')
        s++;
      continue;
    }
    if (isspace(*s)) {
      if (*s++ == '\n') {
        row++;
        line = s;
      }
      continue;
    }
    if (count >= LIMIT)
      fail(c, p, "too many tokens");
    const unsigned char *start = s;
    Kind k = SYMBOL;
    char *value = NULL;
    if (isalpha(*s) || *s == '_') {
      k = NAME;
      while (isalnum(*s) || *s == '_')
        s++;
    } else if (isdigit(*s)) {
      k = INT;
      while (isdigit(*s))
        s++;
      if (*s == '.' && isdigit(s[1])) {
        k = FLOAT;
        s++;
        while (isdigit(*s))
          s++;
      }
    } else if (*s == '"') {
      k = STRING;
      start = ++s;
      while (*s && *s != '"' && *s != '\n') {
        if (*s == '\\') {
          s++;
          if (!*s || !strchr("nrt\\\"", *s))
            fail(c, p, "invalid string escape");
        }
        s++;
      }
      if (*s != '"')
        fail(c, p, "unterminated string");
      value = alloc_mem(c, s - start + 1);
      char *out = value;
      while (start < s) {
        unsigned char x = *start++;
        if (x == '\\') {
          x = *start++;
          x = x == 'n' ? '\n' : x == 'r' ? '\r' : x == 't' ? '\t' : x;
        }
        *out++ = x;
      }
      s++;
    } else if ((*s == '-' && s[1] == '>') ||
               (strchr("!=<>", *s) && s[1] == '='))
      s += 2;
    else if (strchr("!<>:,+-*/%()[]{}", *s))
      s++;
    else
      fail(c, p, "unexpected byte 0x%02x", *s);
    if (!value)
      value = copy_n(c, (const char *)start, s - start);
    if (k == NAME && keyword(value))
      k = KW;
    tokens[count++] = (Token){k, value, p};
  }
}
