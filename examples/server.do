def<home>(body): {
    return "<!doctype html><html lang=\"ar\" dir=\"rtl\"><meta charset=\"utf-8\"><title>Donut</title><h1>أهلاً من Donut</h1><p>" + Text(time()) + "</p></html>"
},
app: Server(8787),
app->route("GET", "/", home),
app->route("GET", "/health", "ok"),
app->serve()
