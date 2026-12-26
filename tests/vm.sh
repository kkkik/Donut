set -eu
printf Hello >build/expected
./donut run examples/hello.do >build/direct
cmp build/expected build/direct
cp examples/hello.do build/hello.do
./donut build build/hello.do
./docode build/hello.dobc >build/loaded
cmp build/expected build/loaded
printf 'x: 3\nprint(x*2)\n' | ./donut repl >build/repl
test "$(cat build/repl)" = 6
cat >build/object.do <<'DO'
class Base {private x: int 0, def<bump>(): {self->x: self->x+1, return self->x}},
class Child extends Base { def<twice>(): {return self->bump()*2} },
o: Child(), i: 0, while i<5000 {i: o->bump()}, print(o->twice())
DO
test "$(./donut run build/object.do)" = 10002
echo ',print(o->x)' >>build/object.do
if ./donut run build/object.do >/dev/null 2>build/err; then exit 1; fi
grep -q 'private member' build/err
echo 'VM OK'
