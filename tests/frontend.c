#include "core.h"
#include <assert.h>
static Context c;
int main(void) {
  char buf[1024] = {0};
  assert(fread(buf, 1, 1023, stdin) > 0);
  if (setjmp(c.abort)) {
    puts(c.error);
    return 1;
  }
  Node *r = parse(&c, buf);
  assert(r->tag == PROGRAM && EQ(r->c->t.s, "Test"));
  Node *f = r->a;
  assert(f->tag == FUNCTION && EQ(f->t.s, "create"));
  assert(f->b->tag == VAR && EQ(f->b->hint, "str") &&
         EQ(f->b->a->t.s, "Hello"));
  assert(EQ(f->b->next->a->t.s, "Text"));
  assert(parse(&c, "x: [1,2*3]")->a->a->a->next->tag == BINARY);
  if (!setjmp(c.abort)) {
    parse(&c, "x: 2,\ny = 4");
    return 1;
  }
  assert(strstr(c.error, "2:3:"));
  clear(&c);
  puts("frontend OK");
}
