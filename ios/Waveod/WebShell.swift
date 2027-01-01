import SwiftUI
import UniformTypeIdentifiers
import WebKit

/// The phone screens (studio/ui/src/phone/, built into the bundle's `phone` folder) in a web view.
/// The page reaches the paired computer through `Bridge`; with none paired it plays its demonstration.
struct WebShell: UIViewRepresentable {
    func makeUIView(context: Context) -> WKWebView {
        let configuration = WKWebViewConfiguration()
        configuration.setURLSchemeHandler(BundleFiles(), forURLScheme: "app")
        configuration.userContentController.addScriptMessageHandler(ScanMessages(), contentWorld: .page, name: "scan")
        configuration.userContentController.addScriptMessageHandler(Bridge(), contentWorld: .page, name: "bridge")
        let view = WKWebView(frame: .zero, configuration: configuration)
        view.isOpaque = false
        view.backgroundColor = .clear
        view.scrollView.isScrollEnabled = false
        view.scrollView.contentInsetAdjustmentBehavior = .never   // the page keeps to the safe area itself
        #if DEBUG
        view.isInspectable = true
        #endif
        view.load(URLRequest(url: URL(string: "app://waveod/phone.html")!))
        PythonHost.shared.onEvent = { [weak view] event in
            guard let data = try? JSONSerialization.data(withJSONObject: event),
                  let json = String(data: data, encoding: .utf8) else { return }
            view?.evaluateJavaScript("window.dispatchEvent(new CustomEvent('waveod', { detail: \(json) }))")
        }
        return view
    }

    func updateUIView(_ uiView: WKWebView, context: Context) {}
}

/// Serves the bundle's `phone` folder, and nothing outside it.
final class BundleFiles: NSObject, WKURLSchemeHandler {
    private let root = Bundle.main.resourceURL!.appending(path: "phone", directoryHint: .isDirectory).standardizedFileURL

    func webView(_ webView: WKWebView, start task: any WKURLSchemeTask) {
        guard let url = task.request.url else { return }
        let file = root.appending(path: url.path).standardizedFileURL
        guard file.path.hasPrefix(root.path), let data = try? Data(contentsOf: file) else {
            task.didFailWithError(URLError(.fileDoesNotExist))
            return
        }
        let type = UTType(filenameExtension: file.pathExtension)?.preferredMIMEType ?? "application/octet-stream"
        let headers = ["Content-Type": type, "Content-Length": String(data.count), "Access-Control-Allow-Origin": "*"]
        task.didReceive(HTTPURLResponse(url: url, statusCode: 200, httpVersion: "HTTP/1.1", headerFields: headers)!)
        task.didReceive(data)
        task.didFinish()
    }

    func webView(_ webView: WKWebView, stop task: any WKURLSchemeTask) {}
}
