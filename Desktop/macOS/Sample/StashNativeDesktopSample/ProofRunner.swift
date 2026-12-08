//
//  ProofRunner.swift
//  StashNativeDesktopSample
//
//  -stash-auto <local|sizes|remote|secure>: hands-free proof runs for CI and humans. Prints
//  "STASH-PROOF <mode>: RESULT: PASS|FAIL" and exits with 0 / 1.
//
//    local   offline validation matrix page over the sample window, expects the full bridge round trip
//    sizes   offline card_states page: the card is resting, expands, and collapses back to the
//            resting size, measured through getTelemetry(). -stash-hold keeps each state on screen
//            for 4 s, for screenshots.
//    remote  -stash-url <https://...>: the page must load (navigation, pageLoaded)
//    secure  file:// without allowFileUrls and http:// are both refused with the checkout closed
//

import AppKit
import StashNativeDesktop

final class ProofRunner {
    private let mode: String
    private let remoteUrl: String?
    private let timeout: TimeInterval = 25
    private var phase = 0

    init(mode: String, remoteUrl: String?) {
        self.mode = mode
        self.remoteUrl = remoteUrl
    }

    static let sizesConfig = "{\"preferredContentHeight\":360,\"maximumContentHeight\":0,\"allowFileUrls\":true}"

    /// Offline pages: next to the executable when the sample was packaged (the CI artifact ships
    /// them in test-pages/), otherwise the source tree the binary was built from.
    static func testPageUrl(_ name: String) -> String {
        if let page = Bundle.main.resourceURL?.appendingPathComponent("test-pages/\(name)"),
           FileManager.default.fileExists(atPath: page.path) { return page.absoluteString }
        if let executableDir = Bundle.main.executableURL?.deletingLastPathComponent() {
            let packaged = executableDir.appendingPathComponent("test-pages/\(name)")
            if FileManager.default.fileExists(atPath: packaged.path) {
                return packaged.absoluteString
            }
        }
        let sourceDir = URL(fileURLWithPath: #filePath).deletingLastPathComponent()
        let page = sourceDir.appendingPathComponent("../../../shared/test-pages/\(name)").standardized
        return page.absoluteString
    }

    private func log(_ line: String) {
        print("STASH-PROOF \(mode): \(line)")
        fflush(stdout)
    }

    private func finish(_ pass: Bool, _ detail: String) {
        log("RESULT: \(pass ? "PASS" : "FAIL") (\(detail))")
        log("events: \(EventLog.shared.types.joined(separator: " -> "))")
        StashNativeDesktop_Shutdown()
        exit(pass ? 0 : 1)
    }

    func start() {
        EventLog.shared.onEvent = { [weak self] entry in
            self?.log("event \(entry.summary)")
            self?.evaluate()
        }
        DispatchQueue.main.asyncAfter(deadline: .now() + timeout) { [weak self] in
            self?.finish(false, "timeout after \(Int(self?.timeout ?? 0))s")
        }
        switch mode {
        case "local":
            let url = ProofRunner.testPageUrl("stash_validation_matrix.html") + "?auto=1"
            log("opening stash_validation_matrix.html?auto=1 with allowFileUrls")
            StashNative.sharedInstance().openCard(withURL: url, configJSON: "{\"allowFileUrls\":true}")
        case "sizes":
            let hold = CommandLine.arguments.contains("-stash-hold") ? "?hold=1" : ""
            log("opening card_states.html\(hold) with allowFileUrls")
            // A low resting height and the expanded card on all available height, so both states fit
            // and differ in any host window, a small test machine's included.
            StashNative.sharedInstance().openCard(withURL: ProofRunner.testPageUrl("card_states.html") + hold,
                                                  configJSON: ProofRunner.sizesConfig)
        case "remote":
            guard let url = remoteUrl, !url.isEmpty else {
                finish(false, "pass -stash-url <https://checkout url>")
                return
            }
            // The generated link carries a signed token: name the origin only.
            log("opening \(EventLog.Entry.origin(of: url))")
            StashNative.sharedInstance().openCard(withURL: url, config: nil)
        case "secure":
            phase = 1
            let url = ProofRunner.testPageUrl("stash_validation_matrix.html")
            log("opening stash_validation_matrix.html without allowFileUrls")
            StashNative.sharedInstance().openCard(withURL: url, config: nil)
        default:
            finish(false, "unknown mode, use local | sizes | remote | secure")
        }
    }

    /// Adjacent navigation entries collapse into one (a redirect chain or a retry reports
    /// several); every other event stays, so duplicates cannot pass as the expected sequence.
    private func collapsedTypes() -> [String] {
        var out: [String] = []
        for type in EventLog.shared.types where !(type == "navigation" && out.last == "navigation") {
            out.append(type)
        }
        return out
    }

    /// A test page's own verdict (the named field), carried in the paymentSuccess payload.
    private func pageResult(_ field: String) -> String {
        guard let payload = EventLog.shared.entries.first(where: { $0.type == "paymentSuccess" })?.payload,
              let range = payload.range(of: "\"\(field)\":\"") else { return "no \(field) result" }
        return String(payload[range.upperBound...].prefix { $0 != "\"" })
    }

    private func evaluate() {
        let types = collapsedTypes()
        let presented = StashNative.sharedInstance().isCurrentlyPresented
        if types.contains("networkError") && mode != "secure" {
            finish(false, "network error")
            return
        }
        switch mode {
        case "local":
            evaluateLocal(types: types, presented: presented)
        case "sizes":
            if types.contains("paymentSuccess") {
                let sizes = pageResult("sizes")
                finish(sizes.hasPrefix("ok"), "resting, expanded, collapsed: \(sizes)")
            }
        case "remote":
            if types.contains("pageLoaded") {
                StashNative.sharedInstance().dismiss()
                finish(types.first == "navigation" && presented, "checkout loaded")
            }
        case "secure":
            evaluateSecure(types: types, presented: presented)
        default:
            break
        }
    }

    /// lock() reports nothing to the host; the page's own bridge checks ride on the result.
    private func evaluateLocal(types: [String], presented: Bool) {
        let expected = ["navigation", "pageLoaded", "paymentSuccess"]
        guard types.count >= expected.count else { return }
        let bridge = pageResult("bridge")
        let passed = Array(types.prefix(expected.count)) == expected && !presented && bridge.hasPrefix("ok")
        finish(passed, passed ? "bridge round trip completed (\(bridge)), checkout closed"
                              : "unexpected sequence or bridge check: \(bridge)")
    }

    private func evaluateSecure(types: [String], presented: Bool) {
        // Each phase ends with navigationBlocked followed by networkError and no presentation.
        let phaseEvents = Array(types.suffix(from: min(types.count, (phase - 1) * 2)))
        guard phaseEvents.count >= 2 else { return }
        let passed = phaseEvents[0] == "navigationBlocked" && phaseEvents[1] == "networkError" && !presented
        if !passed {
            finish(false, "phase \(phase) expected navigationBlocked -> networkError")
            return
        }
        if phase == 1 {
            phase = 2
            log("phase 1 ok: file:// refused; opening http://example.com")
            StashNative.sharedInstance().openCard(withURL: "http://example.com/", config: nil)
        } else {
            finish(true, "file:// and http:// refused, checkout never presented")
        }
    }
}
