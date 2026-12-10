import AppKit
import QuartzCore
import SwiftUI

/// The FM-1's front panel, drawn by the core every display frame: click and hold keys and buttons (drag across the
/// keys for a glissando), drag or scroll the knobs, and play it from the computer keyboard.
struct PanelView: NSViewRepresentable {
    let emu: Emulator
    func makeNSView(context: Context) -> PanelNSView { PanelNSView(emu: emu) }
    func updateNSView(_ view: PanelNSView, context: Context) {}
}

final class PanelNSView: NSView {
    let emu: Emulator
    private var link: CADisplayLink?
    private var grab = -1, held = -1, lastY: CGFloat = 0, acc: CGFloat = 0, wheelAcc: CGFloat = 0
    private var keysHeld: [UInt16: Int] = [:]

    init(emu: Emulator) {
        self.emu = emu
        super.init(frame: .zero)
        wantsLayer = true
        layer?.contentsGravity = .resizeAspect
        layer?.magnificationFilter = .linear
        layer?.minificationFilter = .trilinear
        layer?.backgroundColor = NSColor.black.cgColor
    }

    required init?(coder: NSCoder) { fatalError() }

    override func viewDidMoveToWindow() {
        super.viewDidMoveToWindow()
        link?.invalidate()
        guard window != nil else { return }
        link = displayLink(target: self, selector: #selector(tick))
        link?.add(to: .main, forMode: .common)
        window?.makeFirstResponder(self)
    }

    @objc private func tick() {
        MainActor.assumeIsolated { layer?.contents = emu.panelImage() }
    }

    override var acceptsFirstResponder: Bool { true }
    override var isFlipped: Bool { true }

    /// a point of the view in the panel's pixels (the panel is drawn aspect-fit, centred)
    private func panelPoint(_ e: NSEvent) -> CGPoint {
        let p = convert(e.locationInWindow, from: nil)
        let (w, h) = (CGFloat(Emulator.width), CGFloat(Emulator.height))
        let s = min(bounds.width / w, bounds.height / h)
        let ox = (bounds.width - w * s) / 2, oy = (bounds.height - h * s) / 2
        return CGPoint(x: (p.x - ox) / s, y: (p.y - oy) / s)
    }

    private func hit(_ p: CGPoint) -> Int { Int(ew_panel_hit(Float(p.x), Float(p.y))) }

    override func mouseDown(with e: NSEvent) {
        window?.makeFirstResponder(self)
        let p = panelPoint(e)
        grab = hit(p)
        lastY = p.y
        acc = 0
        held = -1
        MainActor.assumeIsolated {
            if grab >= 100 && grab < 200 { held = grab - 100; emu.press(held) }
        }
    }

    override func mouseDragged(with e: NSEvent) {
        let p = panelPoint(e)
        MainActor.assumeIsolated {
            if held >= 14 && held < 41 {
                let h = hit(p)
                if h >= 114 && h < 141 && h - 100 != held { emu.release(held); held = h - 100; emu.press(held) }
            } else if grab >= 0 && grab < 7 {
                acc += lastY - p.y
                while acc >= 10 { acc -= 10; emu.turnPanel(grab, 1) }
                while acc <= -10 { acc += 10; emu.turnPanel(grab, -1) }
            } else if grab == 7 {
                emu.setPot(emu.pot + Int((lastY - p.y) * 4))
            }
        }
        lastY = p.y
    }

    override func mouseUp(with e: NSEvent) {
        MainActor.assumeIsolated { if held >= 0 { emu.release(held) } }
        held = -1
        grab = -1
    }

    override func scrollWheel(with e: NSEvent) {
        let h = hit(panelPoint(e))
        guard (0...7).contains(h) else { return }
        MainActor.assumeIsolated {
            if h == 7 { emu.setPot(emu.pot + Int(e.scrollingDeltaY * 2)); return }
            wheelAcc += e.scrollingDeltaY
            let step: CGFloat = e.hasPreciseScrollingDeltas ? 12 : 1
            while wheelAcc >= step { wheelAcc -= step; emu.turnPanel(h, 1) }
            while wheelAcc <= -step { wheelAcc += step; emu.turnPanel(h, -1) }
        }
    }

    // computer keyboard: A W S E D F T G Y H U J K O L P ; ' = C4..F5, Z X octave, Space PLAY, Shift-Space REC,
    // 1..0 FX SCL ENV LFO EDIT GLO HOME SAVE ARP SEQ, arrows and , . the encoders
    private static let piano = Array("awsedftgyhujkolp;'")
    private static let keyButtons: [Character: Int] = ["z": 0, "x": 1, "1": 2, "2": 3, "3": 4, "4": 5, "5": 6, "6": 7,
                                                       "7": 8, "8": 9, "9": 10, "0": 11]

    private func keyId(_ e: NSEvent) -> Int {
        guard let c = e.charactersIgnoringModifiers?.lowercased().first else { return -1 }
        if c == " " { return e.modifierFlags.contains(.shift) ? 13 : 12 }
        if let i = Self.piano.firstIndex(of: c) { return 21 + i }
        return Self.keyButtons[c] ?? -1
    }

    override func keyDown(with e: NSEvent) {
        if e.modifierFlags.contains(.command) { super.keyDown(with: e); return }
        MainActor.assumeIsolated {
            switch e.keyCode {
            case 123: emu.turnPanel(0, -1); return      // left / right: SELECT
            case 124: emu.turnPanel(0, 1); return
            case 125: emu.turnPanel(2, -1); return      // down / up: ALGORITHM
            case 126: emu.turnPanel(2, 1); return
            default: break
            }
            if e.charactersIgnoringModifiers == "," { emu.turnPanel(1, -1); return }   // , . PRESETS
            if e.charactersIgnoringModifiers == "." { emu.turnPanel(1, 1); return }
            guard !e.isARepeat else { return }
            let id = keyId(e)
            guard id >= 0 else { return }
            keysHeld[e.keyCode] = id
            emu.press(id)
        }
    }

    override func keyUp(with e: NSEvent) {
        MainActor.assumeIsolated {
            if let id = keysHeld.removeValue(forKey: e.keyCode) { emu.release(id) }
        }
    }
}
