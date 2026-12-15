//! A DAMN FINE CUP OF SYNTHS's check: boots its cart, records the intro, then plays every sound: a chord held with the
//! band running, a tune over it, the room's event (SCL), and writes what it heard (OUT/damn.wav), the screen at
//! moments (OUT/*.rgb565, 240 x 240) and each sound's level.
//!   cargo run --release --example damncheck -- ../../app firmware/fm1-dock-1.1.2.fwsc carts/damnfine.flash OUT [N]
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
                self.peak = self.peak.max(a.abs()).max(b.abs());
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
fn midi(b: &[u8]) { unsafe { ew_midi(b.as_ptr(), b.len()) } }
fn tap(id: u32) { ew_key(id, true); std::thread::sleep(Duration::from_millis(150)); ew_key(id, false); }

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let root = std::path::Path::new(&a[1]);
    let out = std::path::Path::new(&a[4]);
    let count: usize = a.get(5).map_or(12, |c| c.parse().unwrap());
    let intro: f32 = a.get(6).map_or(19.0, |c| c.parse().unwrap());
    std::fs::create_dir_all(out).unwrap();
    let pkg = std::fs::read(root.join(&a[2])).unwrap();
    let sec = std::fs::read(root.join(&a[3])).unwrap();
    let script = std::fs::read_to_string(root.join(a[3].replace(".flash", ".txt"))).unwrap();
    let (t, h) = script.trim().split_once(":m").unwrap();
    let bytes: Vec<u8> = (0..h.len()).step_by(2).map(|i| u8::from_str_radix(&h[i..i + 2], 16).unwrap()).collect();
    ew_start(1024);
    unsafe { ew_boot(pkg.as_ptr(), pkg.len(), sec.as_ptr(), sec.len(), 240, t.parse().unwrap(), bytes.as_ptr(), bytes.len()) };
    let mut rig = Rig { l: vec![0.0; 512], r: vec![0.0; 512], wav: vec![], peak: 0.0, sum: 0.0, n: 0 };
    let shot = |name: &str| {
        let (_, lcd) = stats();
        let mut f = std::fs::File::create(out.join(format!("{name}.rgb565"))).unwrap();
        for p in lcd { f.write_all(&p.to_le_bytes()).unwrap(); }
    };
    let t0 = Instant::now();
    let mut k = 0;
    while t0.elapsed().as_secs_f32() < intro {
        rig.run(0.5);
        let (st, _) = stats();
        if st.ms > 0 { shot(&format!("intro_{k:02}")); k += 1; }
    }
    let (pk, rms) = rig.take();
    println!("intro: peak {pk:.3} rms {rms:.4}");
    // every sound: D minor held (D3 F3 A3 C4) with the band (PLAY), a tune over it, then SCL, the room's event
    let chord = [50u8, 53, 57, 60];
    let tune = [74u8, 77, 76, 72, 74, 69, 72, 70, 69];
    for p in 0..count {
        if p > 0 { ew_enc(6, 1); }
        rig.run(0.6);
        rig.take();
        tap(12);
        for &n in &chord { midi(&[0x90, n, 96]); }
        rig.run(2.5);
        shot(&format!("sound_{p:02}"));
        for &n in &tune {
            midi(&[0x90, n, 100]);
            rig.run(0.42);
            midi(&[0x80, n, 0]);
            rig.run(0.05);
        }
        let (peak, rms) = rig.take();
        tap(3);
        rig.run(1.2);
        shot(&format!("sound_{p:02}_sp"));
        rig.run(3.5);
        for &n in &chord { midi(&[0x80, n, 0]); }
        tap(12);
        rig.run(1.5);
        let (pk2, rms2) = rig.take();
        let (st, _) = stats();
        println!("sound {p:2}: peak {peak:.3} rms {rms:.4} | event peak {pk2:.3} rms {rms2:.4} | starved {} halted {}", st.starved, st.halted);
    }
    let mut msg = [0u8; 256];
    let n = unsafe { ew_halt_message(msg.as_mut_ptr() as *mut _, 256) };
    if n > 0 { println!("halt: {}", String::from_utf8_lossy(&msg[..n])); }
    let data: Vec<u8> = rig.wav.iter().flat_map(|s| s.to_le_bytes()).collect();
    let mut f = std::fs::File::create(out.join("damn.wav")).unwrap();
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
