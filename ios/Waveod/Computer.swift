import Foundation
import Security
import UIKit
import WebKit

/// The paired computers' credentials (mobile/book.py), in the Keychain. The page never sees them.
enum Credentials {
    private static var query: [String: Any] {
        [kSecClass as String: kSecClassGenericPassword,
        kSecAttrService as String: "org.waveod.ios",
        kSecAttrAccount as String: "computer"]
    }

    static func load() -> [String: Any]? {
        var wanted = query
        wanted[kSecReturnData as String] = true
        var found: CFTypeRef?
        guard SecItemCopyMatching(wanted as CFDictionary, &found) == errSecSuccess, let data = found as? Data
        else { return nil }
        return (try? JSONSerialization.jsonObject(with: data)) as? [String: Any]
    }

    static func save(_ credentials: [String: Any]) -> Bool {
        guard let data = try? JSONSerialization.data(withJSONObject: credentials) else { return false }
        SecItemDelete(query as CFDictionary)
        var item = query
        item[kSecValueData as String] = data
        item[kSecAttrAccessible as String] = kSecAttrAccessibleWhenUnlockedThisDeviceOnly
        return SecItemAdd(item as CFDictionary, nil) == errSecSuccess
    }

    static func delete() {
        SecItemDelete(query as CFDictionary)
    }
}

/// The page's `bridge` calls, `{name, args}`, answered `{ok, result | code, message}`.
final class Bridge: NSObject, WKScriptMessageHandlerWithReply {
    /// what goes to Python as it is; `connect` is never the page's to call
    private static let passed: Set<String> = ["status", "presets", "block", "load", "edit", "run_action"]

    @MainActor
    static func start() async {
        if let active = await book("read")?["active"] as? [String: Any] {
            _ = await PythonHost.shared.call("connect", [active])
        }
    }

    /// one step on the paired computers (mobile/book.py), kept in the Keychain unless it only reads
    @MainActor
    private static func book(_ op: String, _ arg: Any = NSNull()) async -> [String: Any]? {
        let reply = await PythonHost.shared.call("book", [Credentials.load() ?? NSNull(), op, arg])
        guard reply["ok"] as? Bool == true, let result = reply["result"] as? [String: Any],
              let kept = result["book"] as? [String: Any] else { return nil }
        if op != "read", !Credentials.save(kept) { return nil }
        return result
    }

    /// connect to the computer now in use, or to none
    @MainActor
    private static func follow(_ result: [String: Any]) async -> [String: Any] {
        if let active = result["active"] as? [String: Any] {
            return await PythonHost.shared.call("connect", [active])
        }
        return await PythonHost.shared.call("disconnect")
    }

    func userContentController(_ controller: WKUserContentController,
                               didReceive message: WKScriptMessage) async -> (Any?, String?) {
        guard message.frameInfo.isMainFrame, message.frameInfo.securityOrigin.protocol == "app",
              let body = message.body as? [String: Any], let name = body["name"] as? String else {
            return (nil, "refused")
        }
        let args = body["args"] as? [Any] ?? []
        let python = PythonHost.shared
        switch name {
        case "appearance":              // [light]: the status bar follows the page's theme
            UserDefaults.standard.set(args.first as? Bool == true, forKey: "light")
            return (["ok": true], nil)
        case "pair":                    // [host, port, secure]
            guard args.count == 3 else { return (nil, "refused") }
            var reply = await python.call("pair", args + [UIDevice.current.name])
            if reply["ok"] as? Bool == true, let credentials = reply["result"] as? [String: Any] {
                reply["result"] = NSNull()
                if let result = await Bridge.book("add", credentials) {
                    _ = await Bridge.follow(result)
                } else {
                    reply = ["ok": false, "code": "error", "message": "Keychain"]
                }
            }
            return (reply, nil)
        case "computers":               // the paired computers, without their secrets
            guard let result = await Bridge.book("read") else { return (nil, "Keychain") }
            return (["ok": true, "result": result["computers"] ?? []], nil)
        case "set_port", "use", "forget":   // [port] of the computer in use, or [id]
            guard let arg = args.first,
                  let result = await Bridge.book(name == "set_port" ? "port" : name, arg) else { return (nil, "refused") }
            return (await Bridge.follow(result), nil)
        case "reconnect":
            await Bridge.start()
            return (["ok": true], nil)
        case "call":                    // [operation, args]: Studio's own page, with this device's files
            guard args.count == 2, let operation = args[0] as? String else { return (nil, "refused") }
            return (await Files.call(operation, args[1]), nil)
        case "open_url":                // [url]: a web page, in the browser
            guard let text = args.first as? String, let url = URL(string: text),
                  ["http", "https"].contains(url.scheme?.lowercased()) else { return (nil, "refused") }
            await UIApplication.shared.open(url)
            return (["ok": true], nil)
        default:
            guard Self.passed.contains(name) else { return (nil, "refused") }
            return (await python.call(name, args), nil)
        }
    }
}
