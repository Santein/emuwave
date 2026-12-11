//! fm1-dock's catalog checks on one cart: plays every sound loud (six notes at full velocity over the beat) and
//! counts clipped samples; SAVEs a changed sound; holds HOME into the picker, loads the next module and comes back;
//! then a power-off (a new boot from the flash it saved). Writes OUT/check.wav and the screen at each step.
//!   cargo run --release --example submitcheck -- ../../app firmware/fm1-dock-1.1.2.fwsc carts/robotique.flash OUT [N]
use emuwave_core::*;
use std::io::Write;
use std::time::{Duration, Instant};

struct Rig { l: Vec<f32>, r: Vec<f32>, wav: Vec<i16>, peak: f32, clip: usize }
impl Rig {
    fn run(&mut self, secs: f32) {
        let end = Instant::now() + Duration::from_secs_f32(secs);
        while Instant::now() < end {
            unsafe { ew_pull(self.l.as_mut_ptr(), self.r.as_mut_ptr(), 512) };
            for i in 0..512 {
                let (a, b) = (self.l[i], self.r[i]);
                self.wav.push((a.clamp(-1.0, 1.0) * 32767.0) as i16);
                self.wav.push((b.clamp(-1.0, 1.0) * 32767.0) as i16);
                let m = a.abs().max(b.abs());
                self.peak = self.peak.max(m);
                if m >= 0.999 { self.clip += 1; }
            }
            std::thread::sleep(Duration::from_micros(11600));
        }
    }
    fn take(&mut self) -> (f32, usize) {
        let o = (self.peak, self.clip);
        self.peak = 0.0; self.clip = 0;
        o
    }
}
fn stats() -> (EwStats, Vec<u16>) {
    let mut st = EwStats { booted: false, halted: false, ms: 0, speed: 0.0, load: 0.0, starved: 0, boots: 0, lcd_rev: 0 };
    let mut lcd = vec![0u16; 57600];
    unsafe { ew_view(lcd.as_mut_ptr(), std::ptr::null_mut(), &mut st) };
    (st, lcd)
}
fn midi(b: &[u8]) { unsafe { ew_midi(b.as_ptr(), b.len()) } }
// keys are held while the emulator runs: it only moves on while its audio is pulled
const HOME: u32 = 8;
const SAVE: u32 = 9;
const PLAY: u32 = 12;
const SELECT: u32 = 0;
const KNOB1: u32 = 2;
const PRESETS: u32 = 6;

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let root = std::path::Path::new(&a[1]);
    let out = std::path::PathBuf::from(&a[4]);
    let count: usize = a.get(5).map_or(12, |c| c.parse().unwrap());
    std::fs::create_dir_all(&out).unwrap();
    let pkg = std::fs::read(root.join(&a[2])).unwrap();
    let sec = std::fs::read(root.join(&a[3])).unwrap();
    let script = std::fs::read_to_string(root.join(a[3].replace(".flash", ".txt"))).unwrap();
    let (t, h) = script.trim().split_once(":m").unwrap();
    let bytes: Vec<u8> = (0..h.len()).step_by(2).map(|i| u8::from_str_radix(&h[i..i + 2], 16).unwrap()).collect();
    let boot = |sectors: &[u8]| unsafe {
        ew_boot(pkg.as_ptr(), pkg.len(), sectors.as_ptr(), sectors.len(), 240, t.parse().unwrap(), bytes.as_ptr(), bytes.len())
    };
    let shot = |name: &str| {
        let (_, lcd) = stats();
        let mut f = std::fs::File::create(out.join(format!("{name}.rgb565"))).unwrap();
        for p in lcd { f.write_all(&p.to_le_bytes()).unwrap(); }
    };
    let state = |what: &str| {
        let (st, _) = stats();
        println!("{what}: booted {} halted {} boots {} starved {}", st.booted, st.halted, st.boots, st.starved);
    };
    ew_start(1024);
    let mut rig = Rig { l: vec![0.0; 512], r: vec![0.0; 512], wav: vec![], peak: 0.0, clip: 0 };
    assert_eq!(boot(&sec), 0);
    rig.run(8.0);
    shot("01_boot");
    state("boot");

    // 1. loud: every sound, six notes at velocity 127, then the beat under them
    let notes = [36u8, 48, 55, 60, 64, 67];
    for p in 0..count {
        if p > 0 { ew_enc(PRESETS, 1); }
        rig.run(0.6);
        rig.take();
        for &n in &notes { midi(&[0x90, n, 127]); }
        rig.run(1.0);
        ew_key(PLAY, true); rig.run(0.2); ew_key(PLAY, false);
        rig.run(2.0);
        if p == 0 { shot("02_loud"); }
        for &n in &notes { midi(&[0x80, n, 0]); }
        ew_key(PLAY, true); rig.run(0.2); ew_key(PLAY, false);
        rig.run(1.0);
        let (peak, clip) = rig.take();
        println!("sound {p:2}: peak {peak:.3} clipped samples {clip}");
    }
    state("after the sounds");

    // 2. SAVE a changed sound
    ew_enc(PRESETS, 1);
    rig.run(0.5);
    ew_enc(KNOB1, 7);
    rig.run(0.5);
    let rev0 = ew_save_revision();
    ew_key(SAVE, true); rig.run(0.2); ew_key(SAVE, false);
    rig.run(1.5);
    shot("03_saved");
    let rev1 = ew_save_revision();
    println!("save revision {rev0} -> {rev1}");

    // 3. HOME: the picker, the next module, and back
    ew_key(HOME, true);
    rig.run(2.0);
    ew_key(HOME, false);
    rig.run(1.0);
    shot("04_picker");
    ew_enc(SELECT, 1);
    rig.run(0.5);
    shot("05_picker_next");
    ew_key(HOME, true); rig.run(0.2); ew_key(HOME, false);
    rig.run(4.0);
    shot("06_other");
    state("other module");
    ew_key(HOME, true);
    rig.run(2.0);
    ew_key(HOME, false);
    rig.run(1.0);
    ew_enc(SELECT, -1);
    rig.run(0.5);
    shot("07_picker_back");
    ew_key(HOME, true); rig.run(0.2); ew_key(HOME, false);
    rig.run(8.0);
    shot("08_back");
    state("back");
    for &n in &notes[2..] { midi(&[0x90, n, 110]); }
    rig.run(1.0);
    for &n in &notes[2..] { midi(&[0x80, n, 0]); }
    rig.run(0.5);
    println!("back, a chord: peak {:.3}", rig.take().0);

    // 4. power-off: boot again from what it saved
    rig.run(1.0);
    let n = unsafe { ew_save_copy(std::ptr::null_mut(), 0) };
    let mut saved = vec![0u8; n];
    unsafe { ew_save_copy(saved.as_mut_ptr(), n) };
    println!("saved flash: {n} bytes");
    if n > 0 {
        assert_eq!(boot(&saved), 0);
        rig.run(9.0);
        shot("09_reboot");
        state("after the power-off");
        for &n in &notes[2..] { midi(&[0x90, n, 110]); }
        rig.run(1.0);
        for &n in &notes[2..] { midi(&[0x80, n, 0]); }
        rig.run(0.5);
        println!("after the power-off, a chord: peak {:.3}", rig.take().0);
        // the USER slot past the factory sounds
        ew_enc(PRESETS, count as i32);
        rig.run(0.8);
        shot("10_user1");
    }
    let mut msg = [0u8; 256];
    let n = unsafe { ew_halt_message(msg.as_mut_ptr() as *mut _, 256) };
    if n > 0 { println!("halt: {}", String::from_utf8_lossy(&msg[..n])); }
    let data: Vec<u8> = rig.wav.iter().flat_map(|s| s.to_le_bytes()).collect();
    let mut f = std::fs::File::create(out.join("check.wav")).unwrap();
    f.write_all(b"RIFF").unwrap(); f.write_all(&(36 + data.len() as u32).to_le_bytes()).unwrap();
    f.write_all(b"WAVEfmt ").unwrap(); f.write_all(&16u32.to_le_bytes()).unwrap(); f.write_all(&1u16.to_le_bytes()).unwrap();
    f.write_all(&2u16.to_le_bytes()).unwrap(); f.write_all(&44100u32.to_le_bytes()).unwrap();
    f.write_all(&(44100u32 * 4).to_le_bytes()).unwrap(); f.write_all(&4u16.to_le_bytes()).unwrap();
    f.write_all(&16u16.to_le_bytes()).unwrap(); f.write_all(b"data").unwrap();
    f.write_all(&(data.len() as u32).to_le_bytes()).unwrap(); f.write_all(&data).unwrap();
}
