import AVFoundation
import AppKit
import Foundation

/// The FM-1: the Rust core's engine (booting, input, what it shows) and the audio device pulling its frames.
@MainActor
final class Emulator: ObservableObject {
    static let width = Int(ew_panel_width())
    static let height = Int(ew_panel_height())
    /// FM-1 matrix ids: buttons 0..13, keys 14..40 (F3..G5, 21 = C4)
    static let buttons: [String: UInt32] = ["OCT-": 0, "OCT+": 1, "FX": 2, "SCL": 3, "ENV": 4, "LFO": 5, "EDIT": 6,
                                            "GLO": 7, "HOME": 8, "SAVE": 9, "ARP": 10, "SEQ": 11, "PLAY": 12, "REC": 13]
    /// matrix encoders
    static let encoders: [String: UInt32] = ["SELECT": 0, "ALGORITHM": 1, "KNOB1": 2, "KNOB2": 3, "KNOB3": 4,
                                             "KNOB4": 5, "PRESETS": 6]
    static let potRest = 900

    let library = Library()
    @Published private(set) var current: Instrument
    @Published var status = "starting…"
    @Published var load: Double = 0
    @Published var speed: Double = 0
    @Published var mhz: Int { didSet { UserDefaults.standard.set(mhz, forKey: "mhz"); boot(current) } }
    @Published var theme: Int { didSet { UserDefaults.standard.set(theme, forKey: "theme") } }
    @Published var latency: Int { didSet { UserDefaults.standard.set(latency, forKey: "latency"); ew_set_lead(UInt32(latency)) } }
    let themes: [String] = (0..<ew_panel_theme_count()).map { String(cString: ew_panel_theme_name($0)) }

    // the panel as drawn
    private var down = [UInt8](repeating: 0, count: 41)
    private var holds = [Int](repeating: 0, count: 41)
    private var encClicks = [Int32](repeating: 0, count: 7)
    private var turning = [UInt32](repeating: 0, count: 8)
    private(set) var pot: Int
    private var lcd = [UInt16](repeating: 0, count: 240 * 240)
    private var leds = [Float](repeating: 0, count: 41)
    private var pixels = [UInt32](repeating: 0, count: Emulator.width * Emulator.height)
    private var encPanel: [UInt32: Int] = [:]

    private let audio = AVAudioEngine()
    private var bootsSent: UInt64 = 0
    private var savedRev: UInt64 = 0
    private var savingFor: Instrument?
    private var frameCount = 0

    init() {
        let d = UserDefaults.standard
        mhz = d.object(forKey: "mhz") as? Int ?? 240
        latency = d.object(forKey: "latency") as? Int ?? 1024
        pot = d.object(forKey: "pot") as? Int ?? Emulator.potRest
        let names = (0..<ew_panel_theme_count()).map { String(cString: ew_panel_theme_name($0)) }
        theme = d.object(forKey: "theme") as? Int ?? max(0, names.firstIndex(of: "Black") ?? 0)
        current = library.instrument(d.string(forKey: "instrument") ?? "") ?? library.instrument("cs1")!
        for i in 0..<7 { encPanel[ew_panel_enc_id(UInt32(i))] = i }
        ew_start(UInt32(latency))
        startAudio()
        boot(current)
        Timer.scheduledTimer(withTimeInterval: 1, repeats: true) { [weak self] _ in
            MainActor.assumeIsolated { self?.keepSaves() }
        }
        NotificationCenter.default.addObserver(forName: NSApplication.willTerminateNotification, object: nil, queue: .main) { [weak self] _ in
            MainActor.assumeIsolated { self?.keepSaves() }
        }
    }

    // ---------------------------------------------------------------- audio
    private nonisolated static func sourceNode() -> AVAudioSourceNode {
        let format = AVAudioFormat(standardFormatWithSampleRate: 44_100, channels: 2)!
        return AVAudioSourceNode(format: format) { _, _, frames, abl -> OSStatus in
            let b = UnsafeMutableAudioBufferListPointer(abl)
            guard b.count >= 2, let l = b[0].mData, let r = b[1].mData else { return noErr }
            ew_pull(l.assumingMemoryBound(to: Float.self), r.assumingMemoryBound(to: Float.self), frames)
            return noErr
        }
    }

    private func startAudio() {
        let src = Emulator.sourceNode()
        audio.attach(src)
        audio.connect(src, to: audio.mainMixerNode, format: AVAudioFormat(standardFormatWithSampleRate: 44_100, channels: 2))
        do { try audio.start() } catch { status = "audio did not start: \(error.localizedDescription)" }
        NotificationCenter.default.addObserver(forName: .AVAudioEngineConfigurationChange, object: audio, queue: .main) { [weak self] _ in
            MainActor.assumeIsolated { try? self?.audio.start() }   // (headphones plugged in, another output picked)
        }
    }

    // ---------------------------------------------------------------- booting and saves
    func select(_ inst: Instrument) {
        guard inst != current else { return }
        current = inst
        UserDefaults.standard.set(inst.id, forKey: "instrument")
        boot(inst)
    }

    func step(_ by: Int) {
        let all = library.instruments
        let i = (all.firstIndex(of: current) ?? 0) + by
        select(all[(i % all.count + all.count) % all.count])
    }

    func boot(_ inst: Instrument) {
        keepSaves()
        guard let pkg = library.data(inst.package) else { status = "\(inst.title): its firmware is missing"; return }
        let saved = Saves.load(inst.id)
        let cart = library.data(inst.flash)          // (the stock firmware: none, its save as it is)
        let sectors = saved.map { s in cart.map { Saves.over($0, s) } ?? s } ?? cart ?? Data()
        let script = library.script(inst)
        down = [UInt8](repeating: 0, count: 41)
        holds = [Int](repeating: 0, count: 41)
        let r: Int32 = pkg.withUnsafeBytes { p in
            sectors.withUnsafeBytes { s in
                (script?.bytes ?? []).withUnsafeBufferPointer { sc in
                    ew_boot(p.bindMemory(to: UInt8.self).baseAddress, p.count, s.bindMemory(to: UInt8.self).baseAddress, s.count,
                            UInt32(mhz), script?.ms ?? 0, sc.baseAddress, sc.count)
                }
            }
        }
        if r != 0 { status = "\(inst.title): its saves could not be read"; return }
        bootsSent += 1
        savingFor = inst
        savedRev = ew_save_revision()
        if pot != Emulator.potRest { ew_pot(UInt32(pot)) }
        status = "\(inst.title) · \(mhz) MHz" + (saved != nil ? " · your saves restored" : "")
    }

    /// What the running synth saved, to its file (only once the engine runs the machine booted last).
    func keepSaves() {
        guard let inst = savingFor else { return }
        var st = EwStats()
        ew_view(nil, nil, &st)
        let rev = ew_save_revision()
        guard st.boots == bootsSent, rev != savedRev else { return }
        let n = ew_save_copy(nil, 0)
        var buf = [UInt8](repeating: 0, count: n)
        guard ew_save_copy(&buf, n) == n else { return }
        Saves.write(inst.id, Data(buf))
        savedRev = rev
    }

    func resetSaves() {
        savingFor = nil
        Saves.drop(current.id)
        boot(current)
    }

    // ---------------------------------------------------------------- input
    func press(_ id: Int) {
        guard (0..<41).contains(id) else { return }
        holds[id] += 1
        if holds[id] == 1 { down[id] = 1; ew_key(UInt32(id), true) }
    }

    func release(_ id: Int) {
        guard (0..<41).contains(id), holds[id] > 0 else { return }
        holds[id] -= 1
        if holds[id] == 0 { down[id] = 0; ew_key(UInt32(id), false) }
    }

    /// by the panel's encoder index (as panel hits name them)
    func turnPanel(_ i: Int, _ clicks: Int) {
        guard (0..<7).contains(i), clicks != 0 else { return }
        encClicks[i] += Int32(clicks)
        turning[i] = 10
        ew_enc(ew_panel_enc_id(UInt32(i)), Int32(clicks))
    }

    /// by the matrix encoder
    func turn(_ enc: UInt32, _ clicks: Int) { turnPanel(encPanel[enc] ?? 0, clicks) }

    func setPot(_ v: Int) {
        pot = max(0, min(1023, v))
        turning[7] = 10
        ew_pot(UInt32(pot))
        UserDefaults.standard.set(pot, forKey: "pot")
    }

    /// MIDI channels (0..15) note-ons went out on, for panic().
    private var playedOn = Set<UInt8>()

    func midi(_ bytes: [UInt8]) {
        if let s = bytes.first, s & 0xF0 == 0x90 { playedOn.insert(s & 0x0F) }
        bytes.withUnsafeBufferPointer { ew_midi($0.baseAddress, $0.count) }
    }

    /// All Notes Off and sustain off on every channel, and, as not every firmware honours CC 123 (M-VAVE's stock one
    /// does not), a note-off for each of the 128 notes on every channel a note was played on (MIDI IN runs at 31250
    /// baud: 384 bytes, about 0.12 s a channel).
    func panic() {
        for ch in 0..<16 { midi([0xB0 | UInt8(ch), 123, 0, 0xB0 | UInt8(ch), 64, 0]) }
        for ch in playedOn { midi((0..<128).flatMap { [0x80 | ch, UInt8($0), 0] }) }
        playedOn.removeAll()
        for i in 0..<41 where holds[i] > 0 { holds[i] = 1; release(i) }
    }

    // ---------------------------------------------------------------- drawing
    /// The panel as it is now (called by the panel view on each display frame).
    func panelImage() -> CGImage? {
        var st = EwStats()
        ew_view(&lcd, &leds, &st)
        ew_panel_draw(UInt32(theme), lcd, leds, down, encClicks, turning, UInt32(pot), &pixels)
        for i in 0..<8 where turning[i] > 0 { turning[i] -= 1 }
        frameCount += 1
        if frameCount % 30 == 0 { stats(st) }
        return pixels.withUnsafeMutableBytes { p -> CGImage? in
            let ctx = CGContext(data: p.baseAddress, width: Emulator.width, height: Emulator.height, bitsPerComponent: 8,
                                bytesPerRow: Emulator.width * 4, space: CGColorSpace(name: CGColorSpace.sRGB)!,
                                bitmapInfo: CGBitmapInfo.byteOrder32Little.rawValue | CGImageAlphaInfo.noneSkipFirst.rawValue)
            return ctx?.makeImage()
        }
    }

    private func stats(_ st: EwStats) {
        guard st.boots == bootsSent else { return }
        load = Double(st.load)
        speed = Double(st.speed)
        if st.halted {
            var buf = [CChar](repeating: 0, count: 512)
            if ew_halt_message(&buf, 512) > 0 { status = "\(current.title): \(String(cString: buf))" }
        }
    }
}
