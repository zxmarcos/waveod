import Foundation
import Network
import WebKit

/// Looks for waveod servers: whatever answers on the chosen TCP port (47815 unless changed), with TLS unless the
/// user turned it off. Nothing is sent. The certificate is self-signed, so it is not checked here; pairing will pin
/// its fingerprint.
enum ServerScan {
    struct Target: Sendable {
        var port: NWEndpoint.Port = 47815
        var secure = true
    }

    /// The addresses of the local network that answer. At most the 254 around this device's Wi-Fi address.
    static func scan(_ target: Target) async -> [String] {
        guard let own = wifiAddress() else { return [] }
        let base = own.split(separator: ".").dropLast().joined(separator: ".")
        var waiting = (1...254).map { "\(base).\($0)" }[...]
        var found: [String] = []
        await withTaskGroup(of: String?.self) { group in
            func next() {
                if let host = waiting.popFirst() { group.addTask { await answers(host, target) ? host : nil } }
            }
            for _ in 0..<48 { next() }
            for await host in group {
                if let host { found.append(host) }
                next()
            }
        }
        return found.sorted { $0.compare($1, options: .numeric) == .orderedAscending }
    }

    static func answers(_ host: String, _ target: Target) async -> Bool {
        let queue = DispatchQueue(label: "waveod.scan")
        let tls = NWProtocolTLS.Options()
        sec_protocol_options_set_verify_block(tls.securityProtocolOptions, { _, _, done in done(true) }, queue)
        let connection = NWConnection(host: NWEndpoint.Host(host), port: target.port,
                                      using: target.secure ? NWParameters(tls: tls) : .tcp)
        return await withCheckedContinuation { continuation in
            let once = Once()
            @Sendable func finish(_ up: Bool) {
                guard once.first() else { return }
                connection.cancel()
                continuation.resume(returning: up)
            }
            connection.stateUpdateHandler = { state in
                switch state {
                case .ready: finish(true)
                case .failed, .cancelled: finish(false)
                default: break
                }
            }
            connection.start(queue: queue)
            queue.asyncAfter(deadline: .now() + 2) { finish(false) }
        }
    }

    private static func wifiAddress() -> String? {
        var first: UnsafeMutablePointer<ifaddrs>?
        guard getifaddrs(&first) == 0 else { return nil }
        defer { freeifaddrs(first) }
        for entry in sequence(first: first, next: { $0?.pointee.ifa_next }) {
            guard let item = entry?.pointee, let address = item.ifa_addr, address.pointee.sa_family == UInt8(AF_INET),
                  String(cString: item.ifa_name).hasPrefix("en") else { continue }
            var text = [CChar](repeating: 0, count: Int(NI_MAXHOST))
            guard getnameinfo(address, socklen_t(address.pointee.sa_len), &text, socklen_t(text.count), nil, 0,
                              NI_NUMERICHOST) == 0 else { continue }
            let ip = String(decoding: text.prefix { $0 != 0 }.map { UInt8(bitPattern: $0) }, as: UTF8.self)
            if !ip.hasPrefix("169.254.") { return ip }
        }
        return nil
    }

    private final class Once: @unchecked Sendable {
        private let lock = NSLock()
        private var done = false
        func first() -> Bool {
            lock.withLock {
                defer { done = true }
                return !done
            }
        }
    }
}

/// The page's `scan` calls, `{port, tls}`: they scan the network, or with `host` try one typed address.
final class ScanMessages: NSObject, WKScriptMessageHandlerWithReply {
    func userContentController(_ controller: WKUserContentController,
                               didReceive message: WKScriptMessage) async -> (Any?, String?) {
        // the app's own page only, not a frame within it
        guard message.frameInfo.isMainFrame, message.frameInfo.securityOrigin.protocol == "app" else {
            return (nil, "refused")
        }
        let body = message.body as? [String: Any]
        var target = ServerScan.Target()
        if let number = body?["port"] as? Int {
            guard let port = UInt16(exactly: number).flatMap(NWEndpoint.Port.init(rawValue:)), number > 0 else {
                return (nil, "bad port")
            }
            target.port = port
        }
        target.secure = body?["tls"] as? Bool ?? true
        if let host = body?["host"] as? String {
            return (await ServerScan.answers(host, target) ? [host] : [String](), nil)
        }
        return (await ServerScan.scan(target), nil)
    }
}
