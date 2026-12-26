import Foundation

@main
enum BridgeTest {
    static func main() throws {
        let source = try String(contentsOfFile: "examples/hello.do", encoding: .utf8)
        precondition(Runner.run(source) == "Hello")
        precondition(Runner.run("print(1/0)").contains("division by zero"))
        precondition(Runner.run("system(\"true\")").contains("unavailable"))
        precondition(Runner.run("print(\"مرحبا\")") == "مرحبا")
        print("Swift → C → Swift OK")
    }
}
