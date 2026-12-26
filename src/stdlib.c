#include "vm.h"
void release_io(DoVM *v) { (void)v; }
V *native(DoVM *v, V *x, const char *s, int n, V **a) {
  if (!x && n == 1 && EQ(s, "Text"))
    return display(v, a[0]);
  if (!x && n == 1 && EQ(s, "print")) {
    write_text(v, display(v, a[0])->str);
    return newval(v, NIL);
  }
  error_at(v, "unknown call '%s'", s);
}
