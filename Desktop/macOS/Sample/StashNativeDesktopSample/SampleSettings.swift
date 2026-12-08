//
//  SampleSettings.swift
//  StashNativeDesktopSample
//
//  Credentials and last-used values. The sample starts on the Howling Woods test instance, the
//  same default as the mobile samples; a test instance's App ID and ingress secret may live in
//  sample source. Another instance's ingress secret is a server secret that must never ship in a
//  real client, so an edited secret, like a generated checkout URL (it carries a signed token),
//  stays in memory for the session only.
//

import Foundation

enum StashEnvironment: String, CaseIterable {
    case test
    case production
    case staging

    var title: String {
        switch self {
        case .test: return "Test (test-api.stash.gg)"
        case .production: return "Production (api.stash.gg)"
        case .staging: return "Staging (test-api.stashstaging.com)"
        }
    }

    var apiBaseUrl: String {
        switch self {
        case .test: return "https://test-api.stash.gg"
        case .production: return "https://api.stash.gg"
        case .staging: return "https://test-api.stashstaging.com"
        }
    }
}

enum SampleSettings {
    private static let defaults = UserDefaults.standard

    /// The Howling Woods test instance, with the values of the mobile samples (iOS
    /// ViewController.swift, Android MainViewModel.java). The secret is stored base64-encoded and
    /// decoded into the HMAC key, as on mobile.
    static let defaultInstanceName = "Howling Woods"
    static let defaultAppId = "4fe1c1a4-b136-4187-82f2-61c9983eedf2"
    static let defaultIngressSecret =
        "VDBsMm5zRU9weHk5RTZ6X0p2Y3hnLVhrMHVvS21QMG5wYTBJcmhHUHdWTV93Y0dDWVluV0hQd1ZYWHRiYWk2UA=="

    static var appId: String {
        get { defaults.string(forKey: "stash.appId") ?? defaultAppId }
        set { defaults.set(newValue, forKey: "stash.appId") }
    }

    /// Session-only. A value an earlier build saved to defaults is removed on first access.
    static var ingressSecret: String {
        get {
            _ = purgeLegacySecret
            return sessionSecret
        }
        set { sessionSecret = newValue }
    }
    private static var sessionSecret = appId == defaultAppId ? defaultIngressSecret : ""
    private static let purgeLegacySecret: Void = defaults.removeObject(forKey: "stash.ingressSecret")

    static var environment: StashEnvironment {
        get { StashEnvironment(rawValue: defaults.string(forKey: "stash.environment") ?? "") ?? .test }
        set { defaults.set(newValue.rawValue, forKey: "stash.environment") }
    }

    /// Session-only: a generated checkout URL carries a signed token, so it is never written to
    /// disk. A value an earlier build saved to defaults is removed on first access.
    static var lastUrl: String {
        get {
            _ = purgeLegacyUrl
            return sessionUrl
        }
        set { sessionUrl = newValue }
    }
    private static var sessionUrl = ""
    private static let purgeLegacyUrl: Void = defaults.removeObject(forKey: "stash.lastUrl")

    /// Default body for /sdk/server/checkout_links/generate_quick_pay_url. No `platform`: the enum
    /// only knows IOS / ANDROID and desktop is correctly UNDEFINED. Saved payment methods are keyed
    /// by user id, so reusing this id shows the returning-player preselect.
    static let defaultCheckoutPayload = """
    {
      "user": {
        "id": "7849fbc5-87fd-446d-8d9c-de25298f1092",
        "validatedEmail": "test@stash.gg",
        "displayName": "Test User"
      },
      "item": {
        "id": "realMoneyProduct_gems_001",
        "name": "Handful of Blackstone",
        "pricePerItem": "1.99",
        "quantity": 1,
        "imageUrl": "https://static.stash.gg/stash_logo_128.png"
      },
      "currency": "USD",
      "createPaymentIntent": true,
      "regionCode": "US"
    }
    """
}
