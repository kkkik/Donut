import SwiftUI
import UIKit

struct Editor: View {
    let file: URL
    let arabic: Bool
    @State private var source = ""
    @State private var console = ""
    @State private var running = false
    @State private var loaded = false

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            SourceView(source: $source)
                .environment(\.layoutDirection, .leftToRight)
                .disabled(!loaded)
                .clipShape(RoundedRectangle(cornerRadius: 14))
            HStack {
                Label(arabic ? "وحدة التحكم" : "Console", systemImage: "terminal")
                Spacer()
                if running { ProgressView() }
                Button(action: run) {
                    Label(arabic ? "تشغيل" : "Run", systemImage: "play.fill")
                }.buttonStyle(.borderedProminent).disabled(!loaded || running)
            }
            ScrollView([.vertical, .horizontal]) {
                Text(console).font(.system(.body, design: .monospaced))
                    .textSelection(.enabled).padding(12)
            }
            .frame(maxWidth: .infinity, minHeight: 86, maxHeight: 180, alignment: .topLeading)
            .background(Color(uiColor: .secondarySystemBackground), in: RoundedRectangle(cornerRadius: 14))
        }
        .padding().navigationTitle(file.lastPathComponent)
        .navigationBarTitleDisplayMode(.inline)
        .toolbar {
            ToolbarItem(placement: .navigationBarTrailing) { ShareLink(item: file) }
            ToolbarItemGroup(placement: .keyboard) {
                Spacer()
                Button(arabic ? "تم" : "Done") {
                    UIApplication.shared.sendAction(#selector(UIResponder.resignFirstResponder),
                                                    to: nil, from: nil, for: nil)
                }
            }
        }
        .onAppear {
            do { source = try String(contentsOf: file, encoding: .utf8); loaded = true }
            catch { console = error.localizedDescription }
        }
        .onChange(of: source) { value in
            guard loaded else { return }
            do { try value.write(to: file, atomically: true, encoding: .utf8) }
            catch { console = error.localizedDescription }
        }
    }

    private func run() {
        let code = source
        running = true
        Task {
            let output = await Task.detached(priority: .userInitiated) { Runner.run(code) }.value
            console = output
            running = false
        }
    }
}

private struct SourceView: UIViewRepresentable {
    @Binding var source: String

    func makeCoordinator() -> Coordinator { Coordinator($source) }

    func makeUIView(context: Context) -> UITextView {
        let view = UITextView()
        view.delegate = context.coordinator
        view.font = .monospacedSystemFont(ofSize: 16, weight: .regular)
        view.backgroundColor = .secondarySystemBackground
        view.textContainerInset = UIEdgeInsets(top: 14, left: 10, bottom: 14, right: 10)
        view.autocorrectionType = .no
        view.spellCheckingType = .no
        view.autocapitalizationType = .none
        view.smartQuotesType = .no
        view.smartDashesType = .no
        view.smartInsertDeleteType = .no
        view.semanticContentAttribute = .forceLeftToRight
        view.textAlignment = .left
        return view
    }

    func updateUIView(_ view: UITextView, context: Context) {
        if view.text != source {
            view.text = source
            context.coordinator.highlight(view)
        }
    }

    final class Coordinator: NSObject, UITextViewDelegate {
        private var source: Binding<String>
        private let words = try! NSRegularExpression(
            pattern: #""(?:\\.|[^"\\])*"|#[^\n]*|\b(?:package|program|is|so|def|do|class|extends|private|return|if|else|while|true|false|None|int|float|bool|str|list|dict|print|Text)\b"#
        )

        init(_ source: Binding<String>) { self.source = source }

        func textViewDidChange(_ view: UITextView) {
            guard view.markedTextRange == nil else { return }
            source.wrappedValue = view.text
            highlight(view)
        }

        func highlight(_ view: UITextView) {
            let storage = view.textStorage
            let range = NSRange(location: 0, length: storage.length)
            storage.beginEditing()
            storage.addAttribute(.foregroundColor, value: UIColor.label, range: range)
            let text = storage.string
            for match in words.matches(in: text, range: range) {
                let first = (text as NSString).character(at: match.range.location)
                let color: UIColor = first == 34 ? .systemTeal : first == 35 ? .secondaryLabel : .systemPink
                storage.addAttribute(.foregroundColor, value: color, range: match.range)
            }
            storage.endEditing()
        }
    }
}
