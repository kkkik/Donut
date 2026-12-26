set -eu
reject() {
 printf '%s\n' "$1" >build/reject.do
 if ./donut run build/reject.do >build/stdout 2>build/error; then
  echo "unexpected success: $1" >&2; exit 1
 fi
 grep -Eq 'reject.do:[0-9]+:[0-9]+: ' build/error
 grep -Fq "$2" build/error || { cat build/error; exit 1; }
}
reject 'x: str 2' 'expected str, got int'
reject 'print("unterminated)' '1:7: unterminated'
reject 'x: 1,
print(noSuchName)' '2:7: unknown name'
reject 'package P program is A so: def<f>: x:1, def<g>: x:2 so do A->def:x' 'ambiguous entry'
reject 'package P program is A so: def<f>: x:1, bad -> print(x) so do A->def:x' 'expected continuation'
reject 'package P program is A so: def<f>: x:1 so do B->def:x' 'program name mismatch'
reject 'class A extends A {}' 'inherit itself'
reject 'class A { private def<f>(): {} }, A()->f()' 'private member'
reject 'class A { private x: 2 }, class B extends A {def<f>(): {return self->x}}, B()->f()' 'private member'
reject 'def<f>(x): { return f(x) }, f(0)' 'depth limit'
reject 'return 2' 'return outside'
reject 'print(9223372036854775807 + 1)' 'overflow'
reject 'print(5/0)' 'division by zero'
reject 'print([0]->get(-1))' 'index out of bounds'
reject 'json_decode("[1,]")' 'invalid JSON'
reject 'a: [], a->append(a), json_encode(a)' 'cyclic'
cat >build/features.do <<'DO'
def<fact>(n): { if n<=1 {return 1} else {return n*fact(n-1)} },
class A { def<value>(): {return 1} },
class B extends A { def<value>(): {return 2} },
i: 0, while i<5000 {a: [], a->append(a), i: i+1},
print(1+3*2), print(fact(6)), print(B()->value()),
print(json_encode({"s":"Hello, world","v":[1.5,true,None]}))
DO
./donut build build/features.do
test "$(./docode build/features.dobc)" = '77202{"s":"Hello, world","v":[1.5,true,null]}'
printf 'DOBC\002\000\000\000' >build/bad.dobc
if ./docode build/bad.dobc 2>build/error; then exit 1; fi
grep -Fq 'unsupported DOBC version' build/error
printf 'def<f>(a): {return a*2}\nprint(f(3))\nprint(1/0)\nprint(f(4))\n' | ./donut repl >build/result 2>build/error
test "$(cat build/result)" = 68
grep -q 'division by zero' build/error
echo 'edge cases OK'
