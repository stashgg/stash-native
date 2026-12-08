import Foundation

enum StashEnvironment: String, CaseIterable {
    case test
    case production
    case staging

    var apiBaseUrl: String {
        switch self {
        case .test: return "https://test-api.stash.gg"
        case .production: return "https://api.stash.gg"
        case .staging: return "https://test-api.stashstaging.com"
        }
    }
}

enum SampleSettings {
    static let defaultAppId = "4fe1c1a4-b136-4187-82f2-61c9983eedf2"
    static let defaultIngressSecret =
        "VDBsMm5zRU9weHk5RTZ6X0p2Y3hnLVhrMHVvS21QMG5wYTBJcmhHUHdWTV93Y0dDWVluV0hQd1ZYWHRiYWk2UA=="
}
