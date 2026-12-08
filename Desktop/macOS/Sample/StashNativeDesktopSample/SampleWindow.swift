import AppKit
import WebKit
import StashNativeDesktop

final class SampleWindow: NSWindow, WKScriptMessageHandler, WKNavigationDelegate, NSWindowDelegate {
    private var webView: WKWebView?
    private var uiURL: URL?
    private var request: URLSessionDataTask?
    private var requestGeneration = 0

    init() {
        super.init(contentRect: NSRect(x: 0, y: 0, width: 1000, height: 800),
                   styleMask: [.titled, .closable, .miniaturizable, .resizable], backing: .buffered, defer: false)
        title = "Stash Native SDK · \(StashNative.getVersion())"
        minSize = NSSize(width: 520, height: 560)
        isReleasedWhenClosed = false
        delegate = self
        center()
        let config = WKWebViewConfiguration()
        config.userContentController.add(self, name: "stashSample")
        let view = WKWebView(frame: .zero, configuration: config)
        view.navigationDelegate = self
        view.autoresizingMask = [.width, .height]
        contentView = view
        webView = view
        let packaged = Bundle.main.resourceURL?.appendingPathComponent("sample-ui/index.html")
        let source = URL(fileURLWithPath: #filePath).deletingLastPathComponent()
            .appendingPathComponent("../../../shared/sample-ui/index.html").standardized
        uiURL = packaged.flatMap { FileManager.default.fileExists(atPath: $0.path) ? $0 : nil } ?? source
        if let page = uiURL { view.loadFileURL(page, allowingReadAccessTo: page.deletingLastPathComponent()) }
        EventLog.shared.onUIEvent = { [weak self] entry in
            self?.send(["type": "event", "event": entry.type, "summary": entry.summary,
                        "presented": StashNative.sharedInstance().isCurrentlyPresented])
        }
    }

    func windowWillClose(_ notification: Notification) {
        requestGeneration += 1
        request?.cancel()
        EventLog.shared.onUIEvent = nil
        webView?.configuration.userContentController.removeScriptMessageHandler(forName: "stashSample")
        StashNative.sharedInstance().shutdown()
    }

    private func send(_ message: [String: Any]) {
        guard let data = try? JSONSerialization.data(withJSONObject: message, options: [.sortedKeys]),
              let json = String(data: data, encoding: .utf8) else { return }
        webView?.evaluateJavaScript("window.stashSampleReceive(\(json))", completionHandler: nil)
    }

    func webView(_ webView: WKWebView, decidePolicyFor navigationAction: WKNavigationAction,
                 decisionHandler: @escaping (WKNavigationActionPolicy) -> Void) {
        guard navigationAction.targetFrame?.isMainFrame == true,
              navigationAction.request.url?.standardizedFileURL == uiURL?.standardizedFileURL else {
            decisionHandler(.cancel)
            return
        }
        decisionHandler(.allow)
    }

    func userContentController(_ userContentController: WKUserContentController, didReceive message: WKScriptMessage) {
        guard message.frameInfo.isMainFrame, message.webView === webView,
              message.frameInfo.request.url?.standardizedFileURL == uiURL?.standardizedFileURL,
              let body = message.body as? [String: Any], let action = body["action"] as? String else { return }
        switch action {
        case "ready": boot()
        case "ui-ready": uiReady()
        case "save": persist(body)
        case "generate": generate(body)
        case "cancel": requestGeneration += 1; request?.cancel(); request = nil
        case "copy": copy(body)
        case "clear": EventLog.shared.clear()
        default: presentation(action, body: body)
        }
    }

    private func uiReady() {
        if let tab = argumentValue("-stash-tab") {
            let encoded = Self.jsonString(tab)
            webView?.evaluateJavaScript("document.querySelector('[data-tab=' + \(encoded) + ']').click()")
        }
        if CommandLine.arguments.contains("-stash-ui-proof") { runUIProof() }
    }

    private func copy(_ body: [String: Any]) {
        if let text = body["text"] as? String, text.utf8.count <= 1_048_576 {
            NSPasteboard.general.clearContents()
            NSPasteboard.general.setString(text, forType: .string)
        }
    }

    private func presentation(_ action: String, body: [String: Any]) {
        switch action {
        case "open": open(body)
        case "dismiss": StashNative.sharedInstance().dismiss()
        case "reset": StashNative.sharedInstance().resetPresentationState()
        case "inspect": StashNative.setInspectableWebViewsEnabled(body["enabled"] as? Bool ?? false)
        case "hosted":
            StashNative.sharedInstance().openCard(withURL: "https://test.stashpreview.com/",
                                                configJSON: body["config"] as? String ?? "{}")
        case "matrix":
            StashNative.sharedInstance().openCard(
                withURL: ProofRunner.testPageUrl("stash_validation_matrix.html") + "?auto=1",
                configJSON: localConfig(body["config"] as? String))
        default: break
        }
    }

    private static func jsonString(_ text: String) -> String {
        guard let data = try? JSONSerialization.data(withJSONObject: [text]),
              let json = String(data: data, encoding: .utf8) else { return "\"\"" }
        return String(json.dropFirst().dropLast())
    }

    private func boot() {
        var response: [String: Any] = ["type": "boot", "platform": "macos", "version": StashNative.getVersion(),
                                      "appId": SampleSettings.defaultAppId,
                                      "ingressSecret": SampleSettings.defaultIngressSecret]
        do {
            if let saved = try SampleVault.load() { response["state"] = saved }
        } catch { response["storageError"] = true }
        send(response)
    }

    private func persist(_ body: [String: Any]) {
        guard let text = body["state"] as? String,
              let data = text.data(using: .utf8),
              (try? JSONSerialization.jsonObject(with: data)) is [String: Any] else { return }
        do { try SampleVault.save(text) } catch { send(["type": "storage-error"]) }
    }

    private func localConfig(_ text: String?) -> String {
        var config: [String: Any] = [:]
        if let data = text?.data(using: .utf8),
           let parsed = try? JSONSerialization.jsonObject(with: data) as? [String: Any] { config = parsed }
        config["allowFileUrls"] = true
        guard let data = try? JSONSerialization.data(withJSONObject: config),
              let result = String(data: data, encoding: .utf8) else { return "{\"allowFileUrls\":true}" }
        return result
    }

    private func open(_ body: [String: Any]) {
        guard let text = body["url"] as? String, let url = URL(string: text),
              url.scheme?.lowercased() == "https", url.host?.isEmpty == false else {
            send(["type": "error", "message": "Enter a valid HTTPS checkout URL."])
            return
        }
        if body["mode"] as? String == "browser" {
            StashNative.sharedInstance().openBrowser(withURL: text)
        } else {
            StashNative.sharedInstance().openCard(withURL: text, configJSON: body["config"] as? String ?? "{}")
        }
    }

    private func generate(_ body: [String: Any]) {
        guard let identifier = body["id"] as? Int, let appId = body["appId"] as? String,
              let secret = body["ingressSecret"] as? String, let payload = body["payload"] as? String,
              payload.utf8.count <= 1_048_576 else { return }
        requestGeneration += 1
        let generation = requestGeneration
        request?.cancel()
        request = LinkGenerator.generateCheckoutUrl(
            environment: body["production"] as? Bool == true ? .production : .test,
            appId: appId, ingressSecret: secret, payload: payload, webshop: body["webshop"] as? Bool ?? false
        ) { [weak self] result in
            guard let self = self, generation == self.requestGeneration, self.isVisible else { return }
            self.request = nil
            switch result {
            case .success(let url): self.send(["type": "generated", "id": identifier, "url": url])
            case .failure(let error): self.send(["type": "generated", "id": identifier, "error": error.message])
            }
        }
    }

    private func runUIProof() {
        let script = "window.stashSampleProof()"
        webView?.evaluateJavaScript(script) { result, error in
            let passed = error == nil && (result as? Bool) == true
            print("STASH-UI: RESULT: \(passed ? "PASS" : "FAIL")")
            fflush(stdout)
            exit(passed ? 0 : 1)
        }
    }
}
