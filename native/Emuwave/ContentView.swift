import SwiftUI

struct ContentView: View {
    @ObservedObject var emu: Emulator
    @ObservedObject var mpk: MPK

    var body: some View {
        VStack(spacing: 14) {
            TopBar(emu: emu)
            HStack(alignment: .top, spacing: 16) {
                Stage(emu: emu)
                ScrollView {
                    VStack(spacing: 16) {
                        MPKPanel(mpk: mpk, emu: emu)
                        LibraryPanel(emu: emu)
                    }
                }
                .frame(width: 430)
                .scrollIndicators(.never)
            }
        }
        .padding(18)
        .background(LinearGradient(colors: [Color(red: 0.1, green: 0.105, blue: 0.12), Ink.body], startPoint: .top, endPoint: .bottom))
        .preferredColorScheme(.dark)
    }
}

struct TopBar: View {
    @ObservedObject var emu: Emulator
    var body: some View {
        HStack(spacing: 18) {
            HStack(alignment: .firstTextBaseline, spacing: 14) {
                Text("EMUWAVE").font(.system(size: 22, weight: .heavy).width(.expanded)).tracking(6).foregroundStyle(Ink.silk)
                Text("FM-1 SOUND STATION").silk(9.5, Ink.dim)
            }
            Spacer()
            labeled("CLOCK") {
                Picker("", selection: $emu.mhz) { ForEach([120, 160, 200, 240, 320], id: \.self) { Text("\($0) MHz").tag($0) } }
                    .labelsHidden().frame(width: 100)
            }
            .help("The emulated CPU clock. The real FM-1 runs at 240 MHz.")
            labeled("LATENCY") {
                Picker("", selection: $emu.latency) {
                    Text("Low").tag(512); Text("Normal").tag(1024); Text("Safe").tag(2048)
                }.labelsHidden().frame(width: 92)
            }
            .help("How far the emulator runs ahead of the speakers: Low ≈ 12 ms, Normal ≈ 23 ms, Safe ≈ 46 ms.")
            labeled("PANEL") {
                Picker("", selection: $emu.theme) { ForEach(emu.themes.indices, id: \.self) { Text(emu.themes[$0]).tag($0) } }
                    .labelsHidden().frame(width: 170)
            }
            VStack(alignment: .leading, spacing: 5) {
                Text("LOAD").silk(9.5)
                HStack(spacing: 8) {
                    GeometryReader { g in
                        ZStack(alignment: .leading) {
                            Capsule().fill(Ink.edge)
                            Capsule().fill(emu.load > 0.85 ? Ink.red : Ink.blue)
                                .frame(width: g.size.width * min(1, emu.load))
                                .shadow(color: Ink.blue.opacity(0.6), radius: 4)
                        }
                    }.frame(width: 90, height: 8)
                    Text("\(Int(emu.load * 100))%").font(.system(size: 11).monospaced()).foregroundStyle(Ink.dim).frame(width: 40, alignment: .leading)
                }
            }
            .help("The share of real time the emulator spends emulating. \(String(format: "%.1f", emu.speed))× faster than the real chip.")
        }
    }

    func labeled<C: View>(_ t: String, @ViewBuilder _ c: () -> C) -> some View {
        VStack(alignment: .leading, spacing: 4) { Text(t).silk(9.5); c() }
    }
}

struct Stage: View {
    @ObservedObject var emu: Emulator
    @State private var confirmReset = false

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            HStack(alignment: .bottom) {
                VStack(alignment: .leading, spacing: 3) {
                    Text("NOW LOADED").silk(9.5, Ink.dim)
                    Text(emu.current.title.uppercased()).font(.system(size: 26, weight: .heavy).width(.expanded)).tracking(2.5).foregroundStyle(Ink.silk)
                    if let by = emu.current.by { Text("by \(by)" + (emu.current.version.map { " · \($0)" } ?? "")).font(.system(size: 12)).foregroundStyle(Ink.dim) }
                }
                Spacer()
                Button("◀") { emu.step(-1) }.buttonStyle(Rubber(size: 10)).help("Previous instrument")
                Button("▶") { emu.step(1) }.buttonStyle(Rubber(size: 10)).help("Next instrument")
                Button("RESET SAVES") { confirmReset = true }.buttonStyle(Rubber(size: 10))
                    .help("Erase what this synth saved and boot it fresh")
                Button("PANIC") { emu.panic() }.buttonStyle(Rubber(color: Ink.red, size: 10)).help("All notes off")
            }
            PanelView(emu: emu)
                .aspectRatio(CGFloat(Emulator.width) / CGFloat(Emulator.height), contentMode: .fit)
                .clipShape(RoundedRectangle(cornerRadius: 18))
                .overlay(RoundedRectangle(cornerRadius: 18).stroke(Ink.edge, lineWidth: 1))
                .shadow(color: .black.opacity(0.6), radius: 18, y: 12)
            Text(emu.status).font(.system(size: 11.5).monospaced()).foregroundStyle(Ink.dim).lineLimit(1)
            Text("Keys: **A W S E D F T G Y H U J K O L P** play · **Z X** octave · **Space** PLAY · **1–0** FX…SEQ · **arrows , .** encoders · drag or scroll the knobs. In fm1-dock, **hold HOME** for the synth picker and OPTIONS (effects, EQ).")
                .font(.system(size: 12)).foregroundStyle(Ink.dim)
            About(emu: emu)
            Spacer(minLength: 0)
        }
        .plate(16)
        .confirmationDialog("Erase what \(emu.current.title) saved and boot it fresh?", isPresented: $confirmReset) {
            Button("Erase and reboot", role: .destructive) { emu.resetSaves() }
        }
    }
}

struct About: View {
    @ObservedObject var emu: Emulator
    var body: some View {
        let c = emu.current
        HStack(alignment: .top, spacing: 16) {
            Shot(inst: c, library: emu.library).frame(width: 112, height: 112)
            VStack(alignment: .leading, spacing: 7) {
                Text(c.description).font(.system(size: 13)).foregroundStyle(Ink.silk).fixedSize(horizontal: false, vertical: true)
                if let v = c.voices, !v.isEmpty { meta("Voices", v) }
                if let s = c.save, !s.isEmpty { meta("Saving", s) }
                if c.id != "stock" { meta("Also inside", "CS-1, Scintilla, OberVave, SINE · Effects: \(emu.library.effects.joined(separator: ", ")) (HOME → OPTIONS → EFFECT)") }
                if let ch = c.midiChannel { meta("MIDI", "listens on channel \(ch): your keys are moved there automatically (KEYS CH: Auto).") }
                if let o = c.original, !o.isEmpty, let u = URL(string: o) {
                    HStack(spacing: 6) { Text("Original").font(.system(size: 12, weight: .semibold)); Link(o, destination: u).font(.system(size: 12)); Text(c.license ?? "").font(.system(size: 12)).foregroundStyle(Ink.dim) }
                }
            }
        }
        .padding(14)
        .frame(maxWidth: .infinity, alignment: .leading)
        .background(Ink.edge, in: RoundedRectangle(cornerRadius: 12))
    }

    func meta(_ k: String, _ v: String) -> some View {
        (Text(k + "  ").font(.system(size: 12, weight: .semibold)).foregroundColor(Ink.silk) + Text(v).font(.system(size: 12)).foregroundColor(Ink.dim))
            .fixedSize(horizontal: false, vertical: true)
    }
}

struct Shot: View {
    let inst: Instrument
    let library: Library
    var body: some View {
        Group {
            if let img = library.image(inst) {
                Image(nsImage: img).resizable().interpolation(.none).aspectRatio(1, contentMode: .fit)
            } else {
                ZStack {
                    LinearGradient(colors: [Color(red: 0.05, green: 0.06, blue: 0.1), .black], startPoint: .topLeading, endPoint: .bottomTrailing)
                    Text(inst.id == "stock" ? "FM-1" : inst.title).backlit(Ink.blue, 18)
                }
            }
        }
        .clipShape(RoundedRectangle(cornerRadius: 6))
        .overlay(alignment: .top) { Rectangle().fill(Ink.hex(inst.accent)).frame(height: 3) }
    }
}

// ------------------------------------------------------------------------------------------------ the MPK

struct MPKPanel: View {
    @ObservedObject var mpk: MPK
    let emu: Emulator

    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            HStack(spacing: 10) {
                Text("MPK MINI").silk(12)
                LED(on: mpk.activity, color: Ink.blue)
                Text(mpk.mpkName.map { "\($0) connected" } ?? (mpk.sources.isEmpty ? "no MIDI input: plug in your MPK" : "\(mpk.sources.count) MIDI input(s), no MPK found"))
                    .font(.system(size: 12)).foregroundStyle(Ink.dim).lineLimit(1)
            }
            Grid(horizontalSpacing: 10, verticalSpacing: 8) {
                GridRow {
                    field("INPUT") {
                        Picker("", selection: $mpk.input) {
                            Text("All inputs").tag("")
                            ForEach(mpk.sources, id: \.self) { Text($0).tag($0) }
                        }.labelsHidden()
                    }
                    field("KEYS TO") { Picker("", selection: $mpk.keysMode) { ForEach(KeysMode.allCases) { Text($0.rawValue).tag($0) } }.labelsHidden() }
                }
                GridRow {
                    field("KEYS CH") {
                        Picker("", selection: $mpk.keysChannel) { Text("Auto").tag(0); ForEach(1...16, id: \.self) { Text("\($0)").tag($0) } }.labelsHidden()
                    }
                    field("KNOBS") { Picker("", selection: $mpk.knobMode) { ForEach(KnobMode.allCases) { Text($0.rawValue).tag($0) } }.labelsHidden() }
                }
            }
            VStack(spacing: 12) {
                LazyVGrid(columns: Array(repeating: GridItem(.flexible(), spacing: 6), count: 4), spacing: 10) {
                    ForEach(0..<8, id: \.self) { i in knob(i) }
                }
                HStack(spacing: 6) {
                    Button("BANK A") { mpk.bank = 0 }.buttonStyle(Rubber(size: 9, lit: mpk.bank == 0))
                    Button("BANK B") { mpk.bank = 1 }.buttonStyle(Rubber(size: 9, lit: mpk.bank == 1))
                    Spacer()
                }
                LazyVGrid(columns: Array(repeating: GridItem(.flexible(), spacing: 8), count: 4), spacing: 8) {
                    // the top row 5-8 over the bottom row 1-4, as on the MPK
                    ForEach([4, 5, 6, 7, 0, 1, 2, 3], id: \.self) { o in pad(mpk.bank * 8 + o) }
                }
            }
            .padding(12)
            .background(Color(red: 0.063, green: 0.067, blue: 0.078), in: RoundedRectangle(cornerRadius: 12))
            HStack {
                Text("Click a knob or pad, then move or hit it on your MPK to re-map it. Right-click to choose what it does.")
                    .font(.system(size: 11.5)).foregroundStyle(Ink.dim)
                Button("Defaults") { mpk.map = .factory }.buttonStyle(.link).font(.system(size: 11.5))
            }
        }
        .plate()
    }

    func field<C: View>(_ t: String, @ViewBuilder _ c: () -> C) -> some View {
        VStack(alignment: .leading, spacing: 4) { Text(t).silk(9.5); c() }.frame(maxWidth: .infinity, alignment: .leading)
    }

    func isLearning(_ pads: Bool, _ i: Int) -> Bool { mpk.learning.map { $0.pads == pads && $0.index == i } ?? false }

    func knob(_ i: Int) -> some View {
        let b = mpk.map.knobs[i]
        let angle = -135 + Double(mpk.knobValue[i]) / 127 * 270
        return VStack(spacing: 4) {
            ZStack {
                Circle().fill(RadialGradient(colors: [Color(white: 0.3), Color(white: 0.1)], center: .init(x: 0.35, y: 0.3), startRadius: 1, endRadius: 22))
                Capsule().fill(Ink.silk).frame(width: 2, height: 10).offset(y: -9).rotationEffect(.degrees(angle))
            }
            .frame(width: 34, height: 34)
            Text(b.to.rawValue).backlit(Ink.blue, 8.5).lineLimit(1).minimumScaleFactor(0.7)
            Text("K\(i + 1) · \(b.source)").font(.system(size: 8.5)).foregroundStyle(Ink.dim)
        }
        .padding(4)
        .overlay(RoundedRectangle(cornerRadius: 8).stroke(isLearning(false, i) ? Ink.red : .clear, style: StrokeStyle(lineWidth: 2, dash: [4])))
        .contentShape(Rectangle())
        .onTapGesture { mpk.learn(pads: false, i) }
        .contextMenu { targets { mpk.assign(pads: false, i, $0) } }
        .help("Click, then move a knob on your MPK to learn it. Right-click to choose what it does.")
    }

    func pad(_ i: Int) -> some View {
        let b = mpk.map.pads[i]
        let lit = mpk.padLit.contains(i)
        return VStack(spacing: 3) {
            Text(b.to.rawValue).backlit(Ink.blue, 9).lineLimit(1).minimumScaleFactor(0.6)
            Text("\(i < 8 ? "A" : "B")\(i % 8 + 1) · \(b.source)").font(.system(size: 8.5)).foregroundStyle(Ink.dim)
        }
        .frame(maxWidth: .infinity, minHeight: 52)
        .background(LinearGradient(colors: lit ? [Color(red: 0.23, green: 0.29, blue: 0.6), Color(red: 0.16, green: 0.2, blue: 0.45)]
                                              : [Color(red: 0.17, green: 0.176, blue: 0.2), Color(red: 0.133, green: 0.137, blue: 0.157)],
                                   startPoint: .top, endPoint: .bottom), in: RoundedRectangle(cornerRadius: 8))
        .shadow(color: lit ? Ink.blue.opacity(0.6) : .black, radius: lit ? 8 : 0, y: lit ? 0 : 2)
        .overlay(RoundedRectangle(cornerRadius: 8).stroke(isLearning(true, i) ? Ink.red : .black, style: StrokeStyle(lineWidth: isLearning(true, i) ? 2 : 1, dash: isLearning(true, i) ? [4] : [])))
        .contentShape(Rectangle())
        .onTapGesture { mpk.learn(pads: true, i) }
        .contextMenu { targets { mpk.assign(pads: true, i, $0) } }
    }

    @ViewBuilder func targets(_ set: @escaping (Target) -> Void) -> some View {
        ForEach(Target.allCases) { t in Button(t.rawValue) { set(t) } }
    }
}

// ------------------------------------------------------------------------------------------------ the library

struct LibraryPanel: View {
    @ObservedObject var emu: Emulator
    @State private var query = ""
    @State private var kind = "all"
    let kinds = ["all", "stock", "analog", "digital", "keys", "ambient", "utility"]

    var shown: [Instrument] {
        emu.library.instruments.filter { i in
            (kind == "all" || i.kind == kind) &&
            (query.isEmpty || "\(i.title) \(i.by ?? "") \(i.description) \((i.tags ?? []).joined(separator: " "))".localizedCaseInsensitiveContains(query))
        }
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            HStack {
                Text("SOUND LIBRARY").silk(12)
                Spacer()
                Text("\(emu.library.instruments.count) instruments").font(.system(size: 12)).foregroundStyle(Ink.dim)
            }
            TextField("Search synths…", text: $query).textFieldStyle(.roundedBorder)
            FlowChips(kinds: kinds, kind: $kind)
            LazyVGrid(columns: [GridItem(.adaptive(minimum: 120), spacing: 10)], spacing: 10) {
                ForEach(shown) { inst in card(inst) }
            }
            Text("Every synth runs on fm1-dock 1.1.2 (CS-1, Scintilla, OberVave and SINE built in) with the chosen add-on and all eight effects installed. What a synth SAVEs is kept on this Mac, per synth.")
                .font(.system(size: 11.5)).foregroundStyle(Ink.dim)
        }
        .plate()
    }

    func card(_ inst: Instrument) -> some View {
        let on = inst == emu.current
        return Button { emu.select(inst) } label: {
            VStack(alignment: .leading, spacing: 6) {
                Shot(inst: inst, library: emu.library).aspectRatio(1, contentMode: .fit)
                    .overlay(alignment: .topLeading) {
                        Text(inst.kind.uppercased()).font(.system(size: 8, weight: .semibold)).tracking(1)
                            .padding(.horizontal, 5).padding(.vertical, 2).background(.black.opacity(0.7), in: RoundedRectangle(cornerRadius: 4))
                            .foregroundStyle(Ink.silk).padding(6)
                    }
                Text(inst.title).font(.system(size: 11, weight: .bold).width(.expanded)).foregroundStyle(Ink.silk).lineLimit(1)
                Text(inst.by ?? "").font(.system(size: 10.5)).foregroundStyle(Ink.dim).lineLimit(1)
            }
            .padding(8)
            .background(Ink.edge, in: RoundedRectangle(cornerRadius: 10))
            .overlay(RoundedRectangle(cornerRadius: 10).stroke(on ? Ink.blue : Color(white: 0.14), lineWidth: on ? 1.5 : 1))
            .shadow(color: on ? Ink.blue.opacity(0.35) : .clear, radius: 10)
        }
        .buttonStyle(.plain)
        .help(inst.description)
    }
}

struct FlowChips: View {
    let kinds: [String]
    @Binding var kind: String
    var body: some View {
        HStack(spacing: 6) {
            ForEach(kinds, id: \.self) { k in
                Button { kind = k } label: {
                    Text(k.uppercased()).font(.system(size: 9, weight: .semibold).width(.expanded)).tracking(1)
                        .foregroundStyle(k == kind ? Ink.blue : Ink.dim)
                        .shadow(color: k == kind ? Ink.blue.opacity(0.6) : .clear, radius: 4)
                        .padding(.horizontal, 8).padding(.vertical, 5)
                        .background(Ink.rubber, in: Capsule())
                        .overlay(Capsule().stroke(k == kind ? Color(red: 0.17, green: 0.2, blue: 0.4) : Ink.edge))
                }.buttonStyle(.plain)
            }
        }
    }
}
