//
//  ShopView.swift
//  StashNativeSample
//
//  The Shop tab: a mock game store in the style of the Stash Pay demo app. Tapping a price
//  asks the delegate to create a checkout link and open it; the delegate reports the result.
//

import UIKit
import StashNative

protocol ShopViewDelegate: AnyObject {
    func shopView(_ shopView: ShopView, didBuy product: ShopProduct)
    func shopViewDidToggleOrientation(_ shopView: ShopView)
    func shopViewDidOpenSettings(_ shopView: ShopView)
}

final class ShopView: UIView {

    weak var delegate: ShopViewDelegate?
    private let inventory: ShopInventory
    private let scrollView = UIScrollView()
    private let topBar = UIView()
    private let gemsChip = ShopResourceChip(iconName: "Shop/gem_icon_128px", label: "Gems")
    private let boostersChip = ShopResourceChip(iconName: "Shop/coin_icon_128px", label: "Boosters")
    private let orientationButton = UIButton(type: .custom)
    private var cards: [ShopProductCardView] = []
    private let barContentHeight: CGFloat = 66

    init(inventory: ShopInventory) {
        self.inventory = inventory
        super.init(frame: .zero)
        let background = ShopBackgroundView()
        background.translatesAutoresizingMaskIntoConstraints = false
        addSubview(background)
        scrollView.alwaysBounceVertical = true
        scrollView.contentInsetAdjustmentBehavior = .never
        addSubview(scrollView)
        for product in ShopCatalog.products {
            let card = ShopProductCardView(product: product)
            card.buyButton.addAction(UIAction { [weak self] _ in self?.buy(product) }, for: .touchUpInside)
            scrollView.addSubview(card)
            cards.append(card)
        }
        setupTopBar()
        let footnote = makeFootnote()
        addSubview(footnote)
        NSLayoutConstraint.activate([
            background.topAnchor.constraint(equalTo: topAnchor),
            background.bottomAnchor.constraint(equalTo: bottomAnchor),
            background.leadingAnchor.constraint(equalTo: leadingAnchor),
            background.trailingAnchor.constraint(equalTo: trailingAnchor),
            footnote.centerXAnchor.constraint(equalTo: centerXAnchor),
            footnote.bottomAnchor.constraint(equalTo: bottomAnchor, constant: -8)
        ])
        refresh()
    }

    required init?(coder: NSCoder) {
        fatalError("init(coder:) is not used")
    }

    /// Re-reads the inventory and the orientation lock.
    func refresh() {
        gemsChip.setValue(inventory.gems)
        boostersChip.setValue(inventory.boosters)
        let landscape = inventory.landscape
        orientationButton.setImage(UIImage(systemName: landscape ? "iphone.landscape" : "iphone",
                                           withConfiguration: UIImage.SymbolConfiguration(pointSize: 20)),
                                   for: .normal)
        orientationButton.accessibilityLabel = landscape
            ? "Locked to landscape; switch to portrait" : "Locked to portrait; switch to landscape"
    }

    /// Shows a spinner on the product being bought and disables the others; nil clears it.
    func setBusy(_ productId: String?) {
        for card in cards {
            card.setBusy(card.product.productId == productId, enabled: productId == nil)
        }
    }

    override func layoutSubviews() {
        super.layoutSubviews()
        scrollView.frame = bounds
        layoutCards()
    }

    /// Two columns in portrait; one row of four in landscape, fitted between the bar and the
    /// footnote.
    private func layoutCards() {
        let aspect: CGFloat = 0.72
        let wide = bounds.width >= bounds.height
        let columns = wide ? cards.count : 2
        let spacing: CGFloat = wide ? 12 : 16
        let usable = bounds.inset(by: UIEdgeInsets(top: 0, left: safeAreaInsets.left, bottom: 0,
                                                    right: safeAreaInsets.right))
        var side = wide ? usable.width * 0.10 : 28
        var cardWidth = (usable.width - side * 2 - spacing * CGFloat(columns - 1)) / CGFloat(columns)
        var cardHeight = cardWidth / aspect
        let top = safeAreaInsets.top + barContentHeight + 8
        let available = bounds.height - top - 48
        if wide, available > 0, cardHeight > available {
            cardHeight = available
            cardWidth = cardHeight * aspect
            side = (usable.width - cardWidth * CGFloat(columns) - spacing * CGFloat(columns - 1)) / 2
        }
        for (index, card) in cards.enumerated() {
            let column = CGFloat(index % columns)
            let row = CGFloat(index / columns)
            card.frame = CGRect(x: usable.minX + side + column * (cardWidth + spacing),
                                y: top + row * (cardHeight + spacing), width: cardWidth, height: cardHeight)
        }
        let rows = CGFloat((cards.count + columns - 1) / columns)
        scrollView.contentSize = CGSize(width: bounds.width,
                                        height: top + rows * (cardHeight + spacing) - spacing + 48)
    }

    private func buy(_ product: ShopProduct) {
        delegate?.shopView(self, didBuy: product)
    }

    private func setupTopBar() {
        topBar.backgroundColor = UIColor(rgb: 0x1F1B2E)
        topBar.layer.cornerRadius = 28
        topBar.layer.maskedCorners = [.layerMinXMaxYCorner, .layerMaxXMaxYCorner]
        topBar.layer.shadowColor = UIColor.black.cgColor
        topBar.layer.shadowOpacity = 0.2
        topBar.layer.shadowOffset = CGSize(width: 0, height: 3)
        topBar.layer.shadowRadius = 6
        topBar.translatesAutoresizingMaskIntoConstraints = false
        addSubview(topBar)

        let wordmark = UIImageView(image: UIImage(named: "StashLogo")?.withRenderingMode(.alwaysTemplate))
        wordmark.tintColor = .white
        wordmark.contentMode = .scaleAspectFit
        wordmark.accessibilityLabel = "Stash"
        wordmark.isAccessibilityElement = true
        orientationButton.addAction(UIAction { [weak self] _ in
            guard let self = self else { return }
            self.delegate?.shopViewDidToggleOrientation(self)
        }, for: .touchUpInside)
        let settings = makeSettingsButton()
        // The wordmark gives way first when the counts need room; the spacer takes what is left.
        let spacer = UIView()
        spacer.setContentHuggingPriority(.init(1), for: .horizontal)
        wordmark.setContentCompressionResistancePriority(.init(1), for: .horizontal)
        let row = UIStackView(arrangedSubviews: [wordmark, spacer, gemsChip, boostersChip,
                                                 ShopChipStyle.iconChip(orientationButton),
                                                 ShopChipStyle.iconChip(settings)])
        row.axis = .horizontal
        row.alignment = .center
        row.spacing = 8
        row.translatesAutoresizingMaskIntoConstraints = false
        topBar.addSubview(row)
        NSLayoutConstraint.activate([
            topBar.topAnchor.constraint(equalTo: topAnchor),
            topBar.leadingAnchor.constraint(equalTo: leadingAnchor),
            topBar.trailingAnchor.constraint(equalTo: trailingAnchor),
            topBar.bottomAnchor.constraint(equalTo: safeAreaLayoutGuide.topAnchor, constant: barContentHeight),
            row.leadingAnchor.constraint(equalTo: safeAreaLayoutGuide.leadingAnchor, constant: 16),
            row.trailingAnchor.constraint(equalTo: safeAreaLayoutGuide.trailingAnchor, constant: -12),
            row.bottomAnchor.constraint(equalTo: topBar.bottomAnchor, constant: -12),
            row.heightAnchor.constraint(equalToConstant: 46),
            wordmark.heightAnchor.constraint(equalToConstant: 28),
            wordmark.widthAnchor.constraint(lessThanOrEqualToConstant: 28 * 1000 / 253)
        ])
        let fullWidth = wordmark.widthAnchor.constraint(equalToConstant: 28 * 1000 / 253)
        fullWidth.priority = .defaultLow
        fullWidth.isActive = true
    }

    private func makeSettingsButton() -> UIButton {
        let settings = UIButton(type: .custom)
        settings.setImage(ShopChipStyle.icon(named: "Shop/settings_icon_128px", side: 24), for: .normal)
        settings.accessibilityLabel = "Shop settings"
        settings.addAction(UIAction { [weak self] _ in
            guard let self = self else { return }
            self.delegate?.shopViewDidOpenSettings(self)
        }, for: .touchUpInside)
        return settings
    }

    private func makeFootnote() -> UIView {
        let label = UILabel()
        label.text = "Stash Native SDK \(StashNative.getVersion())"
        label.font = .systemFont(ofSize: 11, weight: .bold)
        label.textColor = UIColor(rgb: 0xEDE3FF)
        let pill = UIView()
        pill.backgroundColor = UIColor(rgb: 0x1F1B2E).withAlphaComponent(0.8)
        pill.layer.cornerRadius = 12
        pill.layer.borderWidth = 1.5
        pill.layer.borderColor = UIColor.black.cgColor
        label.translatesAutoresizingMaskIntoConstraints = false
        pill.translatesAutoresizingMaskIntoConstraints = false
        pill.addSubview(label)
        NSLayoutConstraint.activate([
            label.topAnchor.constraint(equalTo: pill.topAnchor, constant: 5),
            label.bottomAnchor.constraint(equalTo: pill.bottomAnchor, constant: -5),
            label.leadingAnchor.constraint(equalTo: pill.leadingAnchor, constant: 12),
            label.trailingAnchor.constraint(equalTo: pill.trailingAnchor, constant: -12)
        ])
        return pill
    }
}

/// Dark rounded chips in the top bar.
enum ShopChipStyle {
    static func apply(to view: UIView) {
        view.backgroundColor = UIColor(rgb: 0x13101F)
        view.layer.cornerRadius = 12
        view.layer.borderWidth = 2
        view.layer.borderColor = UIColor.black.cgColor
    }

    /// A template copy of the asset at `side` points, tinted by the button.
    static func icon(named name: String, side: CGFloat) -> UIImage? {
        guard let image = UIImage(named: name) else { return nil }
        let size = CGSize(width: side, height: side)
        return UIGraphicsImageRenderer(size: size).image { _ in
            let scale = min(side / image.size.width, side / image.size.height)
            let drawn = CGSize(width: image.size.width * scale, height: image.size.height * scale)
            image.draw(in: CGRect(x: (side - drawn.width) / 2, y: (side - drawn.height) / 2,
                                  width: drawn.width, height: drawn.height))
        }.withRenderingMode(.alwaysTemplate)
    }

    static func iconChip(_ button: UIButton) -> UIView {
        apply(to: button)
        button.tintColor = .white
        button.imageView?.contentMode = .center
        button.translatesAutoresizingMaskIntoConstraints = false
        NSLayoutConstraint.activate([
            button.widthAnchor.constraint(equalToConstant: 46),
            button.heightAnchor.constraint(equalToConstant: 46)
        ])
        return button
    }
}

/// Gems or boosters count in the top bar; hidden while zero.
final class ShopResourceChip: UIStackView {
    private let valueLabel = UILabel()

    init(iconName: String, label: String) {
        super.init(frame: .zero)
        let icon = UIImageView(image: UIImage(named: iconName))
        icon.contentMode = .scaleAspectFit
        valueLabel.font = .systemFont(ofSize: 15, weight: .heavy)
        valueLabel.textColor = .white
        valueLabel.setContentCompressionResistancePriority(.required, for: .horizontal)
        addArrangedSubview(icon)
        addArrangedSubview(valueLabel)
        axis = .horizontal
        alignment = .center
        spacing = 6
        isLayoutMarginsRelativeArrangement = true
        layoutMargins = UIEdgeInsets(top: 0, left: 10, bottom: 0, right: 12)
        ShopChipStyle.apply(to: self)
        accessibilityLabel = label
        isAccessibilityElement = true
        NSLayoutConstraint.activate([
            icon.widthAnchor.constraint(equalToConstant: 22),
            icon.heightAnchor.constraint(equalToConstant: 22),
            heightAnchor.constraint(equalToConstant: 46)
        ])
    }

    required init(coder: NSCoder) {
        fatalError("init(coder:) is not used")
    }

    func setValue(_ value: Int) {
        valueLabel.text = ShopCatalog.formatCount(value)
        accessibilityValue = String(value)
        isHidden = value == 0
    }
}

/// One product: card art, name, item slot with the icon, subhead and the price button.
final class ShopProductCardView: UIView {
    let product: ShopProduct
    let buyButton = UIButton(type: .custom)
    private let spinner = UIActivityIndicatorView(style: .medium)

    init(product: ShopProduct) {
        self.product = product
        super.init(frame: .zero)
        let art = UIImageView(image: UIImage(named: product.cardName))
        art.contentMode = .scaleToFill
        art.translatesAutoresizingMaskIntoConstraints = false
        addSubview(art)
        let name = ShopText.label(product.name, size: 15, color: .white)
        name.shadowColor = UIColor.black.withAlphaComponent(0.5)
        name.shadowOffset = CGSize(width: 0, height: 1)
        let slot = UIImageView(image: UIImage(named: product.slotName))
        slot.contentMode = .scaleAspectFit
        let icon = UIImageView(image: UIImage(named: product.iconName))
        icon.contentMode = .scaleAspectFit
        icon.translatesAutoresizingMaskIntoConstraints = false
        slot.addSubview(icon)
        let subhead = ShopText.label(product.subhead, size: 11, color: UIColor(rgb: 0x6E5230))
        buyButton.setBackgroundImage(UIImage(named: "Shop/button_yellow"), for: .normal)
        buyButton.setTitle(product.priceLabel, for: .normal)
        buyButton.setTitleColor(UIColor(rgb: 0x7A4B00), for: .normal)
        buyButton.titleLabel?.font = .systemFont(ofSize: 16, weight: .heavy)
        buyButton.accessibilityLabel = "\(product.name), \(product.priceLabel)"
        spinner.color = UIColor(rgb: 0x7A4B00)
        spinner.hidesWhenStopped = true
        spinner.translatesAutoresizingMaskIntoConstraints = false
        buyButton.addSubview(spinner)
        let column = UIStackView(arrangedSubviews: [name, slot, subhead, buyButton])
        column.axis = .vertical
        column.spacing = 4
        column.translatesAutoresizingMaskIntoConstraints = false
        addSubview(column)
        NSLayoutConstraint.activate([
            art.topAnchor.constraint(equalTo: topAnchor),
            art.bottomAnchor.constraint(equalTo: bottomAnchor),
            art.leadingAnchor.constraint(equalTo: leadingAnchor),
            art.trailingAnchor.constraint(equalTo: trailingAnchor),
            column.topAnchor.constraint(equalTo: topAnchor, constant: 14),
            column.bottomAnchor.constraint(equalTo: bottomAnchor, constant: -14),
            column.leadingAnchor.constraint(equalTo: leadingAnchor, constant: 12),
            column.trailingAnchor.constraint(equalTo: trailingAnchor, constant: -12),
            name.heightAnchor.constraint(equalTo: column.heightAnchor, multiplier: 0.18),
            subhead.heightAnchor.constraint(equalTo: column.heightAnchor, multiplier: 0.10),
            buyButton.heightAnchor.constraint(equalTo: column.heightAnchor, multiplier: 0.22),
            icon.centerXAnchor.constraint(equalTo: slot.centerXAnchor),
            icon.centerYAnchor.constraint(equalTo: slot.centerYAnchor),
            icon.heightAnchor.constraint(equalTo: slot.heightAnchor, multiplier: 0.62),
            icon.widthAnchor.constraint(equalTo: icon.heightAnchor),
            spinner.centerXAnchor.constraint(equalTo: buyButton.centerXAnchor),
            spinner.centerYAnchor.constraint(equalTo: buyButton.centerYAnchor)
        ])
    }

    required init?(coder: NSCoder) {
        fatalError("init(coder:) is not used")
    }

    func setBusy(_ busy: Bool, enabled: Bool) {
        if busy {
            spinner.startAnimating()
        } else {
            spinner.stopAnimating()
        }
        buyButton.setTitleColor(busy ? .clear : UIColor(rgb: 0x7A4B00), for: .normal)
        buyButton.isEnabled = enabled
        alpha = enabled || busy ? 1 : 0.6
    }
}

/// Bold labels in the shop's cartoon style.
enum ShopText {
    static func label(_ text: String, size: CGFloat, color: UIColor) -> UILabel {
        let label = UILabel()
        label.text = text
        label.font = .systemFont(ofSize: size, weight: .heavy)
        label.textColor = color
        label.textAlignment = .center
        label.adjustsFontSizeToFitWidth = true
        label.minimumScaleFactor = 0.7
        return label
    }
}
