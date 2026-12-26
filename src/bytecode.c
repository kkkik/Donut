#include "code.h"
// DOBC v1: little endian words. No native pointers or host struct padding.
static void put(unsigned char **p, uint32_t n) {
  for (int k = 0; k < 4; k++) {
    *(*p)++ = n & 255;
    n >>= 8;
  }
}
static int get(Context *c, unsigned char **p) {
  uint32_t n = 0;
  for (int k = 0; k < 4; k++)
    n |= (uint32_t)*(*p)++ << (k * 8);
  if (n > INT_MAX)
    fail(c, c->pos, "invalid bytecode integer");
  return (int)n;
}
Bytes encode(Context *c, Code *code) {
  size_t size = 8;
  for (int k = 0; k < code->count; k++)
    size += 18 + strlen(code->ins[k].text);
  unsigned char *data = alloc_mem(c, size), *p = data;
  memcpy(p, "DOBC", 4);
  p += 4;
  put(&p, 1);
  for (int k = 0; k < code->count; k++) {
    Ins i = code->ins[k];
    *p++ = i.op;
    *p++ = i.hidden;
    put(&p, i.p.line);
    put(&p, i.p.col);
    put(&p, i.arg);
    size_t len = strlen(i.text);
    put(&p, len);
    memcpy(p, i.text, len);
    p += len;
  }
  return (Bytes){data, size};
}
Code *decode(Context *c, Bytes bytes) {
  unsigned char *p = bytes.data;
  if (bytes.size < 8 || bytes.size > 4 * 1024 * 1024 || memcmp(p, "DOBC", 4))
    fail(c, c->pos, "invalid DOBC header");
  unsigned char *end = p + bytes.size;
  p += 4;
  if (get(c, &p) != 1)
    fail(c, c->pos, "unsupported DOBC version");
  Code *code = alloc_mem(c, sizeof(Code));
  code->ins = alloc_mem(c, (bytes.size / 18 + 1) * sizeof(Ins));
  while (p < end) {
    if (end - p < 18 || code->count >= LIMIT)
      fail(c, c->pos, "invalid instruction length");
    Ins *i = &code->ins[code->count++];
    i->op = *p++;
    i->hidden = *p++;
    i->p.line = get(c, &p);
    i->p.col = get(c, &p);
    i->arg = get(c, &p);
    int n = get(c, &p);
    if (n > end - p || memchr(p, 0, n) || i->op > O_HALT || i->hidden > 1 ||
        !i->p.line || !i->p.col)
      fail(c, c->pos, "corrupt instruction");
    i->text = copy_n(c, (char *)p, n);
    p += n;
  }
  if (!code->count || code->ins[code->count - 1].op != O_HALT)
    fail(c, c->pos, "missing halt");
  for (int k = 0; k < code->count; k++) {
    Ins i = code->ins[k];
    if ((i.op == O_JUMP || i.op == O_FALSE || i.op == O_FIELD ||
         i.op == O_DEF) &&
        (i.arg >= code->count ||
         ((i.op == O_FIELD || i.op == O_DEF) && i.arg <= k)))
      fail(c, i.p, "invalid jump target");
  }
  return code;
}
