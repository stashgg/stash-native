//
//  ShopCatalog.swift
//  StashNativeSample
//
//  Products of the Shop tab, a mock game store. Each product buys through a real Stash
//  checkout link; the platform decides which checkout UI the test environment shows.
//

import UIKit

/// One product card.
struct ShopProduct {
    let productId: String
    let name: String
    let price: String
    let platform: String
    let subhead: String
    let iconName: String
    let cardName: String
    let slotName: String

    /// Price as shown on the buy button.
    var priceLabel: String { "$\(price)" }
}

/// One item a purchase delivers, for the result modal.
struct ShopGrant {
    let label: String
    let iconName: String
}

enum ShopCatalog {
    /// External account id the shop checks out as.
    static let defaultUserId = "sample_user_001"
    /// External account id for trying account linking.
    static let linkTestUserId = "test_link"

    static let products: [ShopProduct] = [
        ShopProduct(productId: "starter_pack", name: "Starter Pack", price: "4.99", platform: "IOS",
                    subhead: "Stripe-like UI", iconName: "Shop/gem_icon_128px",
                    cardName: "Shop/card_purple", slotName: "Shop/itemSlot_purple"),
        ShopProduct(productId: "gold_chest", name: "Gold Chest", price: "19.99", platform: "IOS",
                    subhead: "Stripe-like UI", iconName: "Shop/chestRuby_icon_128px",
                    cardName: "Shop/card_yellow", slotName: "Shop/itemSlot_yellow"),
        ShopProduct(productId: "battle_pass", name: "Battle Pass", price: "9.99", platform: "ANDROID",
                    subhead: "Galleon-like UI", iconName: "Shop/adventure_icon_128px",
                    cardName: "Shop/card_green", slotName: "Shop/itemSlot_green"),
        ShopProduct(productId: "mega_bundle", name: "Mega Bundle", price: "49.99", platform: "ANDROID",
                    subhead: "Galleon-like UI", iconName: "Shop/store_icon_128px",
                    cardName: "Shop/card_red", slotName: "Shop/itemSlot_red")
    ]

    /// Request body for /sdk/server/checkout_links/generate_quick_pay_url. In a real game the
    /// backend builds and signs this; the sample does it in-app with the selected instance.
    static func checkoutPayload(for product: ShopProduct, linkTestMode: Bool) -> Data {
        let body: [String: Any] = [
            "item": [
                "id": product.productId,
                "name": product.name,
                "pricePerItem": product.price,
                "quantity": 1
            ],
            "user": [
                "id": linkTestMode ? linkTestUserId : defaultUserId,
                "platform": product.platform
            ],
            "currency": "USD",
            "regionCode": "US"
        ]
        return (try? JSONSerialization.data(withJSONObject: body, options: [.sortedKeys])) ?? Data("{}".utf8)
    }

    /// What a purchase of the product delivers; ShopInventory.grant applies it.
    static func grants(for product: ShopProduct) -> [ShopGrant] {
        switch product.productId {
        case "starter_pack":
            return [ShopGrant(label: "500 Gems", iconName: "Shop/gem_icon_128px"),
                    ShopGrant(label: "3 Boosters", iconName: "Shop/coin_icon_128px")]
        case "gold_chest":
            return [ShopGrant(label: "2,500 Gems", iconName: "Shop/gem_icon_128px"),
                    ShopGrant(label: "Epic Skin", iconName: "Shop/armor_icon_128px")]
        case "battle_pass":
            return [ShopGrant(label: "Season XII Access", iconName: "Shop/adventure_icon_128px")]
        case "mega_bundle":
            return [ShopGrant(label: "10,000 Gems", iconName: "Shop/gem_icon_128px"),
                    ShopGrant(label: "Legendary Set", iconName: "Shop/store_icon_128px")]
        default:
            return [ShopGrant(label: product.name, iconName: product.iconName)]
        }
    }

    /// Short form for the top bar: 12,500 shows as 12.5K.
    static func formatCount(_ value: Int) -> String {
        guard value >= 10_000 else { return String(value) }
        let thousands = Double(value) / 1000
        return thousands == thousands.rounded()
            ? "\(Int(thousands))K"
            : String(format: "%.1fK", thousands)
    }
}

/// The Shop tab's local state: what the player owns and the shop settings. A real game keeps
/// the inventory on its backend and grants items when Stash reports the order there.
final class ShopInventory {
    private let defaults: UserDefaults
    private enum Key {
        static let gems = "Shop.gems"
        static let boosters = "Shop.boosters"
        static let battlePass = "Shop.battlePass"
        static let legendarySets = "Shop.legendarySets"
        static let skins = "Shop.skins"
        static let browserCheckout = "Shop.browserCheckout"
        static let linkTestMode = "Shop.linkTestMode"
        static let landscape = "Shop.landscape"
    }

    init(defaults: UserDefaults = .standard) {
        self.defaults = defaults
    }

    var gems: Int { defaults.integer(forKey: Key.gems) }
    var boosters: Int { defaults.integer(forKey: Key.boosters) }

    /// True when checkout opens in the in-game browser instead of the card.
    var browserCheckout: Bool { defaults.bool(forKey: Key.browserCheckout) }
    var linkTestMode: Bool { defaults.bool(forKey: Key.linkTestMode) }

    /// True when the shop is locked to landscape, false for portrait.
    var landscape: Bool {
        get { defaults.bool(forKey: Key.landscape) }
        set { defaults.set(newValue, forKey: Key.landscape) }
    }

    func saveSettings(browserCheckout: Bool, linkTestMode: Bool) {
        defaults.set(browserCheckout, forKey: Key.browserCheckout)
        defaults.set(linkTestMode, forKey: Key.linkTestMode)
    }

    /// Adds the product's items and returns them for the result modal.
    func grant(_ product: ShopProduct) -> [ShopGrant] {
        switch product.productId {
        case "starter_pack":
            defaults.set(gems + 500, forKey: Key.gems)
            defaults.set(boosters + 3, forKey: Key.boosters)
        case "gold_chest":
            defaults.set(gems + 2500, forKey: Key.gems)
            let skins = defaults.stringArray(forKey: Key.skins) ?? []
            defaults.set(Array(Set(skins + ["Epic Skin"])), forKey: Key.skins)
        case "battle_pass":
            defaults.set(true, forKey: Key.battlePass)
        case "mega_bundle":
            defaults.set(gems + 10_000, forKey: Key.gems)
            defaults.set(defaults.integer(forKey: Key.legendarySets) + 1, forKey: Key.legendarySets)
        default:
            break
        }
        return ShopCatalog.grants(for: product)
    }
}
