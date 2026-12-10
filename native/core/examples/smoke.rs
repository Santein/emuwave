//! Boots a cart through the C API, pulls audio as a device would, plays a chord and reports.
//!   cargo run --release --example smoke -- ../../app firmware/fm1-dock-1.1.2.fwsc carts/cs1.flash 1
use emuwave_core::*;
use std::time::{Duration, Instant};

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let root = std::path::Path::new(&a[1]);
    let pkg = std::fs::read(root.join(&a[2])).unwrap();
    let sec = if a[3] == "-" { vec![] } else { std::fs::read(root.join(&a[3])).unwrap() };
    let ch: u8 = a.get(4).map_or(1, |c| c.parse().unwrap());
    let script = std::fs::read_to_string(root.join(a[3].replace(".flash", ".txt"))).ok();
    let (ms, bytes) = script.as_deref().map_or((0, vec![]), |s| {
        let (t, h) = s.trim().split_once(":m").unwrap();
        (t.parse().unwrap(), (0..h.len()).step_by(2).map(|i| u8::from_str_radix(&h[i..i + 2], 16).unwrap()).collect())
    });
    ew_start(1024);
    unsafe { ew_boot(pkg.as_ptr(), pkg.len(), sec.as_ptr(), sec.len(), 240, ms, bytes.as_ptr(), bytes.len()) };
    let (mut l, mut r) = (vec![0f32; 512], vec![0f32; 512]);
    let t0 = Instant::now();
    let mut rms = |secs: f32, l: &mut Vec<f32>, r: &mut Vec<f32>| {
        let (mut s, mut n) = (0f64, 0usize);
        let end = Instant::now() + Duration::from_secs_f32(secs);
        while Instant::now() < end {
            unsafe { ew_pull(l.as_mut_ptr(), r.as_mut_ptr(), 512) };
            for x in l.iter() { s += (*x as f64).powi(2); n += 1; }
            std::thread::sleep(Duration::from_micros(11600));
        }
        (s / n as f64).sqrt()
    };
    let quiet = rms(4.0, &mut l, &mut r);
    let on = [0x90 | (ch - 1), 60, 110, 0x90 | (ch - 1), 64, 110, 0x90 | (ch - 1), 67, 110];
    unsafe { ew_midi(on.as_ptr(), on.len()) };
    let playing = rms(1.5, &mut l, &mut r);
    let mut st = EwStats { booted: false, halted: false, ms: 0, speed: 0.0, load: 0.0, starved: 0, boots: 0, lcd_rev: 0 };
    let mut lcd = vec![0u16; 57600];
    unsafe { ew_view(lcd.as_mut_ptr(), std::ptr::null_mut(), &mut st) };
    let lit = lcd.iter().filter(|&&p| p != 0).count();
    println!("{}: quiet {:.4} chord {:.4} | booted {} halted {} emu {} ms in {:.1}s speed {:.1}x load {:.0}% starved {} lcd px {}",
        a[3], quiet, playing, st.booted, st.halted, st.ms, t0.elapsed().as_secs_f32(), st.speed, st.load * 100.0, st.starved, lit);
}
