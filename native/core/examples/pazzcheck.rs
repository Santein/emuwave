//! PAZZIATE PAZZIA's check: boots its cart, records the intro, then plays every sound the way it is meant to be
//! played (a key under middle C starts the band in that key, a tune in the right hand, PAZZIATA, then FINALE), and
//! writes what it heard (OUT/pazz.wav), the screen at moments (OUT/*.rgb565, 240 x 240) and each sound's level.
//!   cargo run --release --example pazzcheck -- ../../app firmware/fm1-dock-1.1.2.fwsc carts/pazziate.flash OUT [N]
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
    let count: usize = a.get(5).map_or(14, |c| c.parse().unwrap());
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
    // the boot, then the intro (it starts when the module comes up): a frame now and then
    let t0 = Instant::now();
    let mut k = 0;
    while t0.elapsed().as_secs_f32() < 17.0 {
        rig.run(0.5);
        let (st, _) = stats();
        if st.ms > 0 { shot(&format!("intro_{k:02}")); k += 1; }
    }
    let (pk, rms) = rig.take();
    println!("intro: peak {pk:.3} rms {rms:.4}");
    // every scene: A under middle C starts the band, a tune over it, PAZZIATA (SEL), then FINALE (REC)
    let tune = [72u8, 76, 81, 80, 81, 83, 81, 76, 74, 77, 81, 77, 76, 74, 72, 71, 69];
    for p in 0..count {
        if p > 0 { ew_enc(6, 1); }
        rig.run(0.6);
        rig.take();
        midi(&[0x90, 57, 100]);
        rig.run(0.1);
        midi(&[0x80, 57, 0]);
        rig.run(1.0);
        for &n in &tune {
            midi(&[0x90, n, 105]);
            rig.run(0.2);
            midi(&[0x80, n, 0]);
            rig.run(0.02);
        }
        shot(&format!("sound_{p:02}"));
        midi(&[0x90, 81, 110]);
        rig.run(1.2);
        midi(&[0x80, 81, 0]);
        tap(3);
        rig.run(0.5);
        shot(&format!("sound_{p:02}_pazz"));
        rig.run(1.0);
        tap(13);
        rig.run(4.5);
        shot(&format!("sound_{p:02}_fine"));
        let (peak, rms) = rig.take();
        let (st, _) = stats();
        println!("sound {p:2}: peak {peak:.3} rms {rms:.4} | starved {} halted {}", st.starved, st.halted);
    }
    let mut msg = [0u8; 256];
    let n = unsafe { ew_halt_message(msg.as_mut_ptr() as *mut _, 256) };
    if n > 0 { println!("halt: {}", String::from_utf8_lossy(&msg[..n])); }
    let data: Vec<u8> = rig.wav.iter().flat_map(|s| s.to_le_bytes()).collect();
    let mut f = std::fs::File::create(out.join("pazz.wav")).unwrap();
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
