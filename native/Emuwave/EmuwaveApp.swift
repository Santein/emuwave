import SwiftUI

@main
struct EmuwaveApp: App {
    @StateObject private var emu: Emulator
    @StateObject private var mpk: MPK

    init() {
        let e = Emulator()
        let m = MPK()
        m.emu = e
        _emu = StateObject(wrappedValue: e)
        _mpk = StateObject(wrappedValue: m)
    }

    var body: some Scene {
        Window("Emuwave", id: "main") {
            ContentView(emu: emu, mpk: mpk)
                .frame(minWidth: 1180, minHeight: 760)
        }
        .windowStyle(.hiddenTitleBar)
        .defaultSize(width: 1480, height: 960)
        .commands {
            CommandMenu("Instrument") {
                Button("Previous") { emu.step(-1) }.keyboardShortcut("[", modifiers: .command)
                Button("Next") { emu.step(1) }.keyboardShortcut("]", modifiers: .command)
                Divider()
                Button("All Notes Off") { emu.panic() }.keyboardShortcut(".", modifiers: .command)
                Button("Reboot") { emu.boot(emu.current) }.keyboardShortcut("r", modifiers: .command)
            }
        }
    }
}
