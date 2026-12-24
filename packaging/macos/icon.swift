// Draws the layers of the application icon: swift icon.swift <output directory>
import AppKit

let size = 1024
let rgb = CGColorSpace(name: CGColorSpace.sRGB)!

func color(_ hex: UInt32, _ a: CGFloat = 1) -> CGColor {
  CGColor(colorSpace: rgb, components: [CGFloat(hex >> 16 & 255)/255, CGFloat(hex >> 8 & 255)/255, CGFloat(hex & 255)/255, a])!
}
func gradient(_ stops: [(CGFloat, CGColor)]) -> CGGradient {
  CGGradient(colorsSpace: rgb, colors: stops.map { $0.1 } as CFArray, locations: stops.map { $0.0 })!
}
func polygon(_ p: [(CGFloat, CGFloat)]) -> CGPath {
  let path = CGMutablePath()
  path.addLines(between: p.map { CGPoint(x: $0.0, y: $0.1) })
  path.closeSubpath()
  return path
}
extension CGContext {
  // vertical gradient inside of a path
  func fill(_ path: CGPath, _ stops: [(CGFloat, CGColor)], horizontal: Bool = false) {
    saveGState()
    addPath(path); clip()
    let b = path.boundingBoxOfPath
    drawLinearGradient(gradient(stops), start: CGPoint(x: b.minX, y: b.minY),
                       end: horizontal ? CGPoint(x: b.maxX, y: b.minY) : CGPoint(x: b.minX, y: b.maxY), options: [])
    restoreGState()
  }
}
func write(_ name: String, _ draw: (CGContext) -> Void) throws {
  let ctx = CGContext(data: nil, width: size, height: size, bitsPerComponent: 8, bytesPerRow: 0, space: rgb,
                      bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
  ctx.setShouldAntialias(true)
  draw(ctx)
  let png = NSBitmapImageRep(cgImage: ctx.makeImage()!).representation(using: .png, properties: [:])!
  try png.write(to: URL(fileURLWithPath: CommandLine.arguments[1]).appendingPathComponent(name))
}

let horizon: CGFloat = 372
let sun = CGPoint(x: 512, y: 520)

try write("scene.png") { c in
  // sky
  c.fill(CGPath(rect: CGRect(x: 0, y: horizon, width: 1024, height: 1024-horizon), transform: nil),
         [(0, color(0xF6A64A)), (0.22, color(0xD9683A)), (0.5, color(0x7A2F45)), (0.78, color(0x2A2145)), (1, color(0x12132C))])
  c.drawRadialGradient(gradient([(0, color(0xFFE2A0, 0.95)), (0.4, color(0xFFB65C, 0.5)), (1, color(0xFF8A3C, 0))]),
                       startCenter: sun, startRadius: 150, endCenter: sun, endRadius: 520, options: [])
  // sun
  c.fill(CGPath(ellipseIn: CGRect(x: sun.x-232, y: sun.y-232, width: 464, height: 464), transform: nil),
         [(0, color(0xFFC766)), (1, color(0xFFF3CF))])
  // far and near ridges of the island
  c.fill(polygon([(-10,horizon),(-10,470),(60,505),(130,470),(205,560),(250,535),(318,452),(372,470),(440,410),(520,392),(600,414),
                  (668,466),(720,448),(792,548),(838,522),(900,590),(960,548),(1034,600),(1034,horizon)]),
         [(0, color(0x8E3E45)), (1, color(0x5A2A47))])
  let near = CGMutablePath()
  near.addPath(polygon([(-10,horizon-6),(-10,430),(70,452),(150,418),(236,436),(300,402),(380,384),(470,horizon-6)]))
  near.addPath(polygon([(560,horizon-6),(660,388),(742,414),(800,404),(880,452),(950,436),(1034,470),(1034,horizon-6)]))
  // a watchtower
  near.addPath(polygon([(842,420),(848,560),(836,566),(836,598),(850,598),(850,584),(864,584),(864,598),(882,598),(882,584),(896,584),
                        (896,598),(910,598),(910,566),(898,560),(904,420)]))
  c.fill(near, [(0, color(0x2A1836)), (1, color(0x35193C))])
  // sea
  c.fill(CGPath(rect: CGRect(x: 0, y: 0, width: 1024, height: horizon), transform: nil),
         [(0, color(0x0A1428)), (0.55, color(0x1B2B4C)), (1, color(0x7C4350))])
  // reflection of the sun
  for i in 0..<13 {
    let t = CGFloat(i)/12, y = horizon - 16 - pow(t, 1.25)*330
    let w = 215 - 105*t + (i%2 == 0 ? 42 : -22), h = 7 + 9*t
    let dx: CGFloat = (i%3 == 0 ? -16 : i%3 == 1 ? 14 : 0)*(0.5+t)
    c.addPath(CGPath(roundedRect: CGRect(x: 512-w+dx, y: y-h/2, width: 2*w, height: h), cornerWidth: h/2, cornerHeight: h/2, transform: nil))
    c.setFillColor(color(0xFFC36B, 0.8 - 0.55*t)); c.fillPath()
  }
}

try write("sword.png") { c in
  let steel = [(CGFloat(0), color(0x8FA0B4)), (0.49, color(0xEFF4F8)), (0.51, color(0x5B6B82)), (1, color(0x33425A))]
  // blade, points down
  c.fill(polygon([(462,690),(562,690),(550,250),(512,142),(474,250)]), steel, horizontal: true)
  c.fill(polygon([(500,690),(524,690),(518,330),(512,300),(506,330)]), [(0, color(0x3C4B62)), (1, color(0xA9B7C6))], horizontal: true)
  let gold = [(CGFloat(0), color(0x8A5317)), (0.45, color(0xE3A93F)), (1, color(0xFFE9A8))]
  // guard
  let guardPath = CGMutablePath()
  guardPath.move(to: CGPoint(x: 318, y: 664))
  guardPath.addCurve(to: CGPoint(x: 512, y: 682), control1: CGPoint(x: 372, y: 712), control2: CGPoint(x: 440, y: 684))
  guardPath.addCurve(to: CGPoint(x: 706, y: 664), control1: CGPoint(x: 584, y: 684), control2: CGPoint(x: 652, y: 712))
  guardPath.addCurve(to: CGPoint(x: 694, y: 742), control1: CGPoint(x: 730, y: 690), control2: CGPoint(x: 724, y: 734))
  guardPath.addCurve(to: CGPoint(x: 330, y: 742), control1: CGPoint(x: 610, y: 748), control2: CGPoint(x: 414, y: 748))
  guardPath.addCurve(to: CGPoint(x: 318, y: 664), control1: CGPoint(x: 300, y: 734), control2: CGPoint(x: 294, y: 690))
  c.fill(guardPath, gold)
  // grip with windings
  let grip = CGPath(roundedRect: CGRect(x: 480, y: 738, width: 64, height: 118), cornerWidth: 10, cornerHeight: 10, transform: nil)
  c.fill(grip, [(0, color(0x7B3B2A)), (0.4, color(0xA85A3C)), (1, color(0x3B1A1E))], horizontal: true)
  c.saveGState(); c.addPath(grip); c.clip()
  c.setStrokeColor(color(0xE3A93F)); c.setLineWidth(8)
  for y in stride(from: CGFloat(742), to: 860, by: 28) {
    c.move(to: CGPoint(x: 474, y: y)); c.addLine(to: CGPoint(x: 550, y: y+16)); c.strokePath()
  }
  c.restoreGState()
  // pommel and gem
  c.fill(CGPath(ellipseIn: CGRect(x: 464, y: 838, width: 96, height: 96), transform: nil), gold)
  for (x, y, r) in [(CGFloat(512), CGFloat(886), CGFloat(27)), (512, 712, 21)] {
    c.fill(CGPath(ellipseIn: CGRect(x: x-r, y: y-r, width: 2*r, height: 2*r), transform: nil),
           [(0, color(0x0E6A78)), (1, color(0x7FE3E0))])
  }
}
