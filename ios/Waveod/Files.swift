import UIKit
import UniformTypeIdentifiers

/// Studio's page inside the app asks the computer to open and save files, which there means this device's: what
/// Studio would pick in a dialog is picked here and uploaded, and what it saves comes back to be put somewhere.
@MainActor
enum Files {
    /// the calls that open a file dialog, and whether it takes several
    private static let pickers: [String: Bool] = [
        "pick_preset": false, "pick_backup": false, "pick_firmware": false, "pick_dump": false, "pick_nam": false,
        "pick_ir": false, "pick_midi": false, "pick_modules": true, "favorite_import": false, "theme_open": false,
    ]

    static func call(_ operation: String, _ args: Any) async -> [String: Any] {
        let python = PythonHost.shared
        var picked: [URL] = []
        // only a device with full access may send files: without it, the computer says so and nothing is picked
        if let several = pickers[operation],
           (await python.call("status")["result"] as? [String: Any])?["level"] as? String == "full" {
            picked = await Picker.shared.open(several: several)
        }
        var reply = picked.isEmpty
            ? await python.call("call", [operation, args])
            : await python.call("call_files", [operation, args, picked.map { $0.path(percentEncoded: false) }])
        picked.forEach { try? FileManager.default.removeItem(at: $0) }
        if let saved = reply.removeValue(forKey: "saved") as? [String], !saved.isEmpty {
            let urls = saved.map { URL(filePath: $0) }
            await Picker.shared.save(urls)
            urls.forEach { try? FileManager.default.removeItem(at: $0) }
        }
        return reply
    }
}

/// The system's document picker, one at a time.
@MainActor
private final class Picker: NSObject, UIDocumentPickerDelegate {
    static let shared = Picker()
    private var waiting: CheckedContinuation<[URL], Never>?

    func open(several: Bool) async -> [URL] {
        let picker = UIDocumentPickerViewController(forOpeningContentTypes: [.item], asCopy: true)
        picker.allowsMultipleSelection = several
        return await present(picker)
    }

    func save(_ files: [URL]) async {
        _ = await present(UIDocumentPickerViewController(forExporting: files, asCopy: true))
    }

    private func present(_ picker: UIDocumentPickerViewController) async -> [URL] {
        let scene = UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first
        var top = scene?.keyWindow?.rootViewController
        while let next = top?.presentedViewController { top = next }
        guard waiting == nil, let top else { return [] }
        picker.delegate = self
        return await withCheckedContinuation { continuation in
            waiting = continuation
            top.present(picker, animated: true)
        }
    }

    func documentPicker(_ controller: UIDocumentPickerViewController, didPickDocumentsAt urls: [URL]) {
        finish(urls)
    }

    func documentPickerWasCancelled(_ controller: UIDocumentPickerViewController) {
        finish([])
    }

    private func finish(_ urls: [URL]) {
        waiting?.resume(returning: urls)
        waiting = nil
    }
}
