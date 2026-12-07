//
//  ShopView.swift
//  StashNativeSample
//
//  The Sample Shop tab: a mock game store in the style of the Stash Pay demo app. It fills the
//  whole screen, behind the status bar and the tab bar, and keeps its content clear of both.
//  Tapping a price asks the delegate to create a checkout link and open it.
//
//  Layout: in landscape the four cards sit in one centered row, each about 47% of the screen
//  height tall and the row at most 70% of the width; in portrait they form a 2x2 grid that fits
//  the width and scrolls only when it cannot fit. Cards keep the demo's 0.72 aspect ratio, and
//  one scale factor, derived from the card width, sizes the cards' text, the top bar and the
//  footnote.
//

import UIKit
import StashNative

protocol ShopViewDelegate: AnyObject {
    func shopView(_ shopView: ShopView, didBuy product: ShopProduct)
}

final class ShopView: UIView {

    static let cardAspect: CGFloat = 0.72
    /// Card width, in points, at which the scale factor is 1.
    static let referenceCardWidth: CGFloat = 150
    /// Smallest card height; below it the cards scroll instead of shrinking.
    static let minCardHeight: CGFloat = 150

    weak var delegate: ShopViewDelegate?
    /// Height covered by the tab bar at the bottom; the background runs under it, content stays above.
    var bottomObstruction: CGFloat = 0 {
        didSet { if bottomObstruction != oldValue { setNeedsLayout() } }
    }
    /// The scale factor of the current layout; 1 at a 150 pt card.
    private(set) var scale: CGFloat = 1

    private let inventory: ShopInventory
    private let background = ShopBackgroundView()
    private let scrollView = UIScrollView()
    private let topBar = ShopTopBar()
    private let footnote = ShopFootnote(text: "Stash Native SDK \(StashNative.getVersion())")
    private var cards: [ShopProductCardView] = []

    init(inventory: ShopInventory) {
        self.inventory = inventory
        super.init(frame: .zero)
        addSubview(background)
        scrollView.alwaysBounceVertical = false
        scrollView.contentInsetAdjustmentBehavior = .never
        addSubview(scrollView)
        for product in ShopCatalog.products {
            let card = ShopProductCardView(product: product)
            card.buyButton.addAction(UIAction { [weak self] _ in
                guard let self = self else { return }
                self.delegate?.shopView(self, didBuy: product)
            }, for: .touchUpInside)
            scrollView.addSubview(card)
            cards.append(card)
        }
        addSubview(topBar)
        addSubview(footnote)
        refresh()
    }

    required init?(coder: NSCoder) {
        fatalError("init(coder:) is not used")
    }

    /// Re-reads the inventory into the top bar.
    func refresh() {
        topBar.setCounts(gems: inventory.gems, boosters: inventory.boosters)
        setNeedsLayout()
    }

    /// Shows a spinner on the product being bought and disables the others; nil clears it.
    func setBusy(_ productId: String?) {
        for card in cards {
            card.setBusy(card.product.productId == productId, enabled: productId == nil)
        }
    }

    override func layoutSubviews() {
        super.layoutSubviews()
        background.frame = bounds
        scrollView.frame = bounds
        guard bounds.width > 0, bounds.height > 0 else { return }
        let insets = UIEdgeInsets(top: safeAreaInsets.top, left: safeAreaInsets.left,
                                  bottom: max(bottomObstruction, safeAreaInsets.bottom), right: safeAreaInsets.right)
        let plan = ShopLayoutPlan(size: bounds.size, insets: insets)
        scale = plan.scale
        topBar.layout(in: bounds, insets: insets, scale: plan.barScale)
        footnote.layout(in: bounds, bottom: insets.bottom, scale: plan.barScale)
        let fitted = plan.fitted(top: topBar.frame.maxY + 8 * plan.barScale,
                                 bottom: footnote.frame.minY - 8 * plan.barScale)
        scale = fitted.scale
        for (index, card) in cards.enumerated() {
            card.frame = fitted.frames[index]
            card.apply(scale: fitted.scale)
        }
        scrollView.contentSize = CGSize(width: bounds.width,
                                        height: fitted.contentBottom + (bounds.height - footnote.frame.minY)
                                            + 8 * plan.barScale)
    }
}

/// Card sizes for a screen: the formula shared by every Stash sample shop.
struct ShopLayoutPlan {
    let size: CGSize
    let insets: UIEdgeInsets
    let landscape: Bool
    let maxCardWidth: CGFloat
    let cardWidth: CGFloat
    let scale: CGFloat
    let barScale: CGFloat

    init(size: CGSize, insets: UIEdgeInsets) {
        self.size = size
        self.insets = insets
        landscape = size.width >= size.height
        let usable = size.width - insets.left - insets.right
        if landscape {
            // Row of four with gaps of 12% of a card: at most 70% of the usable width.
            maxCardWidth = usable * 0.70 / (4 + 3 * 0.12)
            cardWidth = min(size.height * 0.47 * ShopView.cardAspect, maxCardWidth)
        } else {
            let side = max(usable * 0.07, 16)
            maxCardWidth = (usable - side * 2 - usable * 0.04) / 2
            cardWidth = maxCardWidth
        }
        scale = ShopLayoutPlan.scale(for: cardWidth)
        // The top bar and footnote follow the same factor, held to a narrower range.
        barScale = min(1.3, max(0.85, scale))
    }

    static func scale(for cardWidth: CGFloat) -> CGFloat {
        min(1.6, max(0.75, cardWidth / ShopView.referenceCardWidth))
    }

    struct Fitted {
        let frames: [CGRect]
        let scale: CGFloat
        let contentBottom: CGFloat
    }

    /// Card frames between `top` and `bottom`: centered, shrunk to fit the height when needed
    /// but not below the minimum card height, where the grid scrolls instead.
    func fitted(top: CGFloat, bottom: CGFloat) -> Fitted {
        let count = ShopCatalog.products.count
        let columns = landscape ? count : 2
        let rows = (count + columns - 1) / columns
        let gapRatio: CGFloat = landscape ? 0.12 : 0.10
        var width = cardWidth
        var height = width / ShopView.cardAspect
        let available = bottom - top
        if CGFloat(rows) * height + CGFloat(rows - 1) * width * gapRatio > available {
            let fit = (available - CGFloat(rows - 1) * width * gapRatio) / CGFloat(rows)
            width = min(max(fit, ShopView.minCardHeight) * ShopView.cardAspect, maxCardWidth)
            height = width / ShopView.cardAspect
        }
        let gap = width * gapRatio
        let gridWidth = CGFloat(columns) * width + CGFloat(columns - 1) * gap
        let gridHeight = CGFloat(rows) * height + CGFloat(rows - 1) * gap
        let left = insets.left + (size.width - insets.left - insets.right - gridWidth) / 2
        let gridTop = top + max(0, (available - gridHeight) / 2)
        let frames = (0..<count).map { index in
            CGRect(x: left + CGFloat(index % columns) * (width + gap),
                   y: gridTop + CGFloat(index / columns) * (height + gap), width: width, height: height)
        }
        return Fitted(frames: frames, scale: ShopLayoutPlan.scale(for: width), contentBottom: gridTop + gridHeight)
    }
}

/// The dark bar across the top: the wordmark, then gems and boosters when the player has any.
final class ShopTopBar: UIView {
    private let wordmark = UIImageView(image: UIImage(named: "StashLogo")?.withRenderingMode(.alwaysTemplate))
    private let gemsChip = ShopResourceChip(iconName: "Shop/gem_icon_128px", label: "Gems")
    private let boostersChip = ShopResourceChip(iconName: "Shop/coin_icon_128px", label: "Boosters")

    override init(frame: CGRect) {
        super.init(frame: frame)
        backgroundColor = UIColor(rgb: 0x1F1B2E)
        layer.maskedCorners = [.layerMinXMaxYCorner, .layerMaxXMaxYCorner]
        layer.shadowColor = UIColor.black.cgColor
        layer.shadowOpacity = 0.2
        layer.shadowOffset = CGSize(width: 0, height: 3)
        layer.shadowRadius = 6
        wordmark.tintColor = .white
        wordmark.contentMode = .scaleAspectFit
        wordmark.isAccessibilityElement = true
        wordmark.accessibilityLabel = "Stash"
        [wordmark, gemsChip, boostersChip].forEach { addSubview($0) }
    }

    required init?(coder: NSCoder) {
        fatalError("init(coder:) is not used")
    }

    func setCounts(gems: Int, boosters: Int) {
        gemsChip.setValue(gems)
        boostersChip.setValue(boosters)
    }

    func layout(in bounds: CGRect, insets: UIEdgeInsets, scale: CGFloat) {
        frame = CGRect(x: 0, y: 0, width: bounds.width, height: insets.top + 66 * scale)
        layer.cornerRadius = 28 * scale
        let rowY = insets.top + 10 * scale
        let rowHeight = 46 * scale
        var right = bounds.width - insets.right - 12 * scale
        for chip in [boostersChip, gemsChip] where !chip.isHidden {
            let width = chip.layout(scale: scale)
            right -= width
            chip.frame = CGRect(x: right, y: rowY, width: width, height: rowHeight)
            right -= 8 * scale
        }
        // The wordmark takes the space the counts leave, up to its full size.
        let left = insets.left + 16 * scale
        let height = 28 * scale
        let width = min(height * 1000 / 253, max(0, right - left))
        wordmark.frame = CGRect(x: left, y: rowY + (rowHeight - height) / 2, width: width, height: height)
    }
}

/// The SDK version pill at the bottom.
final class ShopFootnote: UIView {
    private let label = UILabel()

    init(text: String) {
        super.init(frame: .zero)
        label.text = text
        label.textColor = UIColor(rgb: 0xEDE3FF)
        backgroundColor = UIColor(rgb: 0x1F1B2E).withAlphaComponent(0.8)
        layer.borderWidth = 1.5
        layer.borderColor = UIColor.black.cgColor
        addSubview(label)
    }

    required init?(coder: NSCoder) {
        fatalError("init(coder:) is not used")
    }

    func layout(in bounds: CGRect, bottom: CGFloat, scale: CGFloat) {
        label.font = .systemFont(ofSize: 11 * scale, weight: .bold)
        let text = label.sizeThatFits(CGSize(width: bounds.width, height: .greatestFiniteMagnitude))
        let size = CGSize(width: text.width + 24 * scale, height: text.height + 10 * scale)
        frame = CGRect(x: (bounds.width - size.width) / 2, y: bounds.height - bottom - 8 * scale - size.height,
                       width: size.width, height: size.height)
        layer.cornerRadius = size.height / 2
        label.frame = CGRect(x: 12 * scale, y: 5 * scale, width: text.width, height: text.height)
    }
}

/// Gems or boosters count in the top bar; hidden while zero.
final class ShopResourceChip: UIView {
    private let icon = UIImageView()
    private let valueLabel = UILabel()

    init(iconName: String, label: String) {
        super.init(frame: .zero)
        icon.image = UIImage(named: iconName)
        icon.contentMode = .scaleAspectFit
        valueLabel.textColor = .white
        addSubview(icon)
        addSubview(valueLabel)
        backgroundColor = UIColor(rgb: 0x13101F)
        layer.borderWidth = 2
        layer.borderColor = UIColor.black.cgColor
        accessibilityLabel = label
        isAccessibilityElement = true
    }

    required init?(coder: NSCoder) {
        fatalError("init(coder:) is not used")
    }

    func setValue(_ value: Int) {
        valueLabel.text = ShopCatalog.formatCount(value)
        accessibilityValue = String(value)
        isHidden = value == 0
    }

    /// Lays the chip out at `scale` and returns its width.
    func layout(scale: CGFloat) -> CGFloat {
        valueLabel.font = .systemFont(ofSize: 15 * scale, weight: .heavy)
        let text = valueLabel.sizeThatFits(CGSize(width: CGFloat.greatestFiniteMagnitude, height: 46 * scale))
        layer.cornerRadius = 12 * scale
        icon.frame = CGRect(x: 10 * scale, y: 12 * scale, width: 22 * scale, height: 22 * scale)
        valueLabel.frame = CGRect(x: icon.frame.maxX + 6 * scale, y: (46 * scale - text.height) / 2,
                                  width: text.width, height: text.height)
        return valueLabel.frame.maxX + 12 * scale
    }
}

/// One product: card art, name, item slot with the icon, subhead and the price button.
final class ShopProductCardView: UIView {
    let product: ShopProduct
    let buyButton = UIButton(type: .custom)
    private let art: UIImageView
    private let name = UILabel()
    private let slot: UIImageView
    private let icon: UIImageView
    private let subhead = UILabel()
    private let spinner = UIActivityIndicatorView(style: .medium)
    private var scale: CGFloat = 1

    init(product: ShopProduct) {
        self.product = product
        art = UIImageView(image: UIImage(named: product.cardName))
        slot = UIImageView(image: UIImage(named: product.slotName))
        icon = UIImageView(image: UIImage(named: product.iconName))
        super.init(frame: .zero)
        art.contentMode = .scaleToFill
        slot.contentMode = .scaleAspectFit
        icon.contentMode = .scaleAspectFit
        ShopText.style(name, product.name, color: .white)
        name.shadowColor = UIColor.black.withAlphaComponent(0.5)
        name.shadowOffset = CGSize(width: 0, height: 1)
        ShopText.style(subhead, product.subhead, color: UIColor(rgb: 0x6E5230))
        buyButton.setBackgroundImage(UIImage(named: "Shop/button_yellow"), for: .normal)
        buyButton.setTitle(product.priceLabel, for: .normal)
        buyButton.setTitleColor(UIColor(rgb: 0x7A4B00), for: .normal)
        buyButton.accessibilityLabel = "\(product.name), \(product.priceLabel)"
        spinner.color = UIColor(rgb: 0x7A4B00)
        spinner.hidesWhenStopped = true
        [art, name, slot, icon, subhead, buyButton].forEach { addSubview($0) }
        buyButton.addSubview(spinner)
    }

    required init?(coder: NSCoder) {
        fatalError("init(coder:) is not used")
    }

    func apply(scale: CGFloat) {
        self.scale = scale
        name.font = .systemFont(ofSize: 15 * scale, weight: .heavy)
        subhead.font = .systemFont(ofSize: 11 * scale, weight: .heavy)
        buyButton.titleLabel?.font = .systemFont(ofSize: 16 * scale, weight: .heavy)
        setNeedsLayout()
    }

    /// Rows, top to bottom: name 18%, item slot, subhead 10% and price button 22% of the column.
    override func layoutSubviews() {
        super.layoutSubviews()
        art.frame = bounds
        let column = bounds.inset(by: UIEdgeInsets(top: 14 * scale, left: 12 * scale,
                                                   bottom: 14 * scale, right: 12 * scale))
        let spacing = 4 * scale
        let nameHeight = column.height * 0.18
        let subheadHeight = column.height * 0.10
        let buttonHeight = column.height * 0.22
        let slotHeight = column.height - nameHeight - subheadHeight - buttonHeight - spacing * 3
        var top = column.minY
        name.frame = CGRect(x: column.minX, y: top, width: column.width, height: nameHeight)
        top += nameHeight + spacing
        slot.frame = CGRect(x: column.minX, y: top, width: column.width, height: slotHeight)
        let side = slotHeight * 0.62
        icon.frame = CGRect(x: slot.frame.midX - side / 2, y: slot.frame.midY - side / 2, width: side, height: side)
        top += slotHeight + spacing
        subhead.frame = CGRect(x: column.minX, y: top, width: column.width, height: subheadHeight)
        top += subheadHeight + spacing
        buyButton.frame = CGRect(x: column.minX, y: top, width: column.width, height: buttonHeight)
        spinner.center = CGPoint(x: buyButton.bounds.midX, y: buyButton.bounds.midY)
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
        style(label, text, color: color)
        label.font = .systemFont(ofSize: size, weight: .heavy)
        return label
    }

    static func style(_ label: UILabel, _ text: String, color: UIColor) {
        label.text = text
        label.textColor = color
        label.textAlignment = .center
        label.adjustsFontSizeToFitWidth = true
        label.minimumScaleFactor = 0.7
    }
}
