//
//  ViewController+Shop.swift
//  StashNativeSample
//
//  The Shop tab: shows the mock store, buys through a real checkout link, and turns the
//  SDK's payment callbacks into the shop's result modals.
//

import UIKit
import StashNative

extension ViewController: ShopViewDelegate {

    /// Shows the Shop over the test screens when its tab is selected; the tab bar stays.
    func updateShopVisibility() {
        let show = currentTab == .shop
        if show && shopView.superview == nil {
            shopView.translatesAutoresizingMaskIntoConstraints = false
            view.insertSubview(shopView, belowSubview: tabBar)
            NSLayoutConstraint.activate([
                shopView.topAnchor.constraint(equalTo: view.topAnchor),
                shopView.leadingAnchor.constraint(equalTo: view.leadingAnchor),
                shopView.trailingAnchor.constraint(equalTo: view.trailingAnchor),
                shopView.bottomAnchor.constraint(equalTo: tabBar.topAnchor)
            ])
        }
        if shopView.superview != nil {
            shopView.isHidden = !show
        }
        tableView.isHidden = show
        navigationController?.setNavigationBarHidden(show, animated: false)
        if show {
            shopView.refresh()
            callbackChipStack.arrangedSubviews.forEach { $0.removeFromSuperview() }
        }
        applyOrientationLock()
        navigationController?.setNeedsStatusBarAppearanceUpdate()
    }

    /// Re-reads supportedInterfaceOrientations and rotates to match.
    func applyOrientationLock() {
        if #available(iOS 16.0, *) {
            setNeedsUpdateOfSupportedInterfaceOrientations()
            navigationController?.setNeedsUpdateOfSupportedInterfaceOrientations()
            view.window?.windowScene?.requestGeometryUpdate(
                .iOS(interfaceOrientations: supportedInterfaceOrientations)) { _ in }
        } else {
            UIViewController.attemptRotationToDeviceOrientation()
        }
    }

    func shopView(_ shopView: ShopView, didBuy product: ShopProduct) {
        guard !shopRequestInFlight, !StashNative.sharedInstance().isCurrentlyPresented else { return }
        let browser = shopInventory.browserCheckout
        let body = ShopCatalog.checkoutPayload(for: product, linkTestMode: shopInventory.linkTestMode)
        cancelGenerateRequest()
        shopRequestInFlight = true
        shopView.setBusy(product.productId)
        performGenerate(path: "/sdk/server/checkout_links/generate_quick_pay_url", body: body,
                        failureMessage: "Could not create a checkout link. Check the selected instance "
                            + "on the Instances tab.",
                        onSuccess: { [weak self] url in
                            self?.openShopCheckout(url, product: product, browser: browser)
                        },
                        onFailure: { [weak self] message in
                            self?.failShopRequest(product, message: message)
                        })
        // A cancelled request (tab switch, app in background) must not leave the spinner on.
        if shopRequestInFlight {
            onGenerateCancel = { [weak self] in
                self?.shopRequestInFlight = false
                self?.shopView.setBusy(nil)
            }
        }
    }

    func shopViewDidToggleOrientation(_ shopView: ShopView) {
        shopInventory.landscape.toggle()
        shopView.refresh()
        applyOrientationLock()
    }

    func shopViewDidOpenSettings(_ shopView: ShopView) {
        present(ShopModalViewController.settings(inventory: shopInventory) {}, animated: true)
    }

    /// In-app checkout opens the card in portrait: in a landscape-locked shop the SDK shows it in
    /// its own portrait window and the game keeps its orientation.
    private func openShopCheckout(_ url: String, product: ShopProduct, browser: Bool) {
        shopRequestInFlight = false
        shopView.setBusy(nil)
        shopPending = product
        if browser {
            StashNative.sharedInstance().openBrowser(withURL: url, from: self, config: browserConfig)
        } else {
            let config = StashNativeCardConfig()
            config.orientationPreference = .portrait
            StashNative.sharedInstance().openCard(withURL: url, from: self, config: config)
        }
    }

    private func failShopRequest(_ product: ShopProduct, message: String) {
        shopRequestInFlight = false
        shopView.setBusy(nil)
        shopPending = nil
        presentShopModal(ShopModalViewController.result(success: false, product: product, grants: [],
                                                        message: message))
    }

    /// Shows the result of the pending shop purchase, granting its items on success. Returns
    /// false when no shop purchase is waiting, so the event goes to the test screens instead.
    @discardableResult
    func finishShopPurchase(success: Bool, message: String? = nil) -> Bool {
        guard let product = shopPending else { return false }
        shopPending = nil
        let grants = success ? shopInventory.grant(product) : []
        shopView.refresh()
        presentShopModal(ShopModalViewController.result(success: success, product: product,
                                                        grants: grants, message: message))
        return true
    }

    /// Presents once the card or browser has gone; the SDK may still be dismissing it.
    private func presentShopModal(_ modal: UIViewController) {
        guard presentedViewController == nil || presentedViewController?.isBeingDismissed == true else {
            DispatchQueue.main.asyncAfter(deadline: .now() + 0.3) { [weak self] in
                self?.presentShopModal(modal)
            }
            return
        }
        present(modal, animated: true)
    }

    /// Browser checkout reports its result through the stashdemo:// deeplink.
    static func handleShopDeepLink(success: Bool) -> Bool {
        let scenes = UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }
        for window in scenes.flatMap({ $0.windows }) {
            if let nav = window.rootViewController as? UINavigationController,
               let host = nav.viewControllers.first as? ViewController {
                return host.finishShopPurchase(success: success)
            }
        }
        return false
    }
}
