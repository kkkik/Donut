set -eu
port=$((20000 + $$ % 20000))
url=http://127.0.0.1:$port
cat >build/http.do <<DO
def<echo>(body): { return body->upper() },
app: Server($port),
app->route("GET","/","ready"),
app->route("POST","/echo",echo),
app->serve(4)
DO
./donut run build/http.do &
pid=$!
trap 'kill "$pid" 2>/dev/null || true' EXIT
for i in 1 2 3 4 5 6 7 8 9 10; do
 if curl -fs --max-time 2 "$url/" >build/response; then break; fi
 sleep 0.1
done
test "$(cat build/response)" = ready
echo "print(get(\"$url/\")), print(post(\"$url/echo\",\"hello\"))" >build/client.do
test "$(./donut run build/client.do)" = readyHELLO
test "$(curl -s --max-time 2 -w '%{http_code}' -o /dev/null "$url/missing")" = 404
wait "$pid"
trap - EXIT
echo 'HTTP OK'
