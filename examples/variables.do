name: str "Donut",
prices: list [2, 3.5],
order: dict {"name": name, "total": prices->get(0) + prices->get(1)},
order->set("ready", true),
print(json_encode(order))
