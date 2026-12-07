//
//  ViewController+StashNativeDelegate.swift
//  StashNativeSample
//
//  StashNativeDelegate implementation for ViewController.
//

import UIKit
import StashNative

// MARK: - StashNativeDelegate

extension ViewController: StashNativeDelegate {

    func stashNativeDidScanQRCode(_ content: String) {
        addCallbackChip("Scanner · \(content)")
        flushPendingAlertsIfPossible()
    }

    func stashNativeScannerDidEncounterError(_ error: Error) {
        addCallbackChip("Scanner · \(error.localizedDescription)")
    }

    func stashNativeDidCompletePayment(withOrder order: String?) {
        let label: String
        if let order, !order.isEmpty {
            label = "Payment Success · \(order)"
        } else {
            label = "Payment Success"
        }
        DispatchQueue.main.async {
            if !self.finishShopPurchase(success: true) {
                self.addCallbackChip(label)
            }
        }
    }

    func stashNativeDidFailPayment() {
        DispatchQueue.main.async {
            if !self.finishShopPurchase(success: false) {
                self.addCallbackChip("Payment Failure")
            }
        }
    }

    func stashNativeDidDismissCard() {
        DispatchQueue.main.async { self.shopPending = nil }
        recordDismissal("Card Dismissed")
    }

    func stashNativeDidDismissScanner() {
        recordDismissal("Scanner Dismissed")
    }

    private func recordDismissal(_ label: String) {
        DispatchQueue.main.async {
            self.addCallbackChip(label)
            self.flushPendingAlertsIfPossible()
        }
    }

    func stashNativeDidLoadPage(_ loadTimeMs: Double) {
        DispatchQueue.main.async {
            self.addCallbackChip("Page Loaded · \(Int(loadTimeMs)) ms")
        }
    }

    func stashNativeDidEncounterNetworkError() {
        DispatchQueue.main.async {
            if !self.finishShopPurchase(success: false, message: "Network error reaching the checkout page.") {
                self.addCallbackChip("Network Error")
            }
        }
    }

    func stashNativeDidRequestExternalPayment(with url: String) {
        DispatchQueue.main.async {
            self.addCallbackChip("External Payment")
        }
    }

    func stashNativeDidDismissBrowser() {
        DispatchQueue.main.async { self.shopPending = nil }
        recordDismissal("Browser Dismissed")
    }

}
