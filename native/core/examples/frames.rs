//! Boots a cart and records its screen and sound from the start: OUT/frame_NNNN.rgb565 (240 x 240) every STEP ms
//! for SECS seconds, and OUT/sound.wav.
//!   cargo run --release --example frames -- ../../app firmware/fm1-dock-1.1.2.fwsc carts/robotique.flash OUT [SECS] [STEP]
use emuwave_core::*;
use std::io::Write;
use std::time::{Duration, Instant};

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let root = std::path::Path::new(&a[1]);
    let out = std::path::Path::new(&a[4]);
    let secs: f32 = a.get(5).map_or(8.0, |c| c.parse().unwrap());
    let step: u64 = a.get(6).map_or(100, |c| c.parse().unwrap());
    std::fs::create_dir_all(out).unwrap();
    let pkg = std::fs::read(root.join(&a[2])).unwrap();
    let sec = std::fs::read(root.join(&a[3])).unwrap();
    let script = std::fs::read_to_string(root.join(a[3].replace(".flash", ".txt"))).unwrap();
    let (t, h) = script.trim().split_once(":m").unwrap();
    let bytes: Vec<u8> = (0..h.len()).step_by(2).map(|i| u8::from_str_radix(&h[i..i + 2], 16).unwrap()).collect();
    ew_start(1024);
    unsafe { ew_boot(pkg.as_ptr(), pkg.len(), sec.as_ptr(), sec.len(), 240, t.parse().unwrap(), bytes.as_ptr(), bytes.len()) };
    let (mut l, mut r) = (vec![0f32; 512], vec![0f32; 512]);
    let mut wav: Vec<i16> = vec![];
    let mut st = EwStats { booted: false, halted: false, ms: 0, speed: 0.0, load: 0.0, starved: 0, boots: 0, lcd_rev: 0 };
    let mut lcd = vec![0u16; 57600];
    let (mut n, mut next) = (0u32, 0u64);
    let end = Instant::now() + Duration::from_secs_f32(secs);
    while Instant::now() < end {
        unsafe { ew_pull(l.as_mut_ptr(), r.as_mut_ptr(), 512) };
        for i in 0..512 {
            wav.push((l[i].clamp(-1.0, 1.0) * 32767.0) as i16);
            wav.push((r[i].clamp(-1.0, 1.0) * 32767.0) as i16);
        }
        unsafe { ew_view(lcd.as_mut_ptr(), std::ptr::null_mut(), &mut st) };
        if st.ms >= next {
            let mut f = std::fs::File::create(out.join(format!("frame_{:05}.rgb565", st.ms))).unwrap();
            for p in &lcd { f.write_all(&p.to_le_bytes()).unwrap(); }
            n += 1;
            next = st.ms + step;
        }
        std::thread::sleep(Duration::from_micros(11600));
    }
    let data: Vec<u8> = wav.iter().flat_map(|s| s.to_le_bytes()).collect();
    let mut f = std::fs::File::create(out.join("sound.wav")).unwrap();
    f.write_all(b"RIFF").unwrap(); f.write_all(&(36 + data.len() as u32).to_le_bytes()).unwrap(); f.write_all(b"WAVEfmt ").unwrap();
    for v in [16u32] { f.write_all(&v.to_le_bytes()).unwrap(); }
    for v in [1u16, 2] { f.write_all(&v.to_le_bytes()).unwrap(); }
    for v in [44100u32, 44100 * 4] { f.write_all(&v.to_le_bytes()).unwrap(); }
    for v in [4u16, 16] { f.write_all(&v.to_le_bytes()).unwrap(); }
    f.write_all(b"data").unwrap(); f.write_all(&(data.len() as u32).to_le_bytes()).unwrap(); f.write_all(&data).unwrap();
    println!("{n} frames, emu {} ms, load {:.0}%, halted {}", st.ms, st.load * 100.0, st.halted);
}
