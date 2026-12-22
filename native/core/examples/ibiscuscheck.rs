//! IBISCUS' check: boots its cart, plays a chord as on the Orchid (a button, a key, two extensions, the voicing dial),
//! records a loop in KEY mode over a beat and listens to it play alone, then a chord on each sound. Writes what it heard
//! (OUT/ibiscus.wav) and the screen at moments (OUT/*.rgb565).
//!   cargo run --release --example ibiscuscheck -- ../../app firmware/fm1-dock-1.1.2.fwsc carts/ibiscus.flash OUT [N sounds, 12; all 24 take 90 s] [PART]
//! PART: pads, loop or sounds alone (each in its own OUT, they can run side by side); without it, all of them.
use emuwave_core::*;
use std::io::Write;
use std::time::{Duration, Instant};

struct Rig { l: Vec<f32>, r: Vec<f32>, wav: Vec<i16>, peak: f32, sum: f64, n: usize }
impl Rig {
    fn run(&mut self, secs: f32) {
        let end = Instant::now() + Duration::from_secs_f32(secs);
        while Instant::now() < end {
            unsafe { ew_pull(self.l.as_mut_ptr(), self.r.as_mut_ptr(), 512) };
            for i in 0..512 {
                let (a, b) = (self.l[i], self.r[i]);
                self.wav.push((a.clamp(-1.0, 1.0) * 32767.0) as i16);
                self.wav.push((b.clamp(-1.0, 1.0) * 32767.0) as i16);
                self.peak = self.peak.max(a.abs());
                self.sum += (a as f64).powi(2);
                self.n += 1;
            }
            std::thread::sleep(Duration::from_micros(11600));
        }
    }
    fn take(&mut self) -> (f32, f64) {
        let o = (self.peak, if self.n > 0 { (self.sum / self.n as f64).sqrt() } else { 0.0 });
        self.peak = 0.0; self.sum = 0.0; self.n = 0;
        o
    }
}
fn stats() -> (EwStats, Vec<u16>) {
    let mut st = EwStats { booted: false, halted: false, ms: 0, speed: 0.0, load: 0.0, starved: 0, boots: 0, lcd_rev: 0 };
    let mut lcd = vec![0u16; 57600];
    unsafe { ew_view(lcd.as_mut_ptr(), std::ptr::null_mut(), &mut st) };
    (st, lcd)
}
fn tap(id: u32) { ew_key(id, true); std::thread::sleep(Duration::from_millis(90)); ew_key(id, false); }

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let root = std::path::Path::new(&a[1]);
    let out = std::path::Path::new(&a[4]);
    let count: usize = a.get(5).map_or(12, |c| c.parse().unwrap());
    let part = a.get(6).cloned().unwrap_or_default();
    let on = |p: &str| part.is_empty() || part == p;
    std::fs::create_dir_all(out).unwrap();
    let pkg = std::fs::read(root.join(&a[2])).unwrap();
    let sec = std::fs::read(root.join(&a[3])).unwrap();
    let script = std::fs::read_to_string(root.join(a[3].replace(".flash", ".txt"))).unwrap();
    let (t, h) = script.trim().split_once(":m").unwrap();
    let bytes: Vec<u8> = (0..h.len()).step_by(2).map(|i| u8::from_str_radix(&h[i..i + 2], 16).unwrap()).collect();
    ew_start(1024);
    unsafe { ew_boot(pkg.as_ptr(), pkg.len(), sec.as_ptr(), sec.len(), 240, t.parse().unwrap(), bytes.as_ptr(), bytes.len()) };
    let mut rig = Rig { l: vec![0.0; 512], r: vec![0.0; 512], wav: vec![], peak: 0.0, sum: 0.0, n: 0 };
    rig.run(4.0);
    rig.wav.clear();
    let shot = |name: &str| {
        let (_, lcd) = stats();
        let mut f = std::fs::File::create(out.join(format!("{name}.rgb565"))).unwrap();
        for p in lcd { f.write_all(&p.to_le_bytes()).unwrap(); }
    };
    shot("boot");
    let (dim_min_maj_sus, ext) = ([4u32, 5, 6, 7], [10u32, 11, 12, 13]);   // ENV LFO EDIT GLO / ARP SEQ PLAY REC
    if on("pads") {
    rig.take(); ew_key(18, true); rig.run(0.6); ew_key(18, false); rig.run(0.2);
    println!("MAJ's pad alone, from silence: peak {:.5}", rig.take().0);
    // the Orchid's way: MAJ held, a key, then maj7 and 9 added, then the voicing dial turned under the chord
    ew_key(dim_min_maj_sus[2], true); rig.run(0.2);
    ew_key(21, true); rig.run(0.8);
    ew_key(ext[2], true); rig.run(0.5); ew_key(ext[3], true); rig.run(0.6);
    shot("cmaj9");
    for _ in 0..12 { ew_enc(1, 1); rig.run(0.15); }
    shot("voiced");
    for _ in 0..12 { ew_enc(1, -1); rig.run(0.05); }
    for id in [21, dim_min_maj_sus[2], ext[2], ext[3]] { ew_key(id, false); }
    rig.run(0.6);
    // the left hand's pads (F3 G3 A3 B3: DIM MIN MAJ SUS, F# G# A#: m7 M7 9): alone silent, with a key a chord
    rig.take(); ew_key(18, true); rig.run(0.5);
    rig.take();
    ew_key(21, true); rig.run(0.5); ew_key(17, true); ew_key(19, true); rig.run(0.6);
    shot("pads"); println!("A + C + G# + A# (Cmaj9): peak {:.3}", rig.take().0);
    for id in [17u32, 19] { ew_key(id, false); }
    // the same type held by its button as well: letting the pad go must leave it
    ew_key(6, true); rig.run(0.2); ew_key(18, false); rig.run(0.4); shot("both");
    ew_key(21, false); ew_key(6, false); rig.run(1.0); shot("released");
    // PADS off (the last page's last knob), the low A is a note again; then back on
    for _ in 0..4 { tap(2); rig.run(0.2); }
    ew_enc(5, -2); rig.run(0.3); rig.take(); ew_key(18, true); rig.run(0.5); shot("padsoff");
    println!("PADS off, A: peak {:.3}", rig.take().0);
    ew_key(18, false); ew_enc(5, 2); rig.run(0.3); tap(2); rig.run(1.0);
    tap(3); rig.run(0.2);                          // SCL + MIN's pad + a key: a minor key
    ew_key(3, true); rig.run(0.15); ew_key(16, true); rig.run(0.15); ew_key(23, true); rig.run(0.15);
    for id in [23u32, 16, 3] { ew_key(id, false); rig.run(0.1); }
    rig.run(1.6); shot("dminor");
    ew_key(3, true); rig.run(0.15); ew_key(21, true); rig.run(0.15); ew_key(21, false); rig.run(0.1); ew_key(3, false); rig.run(0.2);
    tap(3); rig.run(0.3);
    }
    if on("loop") {
    // a loop: OCT-, a bar's count, two bars of KEY mode chords, then it plays alone
    tap(3); rig.run(0.2); tap(1); rig.run(0.3); tap(0);
    rig.run(5.0);
    ew_key(ext[1], true);
    for k in [21u32, 30, 26, 28] { ew_key(k, true); rig.run(1.1); ew_key(k, false); rig.run(0.1); }
    ew_key(ext[1], false);
    rig.run(3.0); rig.take(); rig.run(3.0);
    let (lp, lr) = rig.take();
    shot("loop");
    println!("the loop and the beat alone: peak {lp:.3} rms {lr:.4}");
    tap(8); rig.run(0.2); tap(1); rig.run(0.5);
    }
    for p in 0..if on("sounds") { count } else { 0 } {
        if p > 0 { ew_enc(6, 1); }
        rig.run(0.4);
        rig.take();
        ew_key(ext[1], true); rig.run(0.1);
        for k in [21u32, 26] { ew_key(k, true); rig.run(1.0); ew_key(k, false); rig.run(0.15); }
        ew_key(ext[1], false);
        rig.run(0.5);
        let (peak, rms) = rig.take();
        let (st, _) = stats();
        println!("sound {:2}: peak {peak:.3} rms {rms:.4} | load {:.0}% starved {} halted {}", p + 1, st.load * 100.0, st.starved, st.halted);
    }
    let mut msg = [0u8; 256];
    let n = unsafe { ew_halt_message(msg.as_mut_ptr() as *mut _, 256) };
    if n > 0 { println!("halt: {}", String::from_utf8_lossy(&msg[..n])); }
    // the WAV
    let data: Vec<u8> = rig.wav.iter().flat_map(|s| s.to_le_bytes()).collect();
    let mut f = std::fs::File::create(out.join("ibiscus.wav")).unwrap();
    let hdr = |f: &mut std::fs::File| -> std::io::Result<()> {
        f.write_all(b"RIFF")?; f.write_all(&(36 + data.len() as u32).to_le_bytes())?; f.write_all(b"WAVEfmt ")?;
        f.write_all(&16u32.to_le_bytes())?; f.write_all(&1u16.to_le_bytes())?; f.write_all(&2u16.to_le_bytes())?;
        f.write_all(&44100u32.to_le_bytes())?; f.write_all(&(44100u32 * 4).to_le_bytes())?; f.write_all(&4u16.to_le_bytes())?;
        f.write_all(&16u16.to_le_bytes())?; f.write_all(b"data")?; f.write_all(&(data.len() as u32).to_le_bytes())?;
        f.write_all(&data)
    };
    hdr(&mut f).unwrap();
    println!("wrote {} s of audio", rig.wav.len() / 2 / 44100);
}
