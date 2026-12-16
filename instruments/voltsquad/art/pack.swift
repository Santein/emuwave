// SPDX-License-Identifier: GPL-3.0-only
// Run from the cartridge directory: swift art/pack.swift [--mega|--play] SOURCE.png HEADER.h
import CoreGraphics
import Foundation
import ImageIO

let args = Array(CommandLine.arguments.dropFirst())
let mega = args.first == "--mega"
let playing = args.first == "--play"
let cutout = mega || playing
let paths = cutout ? Array(args.dropFirst()) : args
guard paths.count == 2,
      let source = CGImageSourceCreateWithURL(URL(fileURLWithPath: paths[0]) as CFURL, nil),
      let image = CGImageSourceCreateImageAtIndex(source, 0, nil),
      let cropped = image.cropping(to: mega
          ? CGRect(x: 171, y: 12, width: 914, height: 1225)
          : playing ? CGRect(x: 137, y: 12, width: 1107, height: 1225)
          : CGRect(x: 0, y: 87, width: image.width, height: image.height - 138))
else { fatalError("usage: swift art/pack.swift [--mega|--play] SOURCE.png HEADER.h") }

let width = mega ? 126 : playing ? 152 : 196
let height = cutout ? 168 : 174
var rgba = [UInt8](repeating: 0, count: width * height * 4)
rgba.withUnsafeMutableBytes { pixels in
    let ctx = CGContext(data: pixels.baseAddress, width: width, height: height, bitsPerComponent: 8,
                        bytesPerRow: width * 4, space: CGColorSpace(name: CGColorSpace.sRGB)!,
                        bitmapInfo: CGBitmapInfo.byteOrder32Big.rawValue |
                            (cutout ? CGImageAlphaInfo.premultipliedLast : CGImageAlphaInfo.noneSkipLast).rawValue)!
    ctx.interpolationQuality = .none
    ctx.draw(cropped, in: CGRect(x: 0, y: 0, width: width, height: height))
}
let rgb = stride(from: 0, to: rgba.count, by: 4).map { i in
    if !cutout { return (Int(rgba[i]) >> 3) << 11 | (Int(rgba[i+1]) >> 2) << 5 | (Int(rgba[i+2]) >> 3) }
    let alpha = Int(rgba[i+3])
    guard alpha >= 153 else { return -1 }
    let r = min(255, Int(rgba[i])*255/alpha)
    let g = min(255, Int(rgba[i+1])*255/alpha)
    let b = min(255, Int(rgba[i+2])*255/alpha)
    return (r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)
}

// Place the seams against the outlines on the original artwork, before LCD downsampling.
func edge(at y: Int, through points: [(Int, Int)]) -> Int {
    for (a, b) in zip(points, points.dropFirst()) where y <= b.0 {
        return a.1 + (b.1-a.1) * max(0,y-a.0)/(b.0-a.0)
    }
    return points.last!.1
}
func layer(_ i: Int) -> Int {
    guard rgb[i] >= 0 else { return 0 }
    let x = 171 + (2*(i%width)+1)*914/(2*width)
    let y = 12 + (2*(i/width)+1)*1225/(2*height)
    let left = min(x, 1253-x)
    if y < 285 && left >= (y < 240 ? 480 : 570) { return 5 }
    let arm = edge(at:y, through:[(0,480),(262,480),(284,446),(320,448),(349,461),
                                 (379,471),(422,448),(456,413),(483,393),(529,404),(780,400)])
    if y < 784 && left < arm { return x < 627 ? 1 : 4 }
    let hip = edge(at:y, through:[(0,0),(590,0),(604,480),(623,535),(648,574),(666,593),(690,626)])
    if (y >= 602 && left < hip) || y >= 692 { return 3 }
    return 2
}

func channels(_ rgb565: Int) -> [Int] {
    [((rgb565 >> 11) & 31) * 2, (rgb565 >> 5) & 63, (rgb565 & 31) * 2]
}
struct Bucket {
    var colors: [Int]
    let axis: Int
    let spread: Int
    init(_ colors: [Int]) {
        self.colors = colors
        let axes = (0..<3).map { i in
            let values = colors.map { channels($0)[i] }
            return values.max()! - values.min()!
        }
        axis = axes.indices.max(by: { axes[$0] < axes[$1] })!
        spread = axes[axis]
    }
}

let counts = Dictionary(rgb.filter { $0 >= 0 }.map { ($0, 1) }, uniquingKeysWith: +)
var buckets = [Bucket(counts.keys.sorted())]
while buckets.count < 128, let widest = buckets.indices.filter({ buckets[$0].colors.count > 1 })
    .max(by: { buckets[$0].spread < buckets[$1].spread }) {
    let pick = buckets.remove(at: widest)
    let ordered = pick.colors.sorted {
        let a = channels($0)[pick.axis], b = channels($1)[pick.axis]
        return a == b ? $0 < $1 : a < b
    }
    let split = ordered.count / 2
    buckets.append(Bucket(Array(ordered[..<split])))
    buckets.append(Bucket(Array(ordered[split...])))
}
let palette = buckets.map { bucket in
    let weight = bucket.colors.reduce(0) { $0 + counts[$1]! }
    let center = (0..<3).map { i in
        bucket.colors.reduce(0) { $0 + counts[$1]! * channels($1)[i] } / weight
    }
    return ((center[0]+1)/2) << 11 | center[1] << 5 | ((center[2]+1)/2)
}
let indices = Dictionary(uniqueKeysWithValues: buckets.enumerated().flatMap { index, bucket in
    bucket.colors.map { ($0, index) }
})
func pack(_ pixels: [Int]) -> (bytes:[Int], offsets:[Int]) {
    var bytes: [Int] = [], offsets = [0]
    for y in 0..<height {
        let row = Array(pixels[(y*width)..<((y+1)*width)])
        var x = 0
        var literal: [Int] = []
        func flush() {
            guard !literal.isEmpty else { return }
            bytes.append(literal.count - 1)
            bytes.append(contentsOf: literal)
            literal.removeAll(keepingCapacity: true)
        }
        while x < width {
            var count = 1
            while count < 128 && x + count < width && row[x+count] == row[x] { count += 1 }
            if count >= 3 {
                flush()
                bytes.append(128 + count - 1)
                bytes.append(row[x])
                x += count
            } else {
                literal.append(row[x])
                x += 1
                if literal.count == 128 { flush() }
            }
        }
        flush()
        offsets.append(bytes.count)
    }
    precondition(bytes.count < 65536, "sprite stream exceeds 16-bit row offsets")
    return (bytes, offsets)
}

func table(_ values: [Int], type: String, name: String, perLine: Int) -> String {
    let rows = stride(from: 0, to: values.count, by: perLine).map { i in
        "    " + values[i..<min(values.count, i+perLine)].map(String.init).joined(separator: ", ") + ","
    }
    return "static const \(type) \(name)[] = {\n" + rows.joined(separator: "\n") + "\n};\n"
}
let imageName = mega ? "mega" : playing ? "symphotron" : "lineup"
let prefix = imageName.uppercased()
// The playing pose reserves index zero for transparency.
let indexed = pack(rgb.map { pixel in indices[pixel].map { $0 + (playing ? 1 : 0) } ?? 0 })
var header = """
/* Generated from art/\(imageName).png by art/pack.swift. */
#define \(prefix)_W \(width)
#define \(prefix)_H \(height)

""" + table(playing ? [0] + palette : palette, type: "uint16_t", name: imageName + "_colors", perLine: 12)
    + table(indexed.offsets, type: "uint16_t", name: imageName + "_rows", perLine: 12)
    + table(indexed.bytes, type: "uint8_t", name: imageName + "_pixels", perLine: 24)
if mega {
    let masks = pack(rgb.indices.map(layer))
    header += table(masks.offsets, type: "uint16_t", name: "mega_mask_rows", perLine: 12)
    header += table(masks.bytes, type: "uint8_t", name: "mega_mask_pixels", perLine: 24)
}
try header.write(toFile: paths[1], atomically: true, encoding: .utf8)
print("\(width)×\(height), \(palette.count) colors, \(indexed.bytes.count) packed color bytes")
