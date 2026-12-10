import CoreMIDI
import Foundation

/// What an MPK control does on the FM-1.
enum Target: String, CaseIterable, Codable, Identifiable {
    case knob1 = "KNOB1", knob2 = "KNOB2", knob3 = "KNOB3", knob4 = "KNOB4"
    case select = "SELECT", presets = "PRESETS", algorithm = "ALGORITHM", master = "MASTER"
    case octDown = "OCT-", octUp = "OCT+", fx = "FX", scl = "SCL", env = "ENV", lfo = "LFO", edit = "EDIT", glo = "GLO"
    case home = "HOME", save = "SAVE", arp = "ARP", seq = "SEQ", play = "PLAY", rec = "REC"
    case keysMode = "KEYS MODE", panic = "PANIC", prevSynth = "PREV SYNTH", nextSynth = "NEXT SYNTH", none = "NONE"
    var id: String { rawValue }
}

struct Control: Codable, Equatable {
    var cc: Bool
    var ch: Int
    var num: Int
    var to: Target
    var source: String { "\(cc ? "CC" : "N")\(num) ch\(ch)" }
}

struct MPKMap: Codable, Equatable {
    var knobs: [Control]
    var pads: [Control]

    /// The MPK mini's factory program 1 (mk3; the mk2, Play and IV the same): keys on channel 1, pads on channel 10
    /// (bank A notes 36-43, bank B 44-51), knobs CC 70-77. As fm1-emu's own profile for it (crates/fm1-map).
    static let factory = MPKMap(
        knobs: zip(70..., [Target.knob1, .knob2, .knob3, .knob4, .select, .presets, .algorithm, .master])
            .map { Control(cc: true, ch: 1, num: $0, to: $1) },
        pads: zip(36..., [Target.play, .rec, .seq, .arp, .fx, .env, .lfo, .glo,
                          .octDown, .octUp, .keysMode, .panic, .scl, .edit, .save, .home])
            .map { Control(cc: false, ch: 10, num: $0, to: $1) })
}

enum KeysMode: String, CaseIterable, Identifiable {
    case midi = "MIDI IN (synth's own)", panel = "FM-1 keys"
    var id: String { rawValue }
}

enum KnobMode: String, CaseIterable, Identifiable {
    case absolute = "Absolute (factory)", rel64 = "Relative (64 = still)", rel2c = "Relative (1 / 127)"
    var id: String { rawValue }
}

/// The MPK Mini (any MIDI input): CoreMIDI in, through the mapping, to the FM-1.
@MainActor
final class MPK: ObservableObject {
    @Published var map: MPKMap { didSet { save() } }
    @Published var bank = 0
    @Published var learning: (pads: Bool, index: Int)?
    @Published var keysMode: KeysMode { didSet { UserDefaults.standard.set(keysMode.rawValue, forKey: "keysMode") } }
    @Published var keysChannel: Int { didSet { UserDefaults.standard.set(keysChannel, forKey: "keysChannel") } }
    @Published var knobMode: KnobMode { didSet { UserDefaults.standard.set(knobMode.rawValue, forKey: "knobMode") } }
    @Published var sources: [String] = []
    @Published var input: String { didSet { UserDefaults.standard.set(input, forKey: "midiInput") } }
    @Published var knobValue = [Int](repeating: 64, count: 8)
    @Published var padLit = Set<Int>()
    @Published var activity = false
    @Published var flashKnob: Int?

    weak var emu: Emulator?
    private var client = MIDIClientRef()
    private var port = MIDIPortRef()
    private var lastCC: [Int: Int] = [:]
    private var panelNote: [Int: Int] = [:]
    private var activityOff: DispatchWorkItem?

    init() {
        let d = UserDefaults.standard
        map = (d.data(forKey: "mpkMap").flatMap { try? JSONDecoder().decode(MPKMap.self, from: $0) }) ?? .factory
        keysMode = KeysMode(rawValue: d.string(forKey: "keysMode") ?? "") ?? .midi
        keysChannel = d.integer(forKey: "keysChannel")
        knobMode = KnobMode(rawValue: d.string(forKey: "knobMode") ?? "") ?? .absolute
        input = d.string(forKey: "midiInput") ?? ""
        MIDIClientCreateWithBlock("Emuwave" as CFString, &client) { [weak self] n in
            if n.pointee.messageID == .msgSetupChanged { DispatchQueue.main.async { self?.connect() } }
        }
        MIDIInputPortCreateWithProtocol(client, "in" as CFString, ._1_0, &port) { [weak self] list, src in
            // (CoreMIDI's thread: to the main thread, where the mapping and the emulator's input live)
            let msgs = MPK.decode(list)
            let name = src.map { Unmanaged<CFString>.fromOpaque($0).takeUnretainedValue() as String } ?? ""
            DispatchQueue.main.async { for m in msgs { self?.handle(m, from: name) } }
        }
        connect()
    }

    var mpkName: String? { sources.first { $0.localizedCaseInsensitiveContains("mpk") } }

    /// every source connected; the one picked (or all) is played
    func connect() {
        var names: [String] = []
        for i in 0..<MIDIGetNumberOfSources() {
            let src = MIDIGetSource(i)
            var name: Unmanaged<CFString>?
            MIDIObjectGetStringProperty(src, kMIDIPropertyDisplayName, &name)
            let n = name?.takeRetainedValue() as String? ?? "MIDI \(i)"
            names.append(n)
            MIDIPortDisconnectSource(port, src)
            let ctx = Unmanaged.passRetained(n as CFString).toOpaque()
            MIDIPortConnectSource(port, src, ctx)
        }
        sources = names
    }

    /// MIDI 1.0 messages out of a UMP event list (channel voice messages only).
    nonisolated static func decode(_ list: UnsafePointer<MIDIEventList>) -> [[UInt8]] {
        var out: [[UInt8]] = []
        for packet in list.unsafeSequence() {
            let words = MIDIEventPacket.WordCollection(packet)
            for w in words where w >> 28 == 2 {
                let st = UInt8((w >> 16) & 0xFF), d1 = UInt8((w >> 8) & 0x7F), d2 = UInt8(w & 0x7F)
                out.append((st & 0xF0) == 0xC0 || (st & 0xF0) == 0xD0 ? [st, d1] : [st, d1, d2])
            }
        }
        return out
    }

    private func save() {
        if let d = try? JSONEncoder().encode(map) { UserDefaults.standard.set(d, forKey: "mpkMap") }
    }

    func learn(pads: Bool, _ i: Int) {
        learning = learning.map { $0.pads == pads && $0.index == i } == true ? nil : (pads, i)
    }

    func assign(pads: Bool, _ i: Int, _ t: Target) {
        if pads { map.pads[i].to = t } else { map.knobs[i].to = t }
    }

    private func pulse() {
        activity = true
        activityOff?.cancel()
        let w = DispatchWorkItem { [weak self] in self?.activity = false }
        activityOff = w
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.08, execute: w)
    }

    private func clicks(_ key: Int, _ v: Int) -> Int {
        switch knobMode {
        case .rel64: return v - 64
        case .rel2c: return v < 64 ? v : v - 128
        case .absolute:
            defer { lastCC[key] = v }
            guard let last = lastCC[key] else { return 0 }
            if v == last && (v == 0 || v == 127) { return v == 127 ? 1 : -1 }   // at the end of its travel: on that way
            return v - last
        }
    }

    private func act(_ t: Target, _ on: Bool) {
        guard let emu else { return }
        if let id = Emulator.buttons[t.rawValue] {
            if on { emu.press(Int(id)) } else { emu.release(Int(id)) }
            return
        }
        guard on else { return }
        switch t {
        case .keysMode: keysMode = keysMode == .midi ? .panel : .midi
        case .panic: emu.panic()
        case .prevSynth: emu.step(-1)
        case .nextSynth: emu.step(1)
        default: if let e = Emulator.encoders[t.rawValue] { emu.turn(e, 1) }
        }
    }

    func handle(_ m: [UInt8], from source: String) {
        guard let emu, !m.isEmpty, input.isEmpty || input == source else { return }
        pulse()
        var d = m
        let st = d[0] & 0xF0, ch = Int(d[0] & 0x0F) + 1
        let num = d.count > 1 ? Int(d[1]) : 0, val = d.count > 2 ? Int(d[2]) : 0
        if let l = learning, st == 0xB0 || (st == 0x90 && val > 0) {
            let b = Control(cc: st == 0xB0, ch: ch, num: num, to: l.pads ? map.pads[l.index].to : map.knobs[l.index].to)
            if l.pads { map.pads[l.index] = b } else { map.knobs[l.index] = b }
            learning = nil
            return
        }
        if st == 0xB0 {
            if let k = map.knobs.firstIndex(where: { $0.cc && $0.ch == ch && $0.num == num }) {
                knobValue[k] = val
                let t = map.knobs[k].to
                if t == .master { emu.setPot(val * 1023 / 127) }
                else if let e = Emulator.encoders[t.rawValue] { let c = clicks(ch * 128 + num, val); if c != 0 { emu.turn(e, c) } }
                else { act(t, val > 63) }
                return
            }
            if let p = map.pads.firstIndex(where: { $0.cc && $0.ch == ch && $0.num == num }) {
                if val > 63 { padLit.insert(p) } else { padLit.remove(p) }
                act(map.pads[p].to, val > 63)
                return
            }
        }
        if st == 0x90 || st == 0x80 {
            let on = st == 0x90 && val > 0
            if let p = map.pads.firstIndex(where: { !$0.cc && $0.ch == ch && $0.num == num }) {
                if on { padLit.insert(p) } else { padLit.remove(p) }
                act(map.pads[p].to, on)
                return
            }
            if keysMode == .panel {
                if on {
                    var n = num
                    while n < 53 { n += 12 }                 // into the FM-1's own 27 keys, F3..G5
                    while n > 79 { n -= 12 }
                    let id = n - 53 + 14
                    panelNote[num] = id
                    emu.press(id)
                } else if let id = panelNote.removeValue(forKey: num) { emu.release(id) }
                return
            }
        }
        // keys, joystick, sustain, aftertouch: into the FM-1's MIDI IN jack
        let want = keysChannel == 0 ? (emu.current.midiChannel ?? 0) : keysChannel
        if want > 0 { d[0] = (d[0] & 0xF0) | UInt8(want - 1) }
        emu.midi(d)
    }
}
