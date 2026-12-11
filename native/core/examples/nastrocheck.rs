//! NASTRO's check: records a take into the loop, closes it, lets it play and wear, freezes, reverses, erases;
//! writes OUT/nastro.wav and the screen at each step.
//!   cargo run --release --example nastrocheck -- ../../app firmware/fm1-dock-1.1.2.fwsc carts/nastro.flash OUT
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
fn midi(b: &[u8]) { unsafe { ew_midi(b.as_ptr(), b.len()) } }
fn tap(id: u32) { ew_key(id, true); std::thread::sleep(Duration::from_millis(160)); ew_key(id, false); }

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let root = std::path::Path::new(&a[1]);
    let out = std::path::Path::new(&a[4]);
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
    let rep = |rig: &mut Rig, what: &str| {
        let (peak, rms) = rig.take();
        let (st, _) = stats();
        println!("{what:10}: peak {peak:.3} rms {rms:.4} | load {:.0}% starved {} halted {}", st.load * 100.0, st.starved, st.halted);
    };
    for i in 0..8 { rig.run(0.8); shot(&format!("a_boot{i}")); }
    rig.run(3.0); rep(&mut rig, "intro");
    shot("b_blank");
    tap(13);                                    // REC: the first take
    rig.run(0.2);
    let line = [(57u8, 0.5f32), (60, 0.5), (64, 0.5), (65, 0.25), (64, 0.25), (60, 0.5), (52, 0.5)];
    for (i, &(n, d)) in line.iter().enumerate() {
        midi(&[0x90, n, 100]);
        if i == 0 { midi(&[0x90, 45, 90]); }
        rig.run(d * 0.85);
        midi(&[0x80, n, 0]);
        rig.run(d * 0.15);
        if i == 3 { shot("c_rec"); }
    }
    midi(&[0x80, 45, 0]);
    rig.run(0.3);
    tap(13);                                    // REC again: the loop closes
    rep(&mut rig, "take");
    rig.run(1.5); shot("d_loop");
    rig.run(2.5); rep(&mut rig, "loop");
    for _ in 0..40 { ew_enc(1, 2); }            // ALGORITHM: WEAR up
    rig.run(8.0); shot("e_worn"); rep(&mut rig, "worn");
    tap(10); rig.run(2.0); shot("f_frozen"); rep(&mut rig, "frozen");
    tap(11); rig.run(3.0); shot("g_reverse"); rep(&mut rig, "reverse");
    tap(12); rig.run(1.5); shot("h_stop"); rep(&mut rig, "stopped");
    tap(5); rig.run(0.3); tap(5); rig.run(0.8); shot("i_erased"); rep(&mut rig, "erased");
    let mut msg = [0u8; 256];
    let n = unsafe { ew_halt_message(msg.as_mut_ptr() as *mut _, 256) };
    if n > 0 { println!("halt: {}", String::from_utf8_lossy(&msg[..n])); }
    let data: Vec<u8> = rig.wav.iter().flat_map(|s| s.to_le_bytes()).collect();
    let mut f = std::fs::File::create(out.join("nastro.wav")).unwrap();
    let hdr = |f: &mut std::fs::File| -> std::io::Result<()> {
        f.write_all(b"RIFF")?; f.write_all(&(36 + data.len() as u32).to_le_bytes())?; f.write_all(b"WAVEfmt ")?;
        f.write_all(&16u32.to_le_bytes())?; f.write_all(&1u16.to_le_bytes())?; f.write_all(&2u16.to_le_bytes())?;
        f.write_all(&44100u32.to_le_bytes())?; f.write_all(&(44100u32 * 4).to_le_bytes())?; f.write_all(&4u16.to_le_bytes())?;
        f.write_all(&16u16.to_le_bytes())?; f.write_all(b"data")?; f.write_all(&(data.len() as u32).to_le_bytes())?;
        f.write_all(&data)
    };
    hdr(&mut f).unwrap();
}
