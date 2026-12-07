//
//  ShopModalViewController.swift
//  StashNativeSample
//
//  The Shop tab's settings and purchase-result modals, drawn in the shop's modal frame.
//

import UIKit

final class ShopModalViewController: UIViewController {

    // Measured from modal_base.png (919 x 949): header band, title line and content insets.
    private static let headerEnd: CGFloat = 83 / 949
    private static let titleCenter: CGFloat = 55.5 / 949
    private static let bodyTop: CGFloat = 158 / 949
    private static let sideInset: CGFloat = 28 / 919
    private static let bottomInset: CGFloat = 29 / 949

    private let titleText: String
    private let heightRatio: CGFloat
    /// Body rows, top to bottom.
    let body = UIStackView()
    /// Buttons along the bottom, side by side.
    let footer = UIStackView()

    /// `heightRatio` is the frame's height over its width, capped by the screen.
    init(title: String, heightRatio: CGFloat) {
        titleText = title
        self.heightRatio = heightRatio
        super.init(nibName: nil, bundle: nil)
        modalPresentationStyle = .overFullScreen
        modalTransitionStyle = .crossDissolve
    }

    required init?(coder: NSCoder) {
        fatalError("init(coder:) is not used")
    }

    override func viewDidLoad() {
        super.viewDidLoad()
        view.backgroundColor = UIColor.black.withAlphaComponent(0.55)
        let frame = UIView()
        frame.translatesAutoresizingMaskIntoConstraints = false
        view.addSubview(frame)
        let art = UIImageView(image: UIImage(named: "Shop/modal_base"))
        art.contentMode = .scaleToFill
        let titleLabel = ShopText.label(titleText, size: 18, color: .white)
        let scroll = UIScrollView()
        body.axis = .vertical
        body.spacing = 8
        footer.axis = .horizontal
        footer.spacing = 12
        footer.distribution = .fillEqually
        [art, titleLabel, scroll, footer].forEach {
            $0.translatesAutoresizingMaskIntoConstraints = false
            frame.addSubview($0)
        }
        body.translatesAutoresizingMaskIntoConstraints = false
        scroll.addSubview(body)
        layoutFrame(frame, art: art, title: titleLabel, scroll: scroll)
    }

    private func layoutFrame(_ frame: UIView, art: UIView, title: UILabel, scroll: UIScrollView) {
        let landscape = view.bounds.width > view.bounds.height
        let width = min(view.bounds.width - 48, landscape ? 520 : 380)
        let height = min(view.bounds.height - 48, width * heightRatio)
        let side = width * Self.sideInset + 14
        NSLayoutConstraint.activate([
            frame.centerXAnchor.constraint(equalTo: view.centerXAnchor),
            frame.centerYAnchor.constraint(equalTo: view.centerYAnchor),
            frame.widthAnchor.constraint(equalToConstant: width),
            frame.heightAnchor.constraint(equalToConstant: height),
            art.topAnchor.constraint(equalTo: frame.topAnchor),
            art.bottomAnchor.constraint(equalTo: frame.bottomAnchor),
            art.leadingAnchor.constraint(equalTo: frame.leadingAnchor),
            art.trailingAnchor.constraint(equalTo: frame.trailingAnchor),
            title.centerYAnchor.constraint(equalTo: frame.topAnchor, constant: height * Self.titleCenter),
            title.heightAnchor.constraint(equalToConstant: height * Self.headerEnd),
            title.leadingAnchor.constraint(equalTo: frame.leadingAnchor, constant: side),
            title.trailingAnchor.constraint(equalTo: frame.trailingAnchor, constant: -side),
            scroll.topAnchor.constraint(equalTo: frame.topAnchor, constant: height * Self.bodyTop + 8),
            scroll.leadingAnchor.constraint(equalTo: frame.leadingAnchor, constant: side),
            scroll.trailingAnchor.constraint(equalTo: frame.trailingAnchor, constant: -side),
            scroll.bottomAnchor.constraint(equalTo: footer.topAnchor, constant: -12),
            body.topAnchor.constraint(equalTo: scroll.contentLayoutGuide.topAnchor),
            body.bottomAnchor.constraint(equalTo: scroll.contentLayoutGuide.bottomAnchor),
            body.leadingAnchor.constraint(equalTo: scroll.frameLayoutGuide.leadingAnchor),
            body.trailingAnchor.constraint(equalTo: scroll.frameLayoutGuide.trailingAnchor),
            footer.leadingAnchor.constraint(equalTo: frame.leadingAnchor, constant: side),
            footer.trailingAnchor.constraint(equalTo: frame.trailingAnchor, constant: -side),
            footer.bottomAnchor.constraint(equalTo: frame.bottomAnchor,
                                           constant: -(height * Self.bottomInset + 14)),
            footer.heightAnchor.constraint(equalToConstant: 52)
        ])
    }

    /// A footer button on one of the game button images.
    func addButton(_ title: String, image: String, color: Int, action: @escaping () -> Void) {
        let button = UIButton(type: .custom)
        button.setBackgroundImage(UIImage(named: image), for: .normal)
        button.setTitle(title, for: .normal)
        button.setTitleColor(UIColor(rgb: color), for: .normal)
        button.titleLabel?.font = .systemFont(ofSize: 16, weight: .heavy)
        button.addAction(UIAction { _ in action() }, for: .touchUpInside)
        footer.addArrangedSubview(button)
    }

    // MARK: - Settings

    /// Lets the player pick card or browser checkout and the Link test account.
    static func settings(inventory: ShopInventory, onSave: @escaping () -> Void) -> ShopModalViewController {
        let modal = ShopModalViewController(title: "SETTINGS", heightRatio: 1.5)
        var browser = inventory.browserCheckout
        var linkTest = inventory.linkTestMode
        modal.loadViewIfNeeded()
        let inApp = ShopOptionRow(title: "In-App Checkout", detail: "Show the checkout card in the game, in portrait.")
        let browserRow = ShopOptionRow(title: "Browser Checkout", detail: "Show checkout in the in-game browser.")
        let link = ShopOptionRow(title: "Link test mode",
                                 detail: "Check out as the test_link account to try account linking.")
        let refresh = {
            inApp.isOn = !browser
            browserRow.isOn = browser
            link.isOn = linkTest
        }
        inApp.onTap = { browser = false; refresh() }
        browserRow.onTap = { browser = true; refresh() }
        link.onTap = { linkTest.toggle(); refresh() }
        refresh()
        modal.body.addArrangedSubview(ShopText.section("CHECKOUT MODE"))
        [inApp, browserRow].forEach { modal.body.addArrangedSubview($0) }
        modal.body.addArrangedSubview(ShopText.section("ACCOUNT"))
        modal.body.addArrangedSubview(link)
        modal.addButton("CANCEL", image: "Shop/button_red", color: 0x6A0F1A) { [weak modal] in
            modal?.dismiss(animated: true)
        }
        modal.addButton("SAVE", image: "Shop/button_green", color: 0x0F4C2A) { [weak modal] in
            inventory.saveSettings(browserCheckout: browser, linkTestMode: linkTest)
            modal?.dismiss(animated: true)
            onSave()
        }
        return modal
    }

    // MARK: - Result

    /// The outcome of a purchase: on success `grants` lists what was delivered; on failure
    /// `message` explains it.
    static func result(success: Bool, product: ShopProduct?, grants: [ShopGrant],
                       message: String?) -> ShopModalViewController {
        let modal = ShopModalViewController(title: success ? "PURCHASE COMPLETE!" : "PAYMENT FAILED",
                                            heightRatio: 1.25)
        modal.loadViewIfNeeded()
        modal.body.alignment = .center
        modal.body.addArrangedSubview(ShopResultHero(success: success, iconName: product?.iconName))
        if let product = product {
            modal.body.addArrangedSubview(ShopText.label(product.name, size: 18, color: UIColor(rgb: 0x2A1B4A)))
        }
        if success, !grants.isEmpty {
            let chips = UIStackView(arrangedSubviews: grants.map { ShopGrantChip(grant: $0) })
            chips.spacing = 8
            modal.body.addArrangedSubview(chips)
        }
        let subtitle = ShopText.label(resultSubtitle(success: success, grants: grants, message: message),
                                      size: 13, color: UIColor(rgb: 0x6B5538))
        subtitle.numberOfLines = 3
        modal.body.addArrangedSubview(subtitle)
        modal.addButton(success ? "AWESOME!" : "TRY AGAIN",
                        image: success ? "Shop/button_green" : "Shop/button_yellow",
                        color: success ? 0x0F4C2A : 0x7A4B00) { [weak modal] in
            modal?.dismiss(animated: true)
        }
        return modal
    }

    private static func resultSubtitle(success: Bool, grants: [ShopGrant], message: String?) -> String {
        guard success else { return message ?? "Something went wrong, please try again." }
        switch grants.count {
        case 0: return "Items added to your inventory"
        case 1: return "\(grants[0].label) delivered to your inventory"
        default: return "\(grants.count) items delivered to your inventory"
        }
    }
}

extension ShopText {
    static func section(_ text: String) -> UILabel {
        let label = label(text, size: 13, color: UIColor(rgb: 0x5A4030))
        label.textAlignment = .natural
        return label
    }
}

/// A selectable row with a tick box, used for the settings choices.
final class ShopOptionRow: UIControl {
    var onTap: (() -> Void)?
    var isOn = false {
        didSet { applyState() }
    }
    private let tick = UIImageView()

    init(title: String, detail: String) {
        super.init(frame: .zero)
        layer.cornerRadius = 12
        layer.borderWidth = 2.5
        let titleLabel = ShopText.label(title, size: 15, color: UIColor(rgb: 0x5A4030))
        titleLabel.textAlignment = .natural
        let detailLabel = UILabel()
        detailLabel.text = detail
        detailLabel.font = .systemFont(ofSize: 12, weight: .semibold)
        detailLabel.textColor = UIColor(rgb: 0x8B6E50)
        detailLabel.numberOfLines = 0
        let texts = UIStackView(arrangedSubviews: [titleLabel, detailLabel])
        texts.axis = .vertical
        texts.spacing = 2
        let row = UIStackView(arrangedSubviews: [tick, texts])
        row.spacing = 12
        row.alignment = .center
        row.isUserInteractionEnabled = false
        row.translatesAutoresizingMaskIntoConstraints = false
        tick.layer.cornerRadius = 6
        tick.layer.borderWidth = 2
        addSubview(row)
        NSLayoutConstraint.activate([
            row.topAnchor.constraint(equalTo: topAnchor, constant: 12),
            row.bottomAnchor.constraint(equalTo: bottomAnchor, constant: -12),
            row.leadingAnchor.constraint(equalTo: leadingAnchor, constant: 12),
            row.trailingAnchor.constraint(equalTo: trailingAnchor, constant: -12),
            tick.widthAnchor.constraint(equalToConstant: 26),
            tick.heightAnchor.constraint(equalToConstant: 26)
        ])
        accessibilityLabel = title
        isAccessibilityElement = true
        addAction(UIAction { [weak self] _ in self?.onTap?() }, for: .touchUpInside)
        applyState()
    }

    required init?(coder: NSCoder) {
        fatalError("init(coder:) is not used")
    }

    private func applyState() {
        backgroundColor = UIColor(rgb: isOn ? 0xFFE3A3 : 0xFFF6E0)
        layer.borderColor = UIColor(rgb: isOn ? 0xB97A12 : 0x8C6A3A).cgColor
        tick.image = isOn ? UIImage(named: "Shop/tickV1_icon_128px") : nil
        tick.backgroundColor = isOn ? .clear : UIColor(rgb: 0xFFEBC0)
        tick.layer.borderColor = isOn ? UIColor.clear.cgColor : UIColor(rgb: 0x8C6A3A).cgColor
        accessibilityTraits = isOn ? [.button, .selected] : [.button]
    }
}

/// The product icon in a round badge: gold on success, red on failure.
final class ShopResultHero: UIView {
    init(success: Bool, iconName: String?) {
        super.init(frame: .zero)
        backgroundColor = UIColor(rgb: success ? 0xFFEFC2 : 0xFFE0DC)
        layer.cornerRadius = 55
        layer.borderWidth = 4
        layer.borderColor = UIColor(rgb: success ? 0x6E4B1A : 0xB8302F).cgColor
        let icon = UIImageView(image: UIImage(named: iconName ?? "Shop/tickV1_icon_128px"))
        icon.contentMode = .scaleAspectFit
        icon.translatesAutoresizingMaskIntoConstraints = false
        addSubview(icon)
        NSLayoutConstraint.activate([
            widthAnchor.constraint(equalToConstant: 110),
            heightAnchor.constraint(equalToConstant: 110),
            icon.centerXAnchor.constraint(equalTo: centerXAnchor),
            icon.centerYAnchor.constraint(equalTo: centerYAnchor),
            icon.widthAnchor.constraint(equalToConstant: 72),
            icon.heightAnchor.constraint(equalToConstant: 72)
        ])
    }

    required init?(coder: NSCoder) {
        fatalError("init(coder:) is not used")
    }
}

/// One delivered item: icon and label in a small parchment chip.
final class ShopGrantChip: UIStackView {
    init(grant: ShopGrant) {
        super.init(frame: .zero)
        let icon = UIImageView(image: UIImage(named: grant.iconName))
        icon.contentMode = .scaleAspectFit
        let label = ShopText.label(grant.label, size: 12, color: UIColor(rgb: 0x5A4030))
        addArrangedSubview(icon)
        addArrangedSubview(label)
        spacing = 6
        alignment = .center
        isLayoutMarginsRelativeArrangement = true
        layoutMargins = UIEdgeInsets(top: 4, left: 8, bottom: 4, right: 10)
        backgroundColor = UIColor(rgb: 0xFFF6E0)
        layer.cornerRadius = 10
        layer.borderWidth = 2
        layer.borderColor = UIColor(rgb: 0x8C6A3A).cgColor
        NSLayoutConstraint.activate([
            icon.widthAnchor.constraint(equalToConstant: 20),
            icon.heightAnchor.constraint(equalToConstant: 20)
        ])
    }

    required init(coder: NSCoder) {
        fatalError("init(coder:) is not used")
    }
}
