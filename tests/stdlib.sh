set -eu
test "$(./donut run examples/variables.do)" = '{"name":"Donut","total":5.5,"ready":true}'
test "$(./donut run examples/objects.do)" = 4
test "$(./donut run examples/terminal.do Ada)" = 'Hello Ada'
test "$(printf 'Joe\n' | ./donut run examples/terminal.do)" = 'Name? Hello Joe'
cat >build/library.do <<'DO'
data: {"msg":"أهلًا", "v":[None,false,1.5,3]},
data->get("v")->append(true),
write_file("build/data.json",json_encode(data)),
copy: json_decode(read_file("build/data.json")),
print(copy->get("msg")),
print(copy->get("v")->pop()),
print("nice"->upper()),
print(pow(sqrt(16),2)),
print(env("DONUT_TEST")),
print(system("true")),
print(time()>0),
print(json_decode("\"\\uD83C\\uDF69\""))
DO
test "$(DONUT_TEST=ok ./donut run build/library.do)" = 'أهلًاtrueNICE16ok0true🍩'
echo 'exit(7)' >build/exit.do
rc=0; ./donut run build/exit.do || rc=$?
test "$rc" = 7
echo 'stdlib OK'
