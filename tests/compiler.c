#include "code.h"
#include <assert.h>
static Context ctx;
int main(void) {
  char s[1024] = {0};
  assert(fread(s, 1, 1023, stdin) > 0);
  if (setjmp(ctx.abort)) {
    puts(ctx.error);
    return 1;
  }
  static Bytes b;
  b = compile_source(&ctx, s);
  Code *c = decode(&ctx, b);
  assert(c->ins[0].op == O_DEF && c->ins[1].op == O_TEXT &&
         EQ(c->ins[1].text, "Hello"));
  assert(c->ins[c->count - 3].op == O_CALL &&
         EQ(c->ins[c->count - 3].text, "create"));
  if (!setjmp(ctx.abort)) {
    b.size--;
    decode(&ctx, b);
    return 1;
  }
  if (!setjmp(ctx.abort)) {
    compile_source(&ctx, "def<f>(x,x): {}");
    return 1;
  }
  assert(strstr(ctx.error, "duplicate"));
  if (!setjmp(ctx.abort)) {
    compile_source(&ctx,
                   "package P program is A so: def<f>: x:1 so do A->def:y");
    return 1;
  }
  assert(strstr(ctx.error, "unknown entry"));
  clear(&ctx);
  puts("compiler OK");
}
