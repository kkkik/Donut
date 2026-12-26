import Foundation

private final class Console {
    private var remaining = 128 * 1024
    private(set) var text = ""
    func append(_ bytes: UnsafePointer<CChar>) {
        guard remaining > 0 else { return }
        let value = String(cString: bytes)
        if value.utf8.count >= remaining {
            text += String(decoding: value.utf8.prefix(remaining), as: UTF8.self) + "…"
            remaining = 0
        } else {
            remaining -= value.utf8.count
            text += value
        }
    }
}

enum Runner {
    static func run(_ source: String) -> String {
        let console = Console()
        let context = Unmanaged.passUnretained(console).toOpaque()
        guard let vm = do_new({ bytes, raw in
            guard let bytes, let raw else { return }
            Unmanaged<Console>.fromOpaque(raw).takeUnretainedValue().append(bytes)
        }, context) else { return "1:1: out of memory" }
        defer { do_free(vm) }
        let status = do_run(vm, source)
        let error = String(cString: do_error(vm))
        if !error.isEmpty { return console.text + (console.text.isEmpty ? "" : "\n") + error }
        if status != 0 { return console.text + "\nexit(\(status))" }
        return console.text
    }
}
