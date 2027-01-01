// The app's icon from the desktop app's (studio/packaging/waveod-studio.ico, the one the Mac app gets): its 256 px
// PNG entry, enlarged to the 1024 px iOS asks for and laid on black, since an iOS icon has no transparency.
//   swift ios/Scripts/make_icon.swift        (from the repository's root)
import AppKit

let ico = try Data(contentsOf: URL(fileURLWithPath: "studio/packaging/waveod-studio.ico"))
func number(_ at: Int, _ bytes: Int) -> Int { (0..<bytes).reduce(0) { $0 | Int(ico[at + $1]) << (8 * $1) } }
let entries = (0..<number(4, 2)).map { (size: number(14 + 16 * $0, 4), offset: number(18 + 16 * $0, 4)) }
let largest = entries.first { ico[$0.offset] == 0x89 }!          // the PNG one is the 256 px one
let source = NSBitmapImageRep(data: ico.subdata(in: largest.offset..<largest.offset + largest.size))!.cgImage!

let side = 1024
let context = CGContext(data: nil, width: side, height: side, bitsPerComponent: 8, bytesPerRow: 0,
                        space: CGColorSpace(name: CGColorSpace.sRGB)!,
                        bitmapInfo: CGImageAlphaInfo.noneSkipLast.rawValue)!
let square = CGRect(x: 0, y: 0, width: side, height: side)
context.setFillColor(CGColor(gray: 0, alpha: 1))
context.fill(square)
context.interpolationQuality = .high
context.draw(source, in: square)
let png = NSBitmapImageRep(cgImage: context.makeImage()!).representation(using: .png, properties: [:])!
try png.write(to: URL(fileURLWithPath: "ios/Waveod/Assets.xcassets/AppIcon.appiconset/icon-1024.png"))
