//
//  StashNativeSampleApp.swift
//  StashNativeSample
//
//  Created by Ondřej Řeháček on 09.02.2026.
//

import UIKit
import StashNative

@main
class AppDelegate: UIResponder, UIApplicationDelegate {

    func application(
        _ application: UIApplication,
        didFinishLaunchingWithOptions launchOptions: [UIApplication.LaunchOptionsKey: Any]?
    ) -> Bool {
        true
    }

    // Explicitly wire up SceneDelegate so iOS doesn't rely on plist class-name resolution.
    func application(
        _ application: UIApplication,
        configurationForConnecting connectingSceneSession: UISceneSession,
        options: UIScene.ConnectionOptions
    ) -> UISceneConfiguration {
        let config = UISceneConfiguration(name: "Default Configuration", sessionRole: connectingSceneSession.role)
        config.delegateClass = SceneDelegate.self
        return config
    }
}

enum StashSampleDeepLink {
    static func handle(_ url: URL) -> Bool {
        guard url.scheme?.lowercased() == "stashdemo" else { return false }
        let urlString = url.absoluteString

        // The SDK reports no result for these; the game handles the deep link itself.
        if urlString.contains("stash-pay/success") {
            StashNative.sharedInstance().dismissSafariViewController()
            if !ViewController.handleShopDeepLink(success: true) {
                ViewController.postCallbackChip("Deeplink · Payment Success")
            }
            return true
        }
        if urlString.contains("stash-pay/failure") {
            StashNative.sharedInstance().dismissSafariViewController()
            if !ViewController.handleShopDeepLink(success: false) {
                ViewController.postCallbackChip("Deeplink · Payment Failure")
            }
            return true
        }
        if urlString.contains("stash-pay/cancel") {
            StashNative.sharedInstance().closeBrowser()
            ViewController.postCallbackChip("Deeplink · Cancel")
            return true
        }

        // Pass-through deeplink: close the in-app browser and surface the URL as a chip
        // (parity with the Android sample).
        StashNative.sharedInstance().closeBrowser()
        ViewController.postCallbackChip("Deeplink · \(urlString)")
        return true
    }
}
