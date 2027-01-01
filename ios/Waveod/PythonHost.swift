import Foundation

/// The embedded Python, running waveod_studio/mobile/host.py: one JSON object per line over two pipes.
@MainActor
final class PythonHost {
    static let shared = PythonHost()

    /// events from Python ("state", "link", "code")
    var onEvent: (([String: Any]) -> Void)?

    private let toPython = Pipe()
    private let fromPython = Pipe()
    private var waiting: [Int: CheckedContinuation<Data, Never>] = [:]
    private var next = 0
    private var buffer = Data()

    private init() {
        setenv("WAVEOD_IN", String(toPython.fileHandleForReading.fileDescriptor), 1)
        setenv("WAVEOD_OUT", String(fromPython.fileHandleForWriting.fileDescriptor), 1)
        let resources = Bundle.main.resourcePath!
        let report = URL.temporaryDirectory.appending(path: "python.txt").path()
        let thread = Thread {
            _ = waveod_run_script(resources + "/python", resources + "/app/main.py", report)
        }
        thread.stackSize = 4 << 20
        thread.start()
        fromPython.fileHandleForReading.readabilityHandler = { handle in
            let data = handle.availableData
            DispatchQueue.main.async {
                MainActor.assumeIsolated { PythonHost.shared.received(data) }
            }
        }
    }

    /// `{id, ok, result | code, message}`
    func call(_ name: String, _ args: [Any] = []) async -> [String: Any] {
        next += 1
        let id = next
        guard var line = try? JSONSerialization.data(withJSONObject: ["id": id, "name": name, "args": args]) else {
            return ["ok": false, "code": "error", "message": "bad call"]
        }
        line.append(0x0A)
        let reply = await withCheckedContinuation { continuation in
            waiting[id] = continuation
            try? toPython.fileHandleForWriting.write(contentsOf: line)
        }
        return (try? JSONSerialization.jsonObject(with: reply)) as? [String: Any] ?? ["ok": false]
    }

    private func received(_ data: Data) {
        buffer.append(data)
        while let end = buffer.firstIndex(of: 0x0A) {
            let line = Data(buffer[buffer.startIndex..<end])
            buffer.removeSubrange(buffer.startIndex...end)
            guard let object = (try? JSONSerialization.jsonObject(with: line)) as? [String: Any] else { continue }
            if let id = object["id"] as? Int {
                waiting.removeValue(forKey: id)?.resume(returning: line)
            } else {
                onEvent?(object)
            }
        }
    }
}
