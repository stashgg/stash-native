//
//  ViewController+Actions.swift
//  StashNativeSample
//
//  Action methods for ViewController.
//

import UIKit
import StashNative

// MARK: - Actions

extension ViewController {

    @objc func lockLandscapeToggled(_ sender: UISwitch) {
        lockLandscape = sender.isOn
        if #available(iOS 16.0, *) {
            setNeedsUpdateOfSupportedInterfaceOrientations()
            navigationController?.setNeedsUpdateOfSupportedInterfaceOrientations()
        } else {
            UIViewController.attemptRotationToDeviceOrientation()
        }
    }

    @objc func openCardTapped() {
        cancelGenerateRequest()
        let url = (checkoutUrlTextField.text ?? "").trimmingCharacters(in: .whitespacesAndNewlines)
        guard !url.isEmpty else {
            showAlert(title: "Error", message: "Please enter a card URL")
            return
        }
        let config = buildCardConfig()
        StashNative.sharedInstance().openCard(withURL: url, from: self, config: config)
    }

    @objc func openBrowserTapped() {
        cancelGenerateRequest()
        let url = (browserUrlTextField.text ?? "").trimmingCharacters(in: .whitespacesAndNewlines)
        guard !url.isEmpty else {
            showAlert(title: "Error", message: "Please enter a browser URL")
            return
        }
        StashNative.sharedInstance().openBrowser(withURL: url, from: self, config: browserConfig)
    }

    @objc func openScannerTapped() {
        cancelGenerateRequest()
        // StashNativeCodeLink is linked and embedded by the project; no Swift import is needed.
        StashNative.sharedInstance().openScanner(from: self, config: scannerConfig)
    }

    func buildCardConfig() -> StashNativeCardConfig {
        let config = StashNativeCardConfig()
        config.orientationPreference = cardPreferPortraitSwitch.isOn ? .portrait : .followHost
        config.preferredContentWidth = CGFloat(cardPreferredWidthSlider.value)
        config.preferredContentHeight = CGFloat(cardPreferredHeightSlider.value)
        config.maximumContentHeight = ViewController.maximumHeight(atPosition: cardMaximumHeightSlider.value)
        config.edgeMargin = CGFloat(cardEdgeMarginSlider.value)
        config.allowDismiss = cardAllowDismissSwitch.isOn
        config.autoClose = cardAutoCloseSwitch.isOn
        return config
    }

    @objc func openCardOptionsTapped() {
        navigationController?.pushViewController(
            OptionsListViewController(host: self), animated: true)
    }

    @objc func sliderValueChanged(_ sender: UISlider) {
        sender.value = sender.value.rounded()
        let value: String
        if sender === cardMaximumHeightSlider {
            let height = ViewController.maximumHeight(atPosition: sender.value)
            value = height == 0 ? "Available" : "\(Int(height)) pt"
        } else {
            value = "\(Int(sender.value)) pt"
        }
        sliderLabels[sender]?.text = value
        sender.accessibilityValue = value
    }

    @objc func dismissKeyboard() {
        view.endEditing(true)
    }

    @objc func generateCheckoutTapped() {
        performGenerateUrl(.checkout) { [weak self] checkoutUrl in
            guard let self = self else { return }
            let config = self.buildCardConfig()
            StashNative.sharedInstance().openCard(withURL: checkoutUrl, from: self, config: config)
        }
    }

    @objc func generateCheckoutForBrowserTapped() {
        performGenerateUrl(.checkout) { [weak self] checkoutUrl in
            guard let self = self else { return }
            StashNative.sharedInstance().openBrowser(withURL: checkoutUrl, from: self, config: self.browserConfig)
        }
    }

    @objc func openWebshopForBrowserTapped() {
        performGenerateUrl(.webshop) { [weak self] webshopUrl in
            guard let self = self else { return }
            StashNative.sharedInstance().openBrowser(withURL: webshopUrl, from: self, config: self.browserConfig)
        }
    }

    #if DEBUG
    func openLaunchPresentationIfNeeded() {
        guard !handledLaunchPresentation, presentedViewController == nil else { return }
        handledLaunchPresentation = true
        let arguments = ProcessInfo.processInfo.arguments
        if let index = arguments.firstIndex(of: "-stash-mode"),
           arguments.indices.contains(index + 1), arguments[index + 1] == "scanner" {
            openScannerTapped()
            return
        }
        guard let urlIndex = arguments.firstIndex(of: "-stash-url"),
              arguments.indices.contains(urlIndex + 1),
              let url = URL(string: arguments[urlIndex + 1]),
              ["http", "https"].contains(url.scheme?.lowercased() ?? "") else { return }
        let modeIndex = arguments.firstIndex(of: "-stash-mode")
        let mode = modeIndex.flatMap { arguments.indices.contains($0 + 1) ? arguments[$0 + 1] : nil } ?? "card"
        if mode == "browser" {
            browserUrlTextField.text = url.absoluteString
            openBrowserTapped()
        } else if mode == "card" {
            checkoutUrlTextField.text = url.absoluteString
            openCardTapped()
        }
    }
    #endif

    @objc func cancelGenerateRequest(_ notification: Notification? = nil) {
        let cancelled = onGenerateCancel
        onGenerateCancel = nil
        cancelled?()
        generateRequestId = UUID()
        generateRequest?.cancel()
        generateRequest = nil
    }

    /// Calls the Stash server endpoint for `kind` with the instance's saved payload.
    private func performGenerateUrl(_ kind: ViewController.PayloadKind,
                                    onSuccess: @escaping (String) -> Void) {
        let path = kind == .checkout
            ? "/sdk/server/checkout_links/generate_quick_pay_url"
            : "/sdk/server/generate_url"
        let failureMessage = kind == .checkout
            ? "Failed to generate checkout URL"
            : "Failed to generate webshop URL"
        // Body is the active instance's saved payload for this endpoint, sent verbatim.
        performGenerate(path: path, body: Data(activePayload(kind).utf8), failureMessage: failureMessage,
                        onSuccess: onSuccess) { [weak self] message in
            self?.showAlert(title: "Error", message: message)
        }
    }

    /// Signs `body` with the selected instance and POSTs it to `path`; only the latest request may
    /// update the UI. `onFailure` gets a message for the player.
    func performGenerate(path: String, body bodyData: Data, failureMessage: String,
                         onSuccess: @escaping (String) -> Void, onFailure: @escaping (String) -> Void) {
        cancelGenerateRequest()
        let requestId = generateRequestId
        let appId = activeAppId()
        let secret = activeApiKey()
        // The selected instance signs or nothing does; never substitute the bundled credential.
        guard !appId.isEmpty, !secret.isEmpty else {
            onFailure("App ID and ingress secret are both required")
            return
        }
        let baseUrl = isActiveKeyProduction() ? "https://api.stash.gg" : "https://test-api.stash.gg"
        guard let url = URL(string: baseUrl + path) else {
            onFailure(failureMessage)
            return
        }
        var request = URLRequest(url: url)
        request.httpMethod = "POST"
        request.setValue("application/json", forHTTPHeaderField: "Content-Type")
        // Sign the exact bytes that go on the wire, then send them unchanged.
        // Signing fails only when the secret is not base64; say so instead of blaming the network.
        guard let signature = StashHmac.signature(
                appId: appId, ingressSecretB64: secret, body: bodyData) else {
            onFailure("Ingress secret is not valid base64")
            return
        }
        request.setValue(signature, forHTTPHeaderField: "x-stash-hmac-signature")
        request.httpBody = bodyData

        generateRequest = URLSession.shared.dataTask(with: request) { [weak self] data, response, _ in
            DispatchQueue.main.async { [weak self] in
                guard let self = self, self.generateRequestId == requestId else { return }
                self.generateRequest = nil
                self.onGenerateCancel = nil
                let statusCode = (response as? HTTPURLResponse)?.statusCode ?? 0
                guard (200..<300).contains(statusCode), let data = data,
                      let json = try? JSONSerialization.jsonObject(with: data) as? [String: Any],
                      let generatedUrl = json["url"] as? String, !generatedUrl.isEmpty else {
                    onFailure(failureMessage)
                    return
                }
                onSuccess(generatedUrl)
            }
        }
        generateRequest?.resume()
    }
}
