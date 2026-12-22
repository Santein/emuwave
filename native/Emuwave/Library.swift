import AppKit
import Foundation

/// One instrument of the library: M-VAVE's stock firmware, or fm1-dock with a synth of its catalog installed
/// (app/library.json, made by tools/build_carts.py).
struct Instrument: Codable, Identifiable, Hashable {
    let id: String
    let title: String
    var by: String?
    var kind: String
    var description: String
    var package: String
    var flash: String?
    var module: String?
    var shot: String?
    var accent: String?
    var voices: String?
    var save: String?
    var version: String?
    var original: String?
    var license: String?
    var midiChannel: Int?
    var tags: [String]?
}

struct LibraryFile: Codable {
    let stock: Instrument
    let carts: [Instrument]
    let effects: [String]
}

final class Library {
    let instruments: [Instrument]
    let effects: [String]
    private let root: URL
    private var images: [String: NSImage] = [:]

    init() {
        root = Bundle.main.resourceURL!
        let data = try! Data(contentsOf: root.appendingPathComponent("library.json"))
        let file = try! JSONDecoder().decode(LibraryFile.self, from: data)
        instruments = [file.stock] + file.carts
        effects = file.effects
    }

    func url(_ path: String) -> URL { root.appendingPathComponent(path) }
    func data(_ path: String?) -> Data? { path.flatMap { try? Data(contentsOf: url($0)) } }

    func image(_ inst: Instrument) -> NSImage? {
        guard let shot = inst.shot else { return nil }
        if let i = images[shot] { return i }
        let i = NSImage(contentsOf: url(shot))
        images[shot] = i
        return i
    }

    func instrument(_ id: String) -> Instrument? { instruments.first { $0.id == id } }
}

/// What each synth saved, kept per synth: ~/Library/Application Support/Emuwave/saves/<id>.flash
enum Saves {
    static let dir: URL = {
        let d = FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask)[0]
            .appendingPathComponent("Emuwave/saves", isDirectory: true)
        try? FileManager.default.createDirectory(at: d, withIntermediateDirectories: true)
        return d
    }()
    static func url(_ id: String) -> URL { dir.appendingPathComponent("\(id).flash") }
    static func load(_ id: String) -> Data? { try? Data(contentsOf: url(id)) }
    static func write(_ id: String, _ data: Data) { try? data.write(to: url(id), options: .atomic) }
    static func drop(_ id: String) { try? FileManager.default.removeItem(at: url(id)) }

    /// A save holds the whole flash, the synth's module as it was then too. A cart boots with its own module as built
    /// now, and from the save only what the player wrote (fm1-dock's flash map, dock.c): the settings' sector and what
    /// is above the modules' area (the preset banks). A record: the sector's offset (u32 LE), its 4096 bytes. As the
    /// web app's bootFlash (app/app.js).
    static func over(_ inst: Instrument, _ cart: Data, _ saved: Data?) -> Data {
        let record = 4 + 4096, settingsAt = 0x95000, modulesEnd = 0xE0000
        let bytes = [UInt8](saved ?? Data())
        var out = cart, settings: [UInt8]?
        for o in stride(from: 0, through: bytes.count - record, by: record) {
            let at = Int(bytes[o]) | Int(bytes[o + 1]) << 8 | Int(bytes[o + 2]) << 16 | Int(bytes[o + 3]) << 24
            if at == settingsAt { settings = Array(bytes[o + 4..<o + record]) }
            else if at >= modulesEnd { out.append(contentsOf: bytes[o..<o + record]) }
        }
        out.append(contentsOf: le32(UInt32(settingsAt)) + settingsNaming(inst, settings))
        return out
    }

    /// The settings' sector (dock.c st_t) naming the synth to start, over the player's own settings if there are any:
    /// fm1-dock then starts it at once, and once (a SELECT sent after the boot started it a second time).
    private static func settingsNaming(_ inst: Instrument, _ saved: [UInt8]?) -> [UInt8] {
        let magic = le32(0x53425248), length = 2016, len = le32(UInt32(length))
        var s = saved ?? []
        if s.count != 4096 || Array(s[0..<4]) != magic || Array(s[4..<8]) != len || Array(s[8..<12]) != le32(crc32(s[12..<length])) {
            s = magic + len + [UInt8](repeating: 0, count: length - 8) + [UInt8](repeating: 0xFF, count: 4096 - length)
        }
        // a module's key: the CRC of its name, 23 characters at most (the sine is the host's own, "(built in)")
        let name = inst.id == "sine" ? "(built in)" : inst.module ?? inst.title
        s.replaceSubrange(12..<16, with: le32(crc32(Array(name.utf8.prefix(23))[...])))
        s.replaceSubrange(8..<12, with: le32(crc32(s[12..<length])))
        return s
    }
    private static func le32(_ v: UInt32) -> [UInt8] { (0..<4).map { UInt8(truncatingIfNeeded: v >> (8 * $0)) } }
    private static func crc32(_ bytes: ArraySlice<UInt8>) -> UInt32 {
        var c: UInt32 = ~0
        for b in bytes { c ^= UInt32(b); for _ in 0..<8 { c = c & 1 != 0 ? (c >> 1) ^ 0xEDB88320 : c >> 1 } }
        return ~c
    }
}
