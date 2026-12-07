import XCTest
import RegressionSupport
import StashNative

final class ScannerTests: XCTestCase {
    @MainActor func testPreviewDetachesAfterQueuedCaptureStops() async throws {
        let value = await withCheckedContinuation { continuation in
            StashScannerCaptureOrderingProbe { continuation.resume(returning: $0) }
        }
        let result = try XCTUnwrap(value as? [String: Bool])
        for key in ["stopEntered", "disposalDeferred", "stoppedBeforeDetach", "finalStopOnly", "detachedOnMain"] {
            XCTAssertEqual(result[key], true, key)
        }
    }

    @MainActor func testDefaultAndEmptyTextKeepExistingCopy() throws {
        let config = StashNativeScannerConfig()
        XCTAssertTrue(config.showCallout)
        config.headerText = ""
        config.calloutTitle = ""
        config.calloutSubtitle = ""
        config.cameraUnavailableText = ""
        config.connectedText = ""
        config.invalidCodeText = ""
        for options in [nil, config] {
            let result = try XCTUnwrap(StashScannerConfiguredLayoutProbe(
                CGSize(width: 400, height: 560), options) as? [String: Any])
            XCTAssertEqual(result["headerText"] as? String, "Scan QR code")
            XCTAssertEqual(result["calloutTitle"] as? String, "Scan the webshop code")
            XCTAssertEqual(result["calloutSubtitle"] as? String, "Keep the QR code centered inside the frame.")
            XCTAssertEqual(result["showCallout"] as? Bool, true)
            XCTAssertEqual(result["spinnerOnly"] as? Bool, true)
            XCTAssertEqual(result["cameraUnavailableText"] as? String, "Camera unavailable")
            XCTAssertEqual(result["unavailableMessageHidden"] as? Bool, true)
            XCTAssertEqual(result["connectedText"] as? String, "Connected")
            XCTAssertEqual(result["invalidCodeText"] as? String, "Not valid linking code")
            XCTAssertEqual(result["invalidBounded"] as? Bool, true)
            XCTAssertEqual(result["invalidHiddenByConfirmation"] as? Bool, true)
        }
    }

    @MainActor func testCustomCopyWrapsAndHiddenCalloutReclaimsSpace() throws {
        let config = StashNativeScannerConfig()
        config.headerText = "Propojte svůj účet"
        config.calloutTitle = "Naskenujte kód obchodu"
        config.calloutSubtitle = "Umístěte QR kód doprostřed rámečku.\nاستخدم رمز المتجر"
        config.cameraUnavailableText = "Kamera není dostupná"
        config.connectedText = "Připojeno"
        config.invalidCodeText = "Neplatný kód pro propojení"
        let copy = try XCTUnwrap(config.copy() as? StashNativeScannerConfig)
        config.headerText = "changed"
        config.cameraUnavailableText = nil
        config.connectedText = nil
        config.invalidCodeText = nil
        XCTAssertEqual(copy.headerText, "Propojte svůj účet")
        XCTAssertEqual(copy.cameraUnavailableText, "Kamera není dostupná")
        XCTAssertEqual(copy.connectedText, "Připojeno")
        XCTAssertEqual(copy.invalidCodeText, "Neplatný kód pro propojení")
        for size in [CGSize(width: 320, height: 480), CGSize(width: 400, height: 330),
                     CGSize(width: 400, height: 560), CGSize(width: 660, height: 330)] {
            copy.showCallout = true
            let shown = try XCTUnwrap(StashScannerConfiguredLayoutProbe(size, copy) as? [String: Any])
            XCTAssertEqual(shown["headerText"] as? String, copy.headerText)
            XCTAssertEqual(shown["calloutTitle"] as? String, copy.calloutTitle)
            XCTAssertEqual(shown["calloutSubtitle"] as? String, copy.calloutSubtitle)
            XCTAssertEqual(shown["cameraUnavailableText"] as? String, copy.cameraUnavailableText)
            XCTAssertEqual(shown["unavailableMessageHidden"] as? Bool, true)
            XCTAssertEqual(shown["connectedText"] as? String, copy.connectedText)
            XCTAssertEqual(shown["invalidCodeText"] as? String, copy.invalidCodeText)
            XCTAssertEqual(shown["invalidBounded"] as? Bool, true, "\(size)")
            XCTAssertEqual(shown["controlsSeparate"] as? Bool, true, "\(size)")
            XCTAssertEqual(shown["bounded"] as? Bool, true, "\(size)")
            XCTAssertEqual(shown["snapshot"] as? Bool, true)
            copy.showCallout = false
            let hidden = try XCTUnwrap(StashScannerConfiguredLayoutProbe(size, copy) as? [String: Any])
            XCTAssertEqual(hidden["showCallout"] as? Bool, false)
            XCTAssertEqual(hidden["controlsSeparate"] as? Bool, true)
            XCTAssertEqual(hidden["bounded"] as? Bool, true)
            XCTAssertEqual(hidden["calloutTitle"] as? String, "")
            XCTAssertGreaterThanOrEqual(try XCTUnwrap(hidden["frameWidth"] as? Double),
                                       try XCTUnwrap(shown["frameWidth"] as? Double))
        }
    }

    @MainActor func testDetectionDismissalCancellationAndErrorCallbacks() async throws {
        let value = await withCheckedContinuation { continuation in
            StashScannerLifecycleProbe { continuation.resume(returning: $0) }
        }
        let result = try XCTUnwrap(value as? [String: Bool])
        for key in ["errorKeepsCard", "emptyIgnored", "waitsForConfirmation", "waitsForDismissal", "scannedOnce",
                    "closedBeforeCallback", "stopped", "cancelledOnce", "resetSilent"] {
            XCTAssertEqual(result[key], true, key)
        }
    }

    // Android runs the same vectors in LinkingCodeTest.java; keep both in step.
    private static let code = "7RbnFq_zSBXt0th5MIiWJ_iFFkFwv-vG21ASk4I-Ch3ToNXVjcVyEwgxQ4emYW3" +
        "NInR-ll2uTC1l5Tb3I3kObmvh5ywkJSRahe5FsgzsVbMrVWDaUP0="
    private static let page = "https://hub.tacticusgame.com/verify-custom-login?redirect="
    private static let shop = "https://hub.example.com/verify-custom-login?redirect="

    func testLinkingPagesAndDeepLinksYieldOnlyTheCode() {
        let code = Self.code, page = Self.page, shop = Self.shop
        let upper = code.replacingOccurrences(of: "=", with: "%3D")
        let lower = code.replacingOccurrences(of: "=", with: "%3d")
        let valid: [(String, String)] = [
            (page + "tacticusshop%3A%2F%2Flogin%3Fcode%3D" + upper, code),
            (page + "tacticusshop%3a%2f%2flogin%3fcode%3d" + lower, code),
            (page + "tacticusshop%3A%2F%2Flogin%3Fcode%3D" + upper + "\n", code),
            ("  " + page + "tacticusshop%3A%2F%2Flogin%3Fcode%3D" + upper + "\r\n", code),
            ("tacticusshop://login?code=" + code, code),
            (shop + "game%3A%2F%2Flogin%3Fcode%3Dabc%253D", "abc="),
            (shop + "game%3A%2F%2Flogin%3Fcode%3Da%252Bb%3D", "a+b="),
            (shop + "game%3A%2F%2Flogin%3Fcode%3Da%2Bb", "a+b"),
            (shop + "game://login?code=a+b", "a+b"),
            (shop + "tacticusshop://login?code=abc=", "abc="),
            ("https://hub.example.com/verify-custom-login?lang=en&redirect=" +
                "game%3A%2F%2Flogin%3Fsource%3Dshop%26code%3Dabc%26next%3D1&utm=x", "abc"),
            (shop + "game%3A%2F%2Flogin%3Fcode%3Dabc%23inner#outer", "abc"),
            ("HTTPS://hub.example.com/Verify-Custom-Login?redirect=game%3A%2F%2Flogin%3Fcode%3Dabc", "abc"),
            ("http://hub.example.com/shop/verify-custom-login?redirect=game%3A%2F%2Fauth%3Fcode%3Dabc", "abc"),
            ("game://login?code=abc%3D", "abc="),
            ("Game.App-1://auth/callback?state=1&code=abc&next=2#top", "abc")
        ]
        for (content, expected) in valid {
            XCTAssertEqual(StashLinkingCodeProbe(content), expected, content)
        }
        let invalid = [
            "", "   ", "hello world", code,
            "https://example.com/",
            "https://example.com/login?code=abc",
            "https://hub.example.com/verify-custom-login?code=abc",
            shop,
            "https://hub.example.com/verify-custom-login",
            shop + "game%3A%2F%2Flogin%3Fstate%3D1",
            shop + "abc",
            shop + "game%3A%2F%2Flogin%3Fcode%3D",
            shop + "game%3A%2F%2Flogin%3Fcode%3Dab%ZZ",
            shop + "game%3A%2F%2Flogin%3Fcode%3Dab%25Z",
            shop + "game%3A%2F%2Flogin%3Fcode%3Dab%E9",
            "ftp://hub.example.com/verify-custom-login?redirect=game%3A%2F%2Flogin%3Fcode%3Dabc",
            shop + "game%3A%2F%2Flogin%3Fcode%3Da%2520b",
            "game://login?code=a%20b",
            "game://login?state=1",
            "game://login?code=",
            "https://hub.example.com/verify-custom-login-x?redirect=game%3A%2F%2Flogin%3Fcode%3Dabc",
            "https://hub.example.com/verify-custom-login/extra?redirect=game%3A%2F%2Flogin%3Fcode%3Dabc",
            "https:hub.example.com/verify-custom-login?redirect=game%3A%2F%2Flogin%3Fcode%3Dabc"
        ]
        XCTAssertNil(StashLinkingCodeProbe(nil))
        for content in invalid {
            XCTAssertNil(StashLinkingCodeProbe(content), content)
        }
    }

    @MainActor func testInvalidCodeKeepsScanningAndValidCodeCompletesWithTheCode() async throws {
        let value = await withCheckedContinuation { continuation in
            StashScannerInvalidCodeProbe { continuation.resume(returning: $0) }
        }
        let result = try XCTUnwrap(value as? [String: Bool])
        for key in ["invalidShown", "kept", "refreshed", "hidden", "completing", "deliveredCode"] {
            XCTAssertEqual(result[key], true, key)
        }
    }

    @MainActor func testDismissAndResetDuringConfirmationCancelPendingScan() async throws {
        for reset in [false, true] {
            let value = await withCheckedContinuation { continuation in
                StashScannerInterruptedConfirmationProbe(reset) { continuation.resume(returning: $0) }
            }
            let result = try XCTUnwrap(value as? [String: Bool])
            for key in ["noScanCallback", "dismissalsCorrect", "stopped", "replacementUntouched"] {
                XCTAssertEqual(result[key], true, "\(key), reset=\(reset)")
            }
        }
    }

    @MainActor func testMissingScannerModuleReportsUnavailableWithoutPresenting() async throws {
        let value = await withCheckedContinuation { continuation in
            StashScannerUnavailableProbe { continuation.resume(returning: $0) }
        }
        let result = try XCTUnwrap(value as? [String: Bool])
        XCTAssertEqual(result.count, 6)
        for key in ["resolvesNil", "nothingPresented", "asynchronous", "reported", "stillIdle", "restored"] {
            XCTAssertEqual(result[key], true, key)
        }
    }

    @MainActor func testScannerFrameStaysCenteredAndSeparateFromControls() throws {
        for size in [CGSize(width: 320, height: 400), CGSize(width: 375, height: 560),
                     CGSize(width: 402, height: 720), CGSize(width: 400, height: 560),
                     CGSize(width: 400, height: 330)] {
            let result = try XCTUnwrap(StashScannerLayoutProbe(size) as? [String: Any])
            XCTAssertEqual(result["bounded"] as? Bool, true, "\(size)")
            XCTAssertEqual(result["controlsSeparate"] as? Bool, true, "\(size)")
            let width = try XCTUnwrap(result["frameWidth"] as? Double)
            XCTAssertGreaterThan(width, 90)
            XCTAssertEqual(result["frameHeight"] as? Double, width)
            XCTAssertEqual(result["centerX"] as? Double, Double(size.width / 2))
            XCTAssertEqual(result["closeTargetWidth"] as? Double, 44)
            XCTAssertEqual(result["closeTargetHeight"] as? Double, 44)
        }
    }
}
