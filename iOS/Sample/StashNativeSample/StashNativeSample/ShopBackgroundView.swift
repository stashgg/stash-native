//
//  ShopBackgroundView.swift
//  StashNativeSample
//
//  Cartoon sky, sun, clouds and three rows of outlined hills behind the Shop tab.
//

import UIKit

final class ShopBackgroundView: UIView {

    private static let outline = UIColor(rgb: 0x1A1A1A)

    override init(frame: CGRect) {
        super.init(frame: frame)
        contentMode = .redraw
        isUserInteractionEnabled = false
    }

    required init?(coder: NSCoder) {
        fatalError("init(coder:) is not used")
    }

    override func draw(_ rect: CGRect) {
        guard let context = UIGraphicsGetCurrentContext() else { return }
        let size = bounds.size
        let shortest = min(size.width, size.height)
        drawSky(context, size: size)
        drawSun(center: CGPoint(x: size.width * 0.78, y: size.height * 0.18), radius: shortest * 0.10,
                shortest: shortest)
        drawCloud(center: CGPoint(x: size.width * 0.18, y: size.height * 0.14), radius: shortest * 0.07)
        drawCloud(center: CGPoint(x: size.width * 0.55, y: size.height * 0.30), radius: shortest * 0.05)
        drawHills(HillRow(crest: 0.62, bumps: 3, radius: 0.28, color: 0x6FB8B1,
                          stroke: max(2.5, shortest * 0.006), seed: 11), size: size)
        drawCloud(center: CGPoint(x: size.width * 0.85, y: size.height * 0.48), radius: shortest * 0.06)
        drawHills(HillRow(crest: 0.76, bumps: 4, radius: 0.22, color: 0x7ACB6A,
                          stroke: max(3, shortest * 0.007), seed: 41), size: size)
        drawHills(HillRow(crest: 0.90, bumps: 5, radius: 0.18, color: 0x55A848,
                          stroke: max(3.5, shortest * 0.009), seed: 79), size: size)
    }

    private func drawSky(_ context: CGContext, size: CGSize) {
        let colors = [UIColor(rgb: 0x7CC6FF).cgColor, UIColor(rgb: 0xB7E2FF).cgColor,
                      UIColor(rgb: 0xFFD3A8).cgColor] as CFArray
        let locations: [CGFloat] = [0, 0.65, 1]
        guard let gradient = CGGradient(colorsSpace: CGColorSpaceCreateDeviceRGB(), colors: colors,
                                        locations: locations) else { return }
        context.drawLinearGradient(gradient, start: .zero, end: CGPoint(x: 0, y: size.height), options: [])
    }

    private func drawSun(center: CGPoint, radius: CGFloat, shortest: CGFloat) {
        UIColor(rgb: 0xFFE7A6).withAlphaComponent(0.35).setFill()
        UIBezierPath(arcCenter: center, radius: radius * 1.6, startAngle: 0, endAngle: .pi * 2,
                     clockwise: true).fill()
        let body = UIBezierPath(arcCenter: center, radius: radius, startAngle: 0, endAngle: .pi * 2,
                                clockwise: true)
        UIColor(rgb: 0xFFD86B).setFill()
        body.fill()
        Self.outline.setStroke()
        body.lineWidth = max(2.5, shortest * 0.008)
        body.stroke()
        UIColor(rgb: 0xFFF1B5).setFill()
        UIBezierPath(arcCenter: CGPoint(x: center.x - radius * 0.35, y: center.y - radius * 0.35),
                     radius: radius * 0.28, startAngle: 0, endAngle: .pi * 2, clockwise: true).fill()
    }

    private func drawCloud(center: CGPoint, radius: CGFloat) {
        let cloud = UIBezierPath()
        cloud.append(circle(CGPoint(x: center.x - radius, y: center.y), radius * 0.8))
        cloud.append(circle(CGPoint(x: center.x, y: center.y - radius * 0.4), radius))
        cloud.append(circle(CGPoint(x: center.x + radius, y: center.y), radius * 0.8))
        cloud.append(UIBezierPath(rect: CGRect(x: center.x - radius, y: center.y,
                                               width: radius * 2, height: radius * 0.8)))
        UIColor.white.setFill()
        cloud.fill()
    }

    /// One hill range: overlapping circles whose tops form a bumpy silhouette.
    private struct HillRow {
        let crest: CGFloat
        let bumps: Int
        let radius: CGFloat
        let color: Int
        let stroke: CGFloat
        let seed: Int
    }

    /// Strokes every shape first and fills them all on top, so only the silhouette's outer
    /// edge keeps its outline.
    private func drawHills(_ row: HillRow, size: CGSize) {
        let crestY = size.height * row.crest
        let baseRadius = size.width * row.radius
        let padding = baseRadius * 0.6
        let lane = (size.width + padding * 2) / CGFloat(max(1, row.bumps - 1))
        var shapes: [UIBezierPath] = []
        for index in 0..<row.bumps {
            let seed = (index + row.seed) * 9301 + 49297
            let radius = baseRadius * (0.85 + 0.45 * CGFloat(seed % 71) / 71)
            let jitter = baseRadius * 0.15 * (CGFloat((seed >> 3) % 53) / 53 - 0.5)
            shapes.append(circle(CGPoint(x: -padding + CGFloat(index) * lane,
                                         y: crestY + jitter + baseRadius * 0.7), radius))
        }
        let top = crestY + baseRadius * 0.7
        shapes.append(UIBezierPath(rect: CGRect(x: -padding, y: top, width: size.width + padding * 2,
                                                height: size.height - top + row.stroke)))
        Self.outline.setStroke()
        for shape in shapes {
            shape.lineWidth = row.stroke * 2
            shape.stroke()
        }
        UIColor(rgb: row.color).setFill()
        shapes.forEach { $0.fill() }
    }

    private func circle(_ center: CGPoint, _ radius: CGFloat) -> UIBezierPath {
        UIBezierPath(arcCenter: center, radius: radius, startAngle: 0, endAngle: .pi * 2, clockwise: true)
    }
}

extension UIColor {
    /// Opaque color from 0xRRGGBB.
    convenience init(rgb: Int) {
        self.init(red: CGFloat((rgb >> 16) & 0xFF) / 255, green: CGFloat((rgb >> 8) & 0xFF) / 255,
                  blue: CGFloat(rgb & 0xFF) / 255, alpha: 1)
    }
}
