names: args(),
if names->len() > 0 {
    print("Hello " + names->get(0))
} else {
    print("Hello " + input("Name? "))
}
