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
    var script: String?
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

    /// The input script ("ms:mHEX"): the MIDI bytes that pick the synth once fm1-dock has booted.
    func script(_ inst: Instrument) -> (ms: UInt32, bytes: [UInt8])? {
        guard let text = data(inst.script).flatMap({ String(data: $0, encoding: .utf8) }) else { return nil }
        let parts = text.trimmingCharacters(in: .whitespacesAndNewlines).components(separatedBy: ":m")
        guard parts.count == 2, let ms = UInt32(parts[0]) else { return nil }
        let hex = Array(parts[1])
        var bytes: [UInt8] = []
        var i = 0
        while i + 1 < hex.count {
            if let b = UInt8(String(hex[i...i + 1]), radix: 16) { bytes.append(b) }
            i += 2
        }
        return (ms, bytes)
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
}
