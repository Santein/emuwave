//! Records a demo take of one cart for the showcase video: boots it, lets its opening run, then plays a short phrase
//! (chords over the beat), and writes the whole drawn panel and the sound in step: OUT/panel.bgr0 (raw frames at
//! 30 fps, W x H in OUT/size.txt) and OUT/sound.wav. The frames are taken by audio time, so they stay in sync.
//!   cargo run --release --example demo -- ../../app firmware/fm1-dock-1.1.2.fwsc carts/robotique.flash OUT
use emuwave_core::*;
use std::ffi::CStr;
use std::io::Write;
use std::time::{Duration, Instant};

const FPS: f64 = 30.0;
const PLAY: u32 = 12;

enum Ev { On(&'static [u8]), Off(&'static [u8]), Down(u32), Up(u32) }

/// What each cart plays: (when the opening is skipped, whether PLAY starts a beat, the phrase: notes and seconds).
fn program(cart: &str) -> (f64, bool, Vec<(&'static [u8], f64)>) {
    match cart {
        "robotique" => (5.0, true, vec![(&[53, 56, 60, 63], 2.0), (&[49, 53, 56, 60], 2.0), (&[51, 55, 58, 62], 2.4)]),
        "gigique" => (4.5, true, vec![(&[57, 60, 64, 67], 1.6), (&[50, 57, 60, 65], 1.6), (&[52, 55, 59, 62], 1.6),
                                      (&[57, 60, 64, 67], 1.6)]),
        "citypop" => (4.5, true, vec![(&[53, 57, 60, 64, 67], 1.8), (&[52, 55, 59, 62], 1.8), (&[50, 53, 57, 60, 64], 1.8),
                                      (&[48, 52, 55, 59], 1.8)]),
        "cosmique" => (4.5, true, vec![(&[45, 57, 60, 64], 1.6), (&[41, 57, 60, 65], 1.6), (&[43, 55, 59, 62], 1.6),
                                       (&[40, 55, 59, 64], 1.6)]),
        "carpenterian" => (4.5, true, vec![(&[45, 57, 60, 64], 2.2), (&[41, 57, 60, 65], 2.2), (&[40, 56, 59, 64], 2.2)]),
        "hollyjolly" => (4.5, true, vec![(&[48, 60, 64, 67], 1.6), (&[53, 60, 65, 69], 1.6), (&[55, 59, 62, 65, 67], 1.6),
                                         (&[48, 60, 64, 67, 72], 1.8)]),
        "effin" => (4.5, false, vec![(&[40, 47, 52], 0.45), (&[40, 47, 52], 0.45), (&[43, 50, 55], 0.9),
                                     (&[45, 52, 57], 0.45), (&[45, 52, 57], 0.45), (&[48, 55, 60], 0.9),
                                     (&[47, 54, 59], 0.9), (&[45, 52, 57], 0.45), (&[43, 50, 55], 0.45),
                                     (&[40, 47, 52, 56, 59, 64], 2.2)]),
        _ => (4.5, true, vec![(&[57, 60, 64], 2.0), (&[53, 57, 60], 2.0)]),
    }
}

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let root = std::path::Path::new(&a[1]);
    let out = std::path::Path::new(&a[4]);
    std::fs::create_dir_all(out).unwrap();
    let cart = std::path::Path::new(&a[3]).file_stem().unwrap().to_string_lossy().to_string();
    let pkg = std::fs::read(root.join(&a[2])).unwrap();
    let sec = std::fs::read(root.join(&a[3])).unwrap();
    let script = std::fs::read_to_string(root.join(a[3].replace(".flash", ".txt"))).unwrap();
    let (t, h) = script.trim().split_once(":m").unwrap();
    let bytes: Vec<u8> = (0..h.len()).step_by(2).map(|i| u8::from_str_radix(&h[i..i + 2], 16).unwrap()).collect();

    // the timeline
    let (skip, beat, phrase) = program(&cart);
    let mut evs: Vec<(f64, Ev)> = vec![(skip, Ev::On(&[36])), (skip + 0.15, Ev::Off(&[36]))];
    let mut at = skip + 0.6;
    if beat {
        evs.push((at, Ev::Down(PLAY)));
        evs.push((at + 0.15, Ev::Up(PLAY)));
        at += 0.25;
    }
    for (notes, d) in &phrase {
        evs.push((at, Ev::On(notes)));
        evs.push((at + d - 0.06, Ev::Off(notes)));
        at += d;
    }
    if beat {
        evs.push((at + 0.4, Ev::Down(PLAY)));
        evs.push((at + 0.55, Ev::Up(PLAY)));
    }
    let end = at + 1.6;
    evs.sort_by(|x, y| x.0.partial_cmp(&y.0).unwrap());

    let theme = (0..ew_panel_theme_count())
        .find(|&i| unsafe { CStr::from_ptr(ew_panel_theme_name(i)) }.to_str() == Ok("Black"))
        .unwrap_or(0);
    let (pw, ph) = (ew_panel_width() as usize, ew_panel_height() as usize);
    std::fs::write(out.join("size.txt"), format!("{pw}x{ph}\n{skip}\n{end}\n")).unwrap();

    ew_start(1024);
    unsafe { ew_boot(pkg.as_ptr(), pkg.len(), sec.as_ptr(), sec.len(), 240, t.parse().unwrap(), bytes.as_ptr(), bytes.len()) };

    let (mut l, mut r) = (vec![0f32; 512], vec![0f32; 512]);
    let mut wav: Vec<i16> = vec![];
    let mut st = EwStats { booted: false, halted: false, ms: 0, speed: 0.0, load: 0.0, starved: 0, boots: 0, lcd_rev: 0 };
    let mut lcd = vec![0u16; 57600];
    let mut leds = [0f32; 41];
    let mut down = [0u8; 41];
    let (enc, turning) = ([0i32; 7], [0u32; 8]);
    let mut px = vec![0u32; pw * ph];
    let mut video = std::io::BufWriter::new(std::fs::File::create(out.join("panel.bgr0")).unwrap());
    let (mut frames, mut next_ev, mut samples) = (0u64, 0usize, 0u64);
    let start = Instant::now();
    loop {
        let now = samples as f64 / 44100.0;
        if now >= end { break; }
        while next_ev < evs.len() && evs[next_ev].0 <= now {
            match &evs[next_ev].1 {
                Ev::On(ns) => for &n in *ns { unsafe { ew_midi([0x90, n, 104].as_ptr(), 3) } },
                Ev::Off(ns) => for &n in *ns { unsafe { ew_midi([0x80, n, 0].as_ptr(), 3) } },
                Ev::Down(k) => { ew_key(*k, true); down[*k as usize] = 1; }
                Ev::Up(k) => { ew_key(*k, false); down[*k as usize] = 0; }
            }
            next_ev += 1;
        }
        // keep to real time, the way an audio device pulls
        let due = start + Duration::from_secs_f64(now);
        if let Some(w) = due.checked_duration_since(Instant::now()) { std::thread::sleep(w); }
        unsafe { ew_pull(l.as_mut_ptr(), r.as_mut_ptr(), 512) };
        for i in 0..512 {
            wav.push((l[i].clamp(-1.0, 1.0) * 32767.0) as i16);
            wav.push((r[i].clamp(-1.0, 1.0) * 32767.0) as i16);
        }
        samples += 512;
        while (frames as f64) / FPS < samples as f64 / 44100.0 {
            unsafe {
                ew_view(lcd.as_mut_ptr(), leds.as_mut_ptr(), &mut st);
                ew_panel_draw(theme, lcd.as_ptr(), leds.as_ptr(), down.as_ptr(), enc.as_ptr(), turning.as_ptr(), 1023,
                              px.as_mut_ptr());
            }
            for p in &px { video.write_all(&p.to_le_bytes()).unwrap(); }
            frames += 1;
        }
    }
    video.flush().unwrap();
    let data: Vec<u8> = wav.iter().flat_map(|s| s.to_le_bytes()).collect();
    let mut f = std::fs::File::create(out.join("sound.wav")).unwrap();
    f.write_all(b"RIFF").unwrap(); f.write_all(&(36 + data.len() as u32).to_le_bytes()).unwrap(); f.write_all(b"WAVEfmt ").unwrap();
    f.write_all(&16u32.to_le_bytes()).unwrap();
    for v in [1u16, 2] { f.write_all(&v.to_le_bytes()).unwrap(); }
    for v in [44100u32, 44100 * 4] { f.write_all(&v.to_le_bytes()).unwrap(); }
    for v in [4u16, 16] { f.write_all(&v.to_le_bytes()).unwrap(); }
    f.write_all(b"data").unwrap(); f.write_all(&(data.len() as u32).to_le_bytes()).unwrap(); f.write_all(&data).unwrap();
    let peak = wav.iter().map(|s| s.unsigned_abs()).max().unwrap_or(0) as f32 / 32767.0;
    println!("{cart}: {frames} frames {pw}x{ph}, {:.1} s, peak {peak:.2}, load {:.0}%, starved {}, halted {}",
             samples as f64 / 44100.0, st.load * 100.0, st.starved, st.halted);
}
