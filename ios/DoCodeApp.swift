import SwiftUI
import UniformTypeIdentifiers

extension UTType {
    static let donutSource = UTType(exportedAs: "dev.kkkik.donut.source", conformingTo: .plainText)
}

@main
struct DoCodeApp: App {
    @AppStorage("arabic") private var arabic = true

    var body: some Scene {
        WindowGroup {
            Library(arabic: $arabic)
                .environment(\.layoutDirection, arabic ? .rightToLeft : .leftToRight)
                .environment(\.locale, Locale(identifier: arabic ? "ar" : "en"))
                .tint(Color(red: 0.82, green: 0.19, blue: 0.37))
        }
    }
}

private struct Library: View {
    @Binding var arabic: Bool
    @State private var files: [URL] = []
    @State private var path: [URL] = []
    @State private var picking = false
    @State private var creating = false
    @State private var name = ""
    @State private var problem = ""
    @AppStorage("seeded") private var seeded = false
    private let fm = FileManager.default
    private var folder: URL { fm.urls(for: .documentDirectory, in: .userDomainMask)[0] }

    var body: some View {
        NavigationStack(path: $path) {
            List {
                Section(arabic ? "ملفات Donut" : "Donut files") {
                    ForEach(files, id: \.self) { file in
                        NavigationLink(value: file) {
                            Label(file.lastPathComponent, systemImage: "doc.text")
                        }
                    }
                }
                Button { picking = true } label: {
                    Label(arabic ? "استيراد ملف" : "Import file", systemImage: "square.and.arrow.down")
                }
            }
            .navigationTitle("DoCode")
            .navigationDestination(for: URL.self) { file in
                Editor(file: file, arabic: arabic).id(file)
            }
            .toolbar {
                ToolbarItem(placement: .navigationBarLeading) {
                    Button(arabic ? "English" : "العربية") { arabic.toggle() }
                }
                ToolbarItem(placement: .navigationBarTrailing) {
                    Button { name = ""; creating = true } label: {
                        Label(arabic ? "جديد" : "New", systemImage: "plus")
                    }
                }
            }
        }
        .onAppear {
            do {
                if !seeded {
                    if let sample = Bundle.main.url(forResource: "hello", withExtension: "do") {
                        try store("hello", String(contentsOf: sample, encoding: .utf8), open: false)
                    }
                    seeded = true
                }
                try reload()
            } catch { problem = error.localizedDescription }
        }
        .alert(arabic ? "ملف جديد" : "New file", isPresented: $creating) {
            TextField(arabic ? "اسم الملف" : "File name", text: $name)
            Button(arabic ? "إنشاء" : "Create") {
                do { try store(name, "print(\"Hello\")") }
                catch { problem = error.localizedDescription }
            }
            Button(arabic ? "إلغاء" : "Cancel", role: .cancel) {}
        }
        .alert(arabic ? "تعذّر فتح الملف" : "File error", isPresented: Binding(
            get: { !problem.isEmpty }, set: { if !$0 { problem = "" } }
        )) { Button(arabic ? "حسنًا" : "OK") {} } message: { Text(problem) }
        .fileImporter(isPresented: $picking, allowedContentTypes: [.donutSource, .plainText]) { result in
            do { try importFile(result.get()) } catch { problem = error.localizedDescription }
        }
        .onOpenURL { url in
            do { try importFile(url) } catch { problem = error.localizedDescription }
        }
    }

    private func reload() throws {
        files = try fm.contentsOfDirectory(at: folder, includingPropertiesForKeys: nil,
                                           options: [.skipsHiddenFiles])
            .filter { $0.pathExtension.lowercased() == "do" }
            .sorted { $0.lastPathComponent < $1.lastPathComponent }
    }

    private func importFile(_ url: URL) throws {
        let access = url.startAccessingSecurityScopedResource()
        defer { if access { url.stopAccessingSecurityScopedResource() } }
        guard url.isFileURL, url.pathExtension.lowercased() == "do",
              (try url.resourceValues(forKeys: [.fileSizeKey]).fileSize ?? Int.max) <= 1_048_576
        else { throw CocoaError(.fileReadUnsupportedScheme) }
        let source = try String(contentsOf: url, encoding: .utf8)
        guard !source.utf8.contains(0) else { throw CocoaError(.fileReadCorruptFile) }
        if files.contains(url) { path = [url]; return }
        try store(url.deletingPathExtension().lastPathComponent, source)
    }

    private func store(_ raw: String, _ source: String, open: Bool = true) throws {
        let trimmed = raw.trimmingCharacters(in: .whitespacesAndNewlines)
        let base = trimmed.lowercased().hasSuffix(".do") ? String(trimmed.dropLast(3)) : trimmed
        guard !base.isEmpty, !base.hasPrefix("."), !base.contains("/"), !base.contains(":")
        else { throw CocoaError(.fileWriteInvalidFileName) }
        var file = folder.appendingPathComponent(base + ".do")
        var suffix = 2
        while fm.fileExists(atPath: file.path) {
            file = folder.appendingPathComponent("\(base)-\(suffix).do")
            suffix += 1
        }
        try source.write(to: file, atomically: true, encoding: .utf8)
        try reload()
        if open { path = [file] }
    }
}
