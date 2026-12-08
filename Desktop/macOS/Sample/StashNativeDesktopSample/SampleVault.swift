import Foundation
import Security

enum SampleVault {
    private static let query: [String: Any] = [
        kSecClass as String: kSecClassGenericPassword,
        kSecAttrService as String: "com.stash.native.desktop.sample",
        kSecAttrAccount as String: "instances-v1"
    ]

    static func load() throws -> String? {
        var lookup = query
        lookup[kSecReturnData as String] = true
        lookup[kSecMatchLimit as String] = kSecMatchLimitOne
        var result: CFTypeRef?
        let status = SecItemCopyMatching(lookup as CFDictionary, &result)
        if status == errSecItemNotFound { return nil }
        guard status == errSecSuccess, let data = result as? Data,
              data.count <= 1_048_576, let text = String(data: data, encoding: .utf8) else {
            throw SampleError(message: "Could not read saved instances")
        }
        return text
    }

    static func save(_ text: String) throws {
        let data = Data(text.utf8)
        guard data.count <= 1_048_576 else { throw SampleError(message: "Instance data exceeds 1 MB") }
        var status = SecItemUpdate(query as CFDictionary, [kSecValueData as String: data] as CFDictionary)
        if status == errSecItemNotFound {
            var item = query
            item[kSecValueData as String] = data
            item[kSecAttrAccessible as String] = kSecAttrAccessibleWhenUnlockedThisDeviceOnly
            status = SecItemAdd(item as CFDictionary, nil)
        }
        guard status == errSecSuccess else { throw SampleError(message: "Could not save instances securely") }
    }
}
