//! Emuwave's emulator core: fm1-emu's FM-1 machine (fm1-soc, with fm1-core's native AArch64 JIT) on a thread of
//! its own, a little ahead of the audio device, behind a small C API for the Swift app. Also the FM-1's front panel,
//! drawn by fm1-emu's own panel code (fm1-live's panel.rs), so it looks as the emulator's windows do.
//!
//! Threads: the engine thread owns the machine. The app's main thread sends it commands (boot, keys, encoders, the
//! pot, MIDI) and reads what it publishes (the screen, the LEDs, its load, the flash the firmware saved). The audio
//! device's thread pulls frames from a lock-free ring the engine keeps `lead` frames ahead.

use fm1_soc::{machine, Action};
use std::ffi::{c_char, CString};
use std::sync::atomic::{AtomicBool, AtomicU64, AtomicUsize, Ordering};
use std::sync::{mpsc, Mutex, OnceLock};
use std::time::{Duration, Instant};

#[path = "../../../vendor/fm1-emu/crates/fm1-live/src/panel.rs"]
#[allow(dead_code)]
mod panel;

const SECTOR: usize = 4096;
const RECORD: usize = 4 + SECTOR;
/// The shortest a panel key stays down or up on the emulated clock (fm1-plugin's): a pad's quick hit would
/// otherwise be too short for the firmware's key scan to see.
const KEY_MIN_MS: u64 = 60;
const RING: usize = 16384;

enum Cmd {
    Boot { pkg: Vec<u8>, sectors: Vec<(u32, Vec<u8>)>, mhz: u64, script: Option<(u64, Vec<u8>)> },
    Key { id: u8, down: bool },
    Enc { enc: u8, clicks: i32 },
    Pot(u16),
    Midi(Vec<u8>),
}

struct View {
    lcd: Vec<u16>,
    lcd_rev: u64,
    leds: [f32; 41],
    halted: Option<String>,
    booted: bool,
    ms: u64,
    speed: f32,
    load: f32,
}

struct Save {
    rev: u64,
    bytes: Vec<u8>,
}

struct Engine {
    tx: Mutex<mpsc::Sender<Cmd>>,
    out: Mutex<rtrb::Consumer<[f32; 2]>>,
    view: Mutex<View>,
    save: Mutex<Save>,
    lead: AtomicUsize,
    starved: AtomicU64,
    boots: AtomicU64,
    quit: AtomicBool,
}

static ENGINE: OnceLock<Engine> = OnceLock::new();

struct Machine {
    m: machine::Machine,
    key_free: [u64; 256],
    key_last: [bool; 256],
}

impl Machine {
    fn boot(pkg: &[u8], sectors: &[(u32, Vec<u8>)], mhz: u64) -> Result<Machine, String> {
        caught(std::panic::AssertUnwindSafe(|| {
            let st = fm1_soc::stock_from_package(pkg, None)?;
            let opts = machine::Options { mhz, jit: true, sfc: false, ..Default::default() };
            let mut m = machine::Machine::from_stock(st, &opts);
            let s: Vec<(u32, &[u8])> = sectors.iter().map(|(at, d)| (*at, &d[..])).collect();
            m.restore_sectors(&s)?;
            Ok(Machine { m, key_free: [0; 256], key_last: [false; 256] })
        }))
    }

    /// a key held at least KEY_MIN_MS of emulated time, its release queued after (fm1-plugin's engine.rs)
    fn key(&mut self, id: u8, down: bool) {
        let p = &mut self.m.soc.periph;
        let (i, now, hold) = (id as usize, p.cycles, p.cycle_of_ms(KEY_MIN_MS));
        let at = self.key_free[i].max(now);
        if down == self.key_last[i] || (down && at - now > 2 * hold) {
            return;
        }
        self.key_last[i] = down;
        self.key_free[i] = at + hold;
        if at > now {
            p.schedule(at, Action::Key { id, down });
        } else {
            p.apply(&Action::Key { id, down });
        }
    }

    fn run(&mut self, n: u32) {
        let m = &mut self.m;
        if let Err(why) = caught(std::panic::AssertUnwindSafe(|| m.run(n))) {
            self.m.halt(why);
        }
    }
}

fn caught<T>(f: impl FnOnce() -> Result<T, String> + std::panic::UnwindSafe) -> Result<T, String> {
    std::panic::catch_unwind(f).unwrap_or_else(|p| {
        let said = p.downcast_ref::<&str>().map(|s| s.to_string()).or_else(|| p.downcast_ref::<String>().cloned());
        Err(format!("the emulator failed ({})", said.as_deref().unwrap_or("a panic")))
    })
}

fn pack(sectors: &[(u32, Vec<u8>)]) -> Vec<u8> {
    let mut out = Vec::with_capacity(sectors.len() * RECORD);
    for (at, d) in sectors {
        out.extend_from_slice(&at.to_le_bytes());
        out.extend_from_slice(d);
    }
    out
}

fn unpack(bytes: &[u8]) -> Option<Vec<(u32, Vec<u8>)>> {
    if bytes.len() % RECORD != 0 || bytes.len() > 256 * RECORD {
        return None;
    }
    Some(bytes.chunks_exact(RECORD).map(|r| (u32::from_le_bytes(r[..4].try_into().unwrap()), r[4..].to_vec())).collect())
}

fn engine_thread(rx: mpsc::Receiver<Cmd>, mut out: rtrb::Producer<[f32; 2]>) {
    let e = ENGINE.get().unwrap();
    let mut m: Option<Machine> = None;
    let mut script: Option<(u64, Vec<u8>)> = None;
    let mut last_view = Instant::now();
    let (mut speed_t, mut speed_ms, mut busy) = (Instant::now(), 0u64, Duration::ZERO);
    let mut flash_rev = 0u32;
    let mut flash_quiet = Instant::now();
    let mut flash_checked = Instant::now();
    while !e.quit.load(Ordering::Relaxed) {
        while let Ok(c) = rx.try_recv() {
            match c {
                Cmd::Boot { pkg, sectors, mhz, script: s } => {
                    let booted = Machine::boot(&pkg, &sectors, mhz);
                    let mut v = e.view.lock().unwrap();
                    v.halted = booted.as_ref().err().map(|why| format!("did not start: {why}"));
                    v.booted = booted.is_ok();
                    v.speed = 0.0;
                    v.load = 0.0;
                    drop(v);
                    m = booted.ok();
                    script = s;
                    flash_rev = m.as_ref().map_or(0, |m| m.m.soc.flash.revision);
                    (speed_t, speed_ms, busy) = (Instant::now(), 0, Duration::ZERO);
                    let mut sv = e.save.lock().unwrap();
                    sv.bytes = pack(&sectors);
                    e.boots.fetch_add(1, Ordering::Relaxed);
                }
                Cmd::Key { id, down } => {
                    if let Some(m) = m.as_mut() {
                        m.key(id, down);
                    }
                }
                Cmd::Enc { enc, clicks } => {
                    if let Some(m) = m.as_mut() {
                        m.m.soc.periph.apply(&Action::Enc { enc, clicks });
                    }
                }
                Cmd::Pot(v) => {
                    if let Some(m) = m.as_mut() {
                        m.m.soc.periph.apply(&Action::Adc { ch: 4, value: v.min(1023) });
                    }
                }
                Cmd::Midi(bytes) => {
                    if let Some(m) = m.as_mut() {
                        for b in bytes {
                            m.m.soc.periph.apply(&Action::Midi { b });
                        }
                    }
                }
            }
        }
        let Some(mm) = m.as_mut().filter(|m| m.m.halted().is_none()) else {
            if let Some(mm) = m.as_ref() {
                let mut v = e.view.lock().unwrap();
                if v.halted.is_none() {
                    v.halted = Some(format!("the emulated CPU halted: {}", mm.m.halted().unwrap_or("")));
                }
            }
            std::thread::sleep(Duration::from_millis(3));
            continue;
        };
        // the input script: fm1-dock's SELECT, sent into the MIDI IN jack once it has booted
        if script.as_ref().is_some_and(|(at, _)| mm.m.soc.periph.ms() >= *at) {
            for b in script.take().unwrap().1 {
                mm.m.soc.periph.apply(&Action::Midi { b });
            }
        }
        let lead = e.lead.load(Ordering::Relaxed);
        let fill = RING - out.slots();
        if fill < lead {
            let t0 = Instant::now();
            mm.run(20_000);
            busy += t0.elapsed();
            let a = std::mem::take(&mut mm.m.soc.periph.audio);
            for f in a.chunks_exact(2) {
                let _ = out.push([f[0] as f32 / 32768.0, f[1] as f32 / 32768.0]);
            }
        } else {
            std::thread::sleep(Duration::from_micros(400));
        }
        if last_view.elapsed() >= Duration::from_millis(16) {
            last_view = Instant::now();
            let mut v = e.view.lock().unwrap();
            if v.lcd != mm.m.soc.lcd.fb {
                v.lcd.copy_from_slice(&mm.m.soc.lcd.fb);
                v.lcd_rev += 1;
            }
            v.leds = mm.m.soc.periph.led_shown();
            v.ms = mm.m.soc.periph.ms();
            let el = speed_t.elapsed();
            if el >= Duration::from_secs(1) {
                let ms = mm.m.soc.periph.ms();
                if speed_ms > 0 && busy > Duration::ZERO {
                    v.speed = ms.saturating_sub(speed_ms) as f32 / busy.as_secs_f32() / 1000.0;
                }
                v.load = busy.as_secs_f32() / el.as_secs_f32();
                (speed_t, speed_ms, busy) = (Instant::now(), ms.max(1), Duration::ZERO);
            }
        }
        // what the firmware saved: once its flash has been quiet a quarter second
        if flash_checked.elapsed() >= Duration::from_millis(100) {
            flash_checked = Instant::now();
            let f = &mm.m.soc.flash;
            if f.revision != flash_rev {
                if f.busy() {
                    flash_quiet = Instant::now();
                } else if flash_quiet.elapsed() >= Duration::from_millis(250) {
                    flash_rev = f.revision;
                    let changed = mm.m.changed_sectors();
                    if changed.len() <= 256 {
                        let mut sv = e.save.lock().unwrap();
                        sv.bytes = pack(&changed);
                        sv.rev += 1;
                    }
                } else if flash_quiet.elapsed() > Duration::from_secs(5) {
                    flash_quiet = Instant::now();
                }
            } else {
                flash_quiet = Instant::now();
            }
        }
    }
}

fn engine() -> Option<&'static Engine> {
    ENGINE.get()
}

fn send(c: Cmd) {
    if let Some(e) = engine() {
        let _ = e.tx.lock().unwrap().send(c);
    }
}

// ------------------------------------------------------------------------------------------------ the C API

/// Start the engine thread (once). `lead_frames`: how far ahead of the audio device it keeps (latency).
#[no_mangle]
pub extern "C" fn ew_start(lead_frames: u32) {
    if ENGINE.get().is_some() {
        return;
    }
    let (tx, rx) = mpsc::channel();
    let (prod, cons) = rtrb::RingBuffer::new(RING);
    let _ = ENGINE.set(Engine {
        tx: Mutex::new(tx),
        out: Mutex::new(cons),
        view: Mutex::new(View { lcd: vec![0; 240 * 240], lcd_rev: 0, leds: [0.0; 41], halted: None, booted: false,
                                ms: 0, speed: 0.0, load: 0.0 }),
        save: Mutex::new(Save { rev: 0, bytes: Vec::new() }),
        lead: AtomicUsize::new((lead_frames as usize).clamp(256, RING - 2048)),
        starved: AtomicU64::new(0),
        boots: AtomicU64::new(0),
        quit: AtomicBool::new(false),
    });
    std::thread::Builder::new()
        .name("fm1-engine".into())
        .stack_size(16 << 20)
        .spawn(move || engine_thread(rx, prod))
        .expect("engine thread");
}

#[no_mangle]
pub extern "C" fn ew_set_lead(lead_frames: u32) {
    if let Some(e) = engine() {
        e.lead.store((lead_frames as usize).clamp(256, RING - 2048), Ordering::Relaxed);
    }
}

/// Boot a firmware package (.fwsc) with flash sectors over it (records of a u32 LE offset and 4096 bytes), and
/// optionally MIDI bytes to send into the MIDI IN jack at `script_ms` of emulated time. Returns 0, 1 for sectors
/// that are not records.
///
/// # Safety
/// The pointers are valid for their lengths (or null with a length of 0).
#[no_mangle]
pub unsafe extern "C" fn ew_boot(pkg: *const u8, pkg_len: usize, sectors: *const u8, sectors_len: usize, mhz: u32,
                                 script_ms: u32, script: *const u8, script_len: usize) -> i32 {
    let slice = |p: *const u8, n: usize| if n == 0 || p.is_null() { &[][..] } else { unsafe { std::slice::from_raw_parts(p, n) } };
    let Some(sec) = unpack(slice(sectors, sectors_len)) else { return 1 };
    let script = (script_len > 0).then(|| (script_ms as u64, slice(script, script_len).to_vec()));
    send(Cmd::Boot { pkg: slice(pkg, pkg_len).to_vec(), sectors: sec, mhz: mhz.clamp(40, 480) as u64, script });
    0
}

/// A panel key or button (matrix id: buttons 0..13, keys 14..40) down or up.
#[no_mangle]
pub extern "C" fn ew_key(id: u32, down: bool) {
    if id < 41 {
        send(Cmd::Key { id: id as u8, down });
    }
}

/// Turn a matrix encoder (SELECT 0, ALGORITHM 1, KNOB1-4 2..5, PRESETS 6).
#[no_mangle]
pub extern "C" fn ew_enc(enc: u32, clicks: i32) {
    send(Cmd::Enc { enc: enc as u8, clicks });
}

/// The MASTER pot, 0..1023.
#[no_mangle]
pub extern "C" fn ew_pot(value: u32) {
    send(Cmd::Pot(value.min(1023) as u16));
}

/// MIDI bytes into the MIDI IN jack.
///
/// # Safety
/// `bytes` is valid for `len`.
#[no_mangle]
pub unsafe extern "C" fn ew_midi(bytes: *const u8, len: usize) {
    if len > 0 && !bytes.is_null() {
        send(Cmd::Midi(unsafe { std::slice::from_raw_parts(bytes, len) }.to_vec()));
    }
}

/// The audio device takes `n` frames (from its own thread). Frames the engine has not made yet are silence.
///
/// # Safety
/// `left` and `right` are valid for `n` floats.
#[no_mangle]
pub unsafe extern "C" fn ew_pull(left: *mut f32, right: *mut f32, n: u32) {
    let (l, r) = unsafe { (std::slice::from_raw_parts_mut(left, n as usize), std::slice::from_raw_parts_mut(right, n as usize)) };
    let Some(e) = engine() else {
        l.fill(0.0);
        r.fill(0.0);
        return;
    };
    let Ok(mut c) = e.out.try_lock() else {
        l.fill(0.0);
        r.fill(0.0);
        return;
    };
    let mut missing = 0;
    for i in 0..n as usize {
        match c.pop() {
            Ok([a, b]) => (l[i], r[i]) = (a, b),
            Err(_) => {
                (l[i], r[i]) = (0.0, 0.0);
                missing += 1;
            }
        }
    }
    if missing > 0 && e.view.try_lock().is_ok_and(|v| v.booted) {
        e.starved.fetch_add(missing, Ordering::Relaxed);
    }
}

#[repr(C)]
pub struct EwStats {
    pub booted: bool,
    pub halted: bool,
    pub ms: u64,
    /// emulated time over the time spent emulating (how much faster than real time it could run)
    pub speed: f32,
    /// the share of real time the engine spent emulating
    pub load: f32,
    /// audio frames the device found missing since start
    pub starved: u64,
    /// boots done (the app waits for its boot to be taken)
    pub boots: u64,
    pub lcd_rev: u64,
}

/// The screen (240*240 RGB565), the 41 LED levels and the engine's numbers; `lcd` or `leds` may be null.
///
/// # Safety
/// `lcd` is valid for 57600 u16, `leds` for 41 f32, `stats` for one EwStats.
#[no_mangle]
pub unsafe extern "C" fn ew_view(lcd: *mut u16, leds: *mut f32, stats: *mut EwStats) {
    let Some(e) = engine() else { return };
    let v = e.view.lock().unwrap();
    if !lcd.is_null() {
        unsafe { std::slice::from_raw_parts_mut(lcd, 240 * 240) }.copy_from_slice(&v.lcd);
    }
    if !leds.is_null() {
        unsafe { std::slice::from_raw_parts_mut(leds, 41) }.copy_from_slice(&v.leds);
    }
    if !stats.is_null() {
        unsafe {
            *stats = EwStats { booted: v.booted, halted: v.halted.is_some(), ms: v.ms, speed: v.speed, load: v.load,
                               starved: e.starved.load(Ordering::Relaxed), boots: e.boots.load(Ordering::Relaxed),
                               lcd_rev: v.lcd_rev };
        }
    }
}

/// Why the machine stopped (or did not start), into `buf` as a NUL-terminated string; returns its length (0: it runs).
///
/// # Safety
/// `buf` is valid for `cap` bytes.
#[no_mangle]
pub unsafe extern "C" fn ew_halt_message(buf: *mut c_char, cap: usize) -> usize {
    let Some(e) = engine() else { return 0 };
    let v = e.view.lock().unwrap();
    let Some(msg) = v.halted.as_deref() else { return 0 };
    let n = msg.len().min(cap.saturating_sub(1));
    unsafe {
        std::ptr::copy_nonoverlapping(msg.as_ptr(), buf as *mut u8, n);
        *buf.add(n) = 0;
    }
    n
}

/// What the firmware has saved (the flash sectors that differ from its package's): a counter that moves when it
/// changes, and the records (`ew_save_copy`: returns the length, or what it needs when `cap` is too small).
#[no_mangle]
pub extern "C" fn ew_save_revision() -> u64 {
    engine().map_or(0, |e| e.save.lock().unwrap().rev)
}

/// # Safety
/// `buf` is valid for `cap` bytes.
#[no_mangle]
pub unsafe extern "C" fn ew_save_copy(buf: *mut u8, cap: usize) -> usize {
    let Some(e) = engine() else { return 0 };
    let s = e.save.lock().unwrap();
    if !buf.is_null() && !s.bytes.is_empty() && s.bytes.len() <= cap {
        unsafe { std::ptr::copy_nonoverlapping(s.bytes.as_ptr(), buf, s.bytes.len()) };
    }
    s.bytes.len()
}

// ------------------------------------------------------------------------------------------------ the panel

struct Panel {
    theme: usize,
    base: Vec<u32>,
}
static PANEL: Mutex<Panel> = Mutex::new(Panel { theme: usize::MAX, base: Vec::new() });
static THEME_NAMES: OnceLock<Vec<CString>> = OnceLock::new();

#[no_mangle]
pub extern "C" fn ew_panel_width() -> u32 {
    panel::W as u32
}

#[no_mangle]
pub extern "C" fn ew_panel_height() -> u32 {
    panel::H as u32
}

#[no_mangle]
pub extern "C" fn ew_panel_theme_count() -> u32 {
    panel::THEMES.len() as u32
}

/// The theme's name (NUL-terminated, static).
#[no_mangle]
pub extern "C" fn ew_panel_theme_name(i: u32) -> *const c_char {
    let names = THEME_NAMES.get_or_init(|| panel::THEMES.iter().map(|t| CString::new(t.1).unwrap()).collect());
    names[(i as usize).min(names.len() - 1)].as_ptr()
}

/// Draw the panel into `out` (W*H pixels, 0x00RRGGBB). `down`: 41 bytes, `enc`: the 7 encoders' clicks in the
/// panel's order, `turning`: 8 glow counters (7 encoders, the pot).
///
/// # Safety
/// Each pointer is valid for its length.
#[no_mangle]
pub unsafe extern "C" fn ew_panel_draw(theme: u32, lcd: *const u16, leds: *const f32, down: *const u8, enc: *const i32,
                                       turning: *const u32, pot: u32, out: *mut u32) {
    let mut p = PANEL.lock().unwrap();
    let t = (theme as usize).min(panel::THEMES.len() - 1);
    if p.theme != t || p.base.is_empty() {
        p.base = panel::base(&panel::THEMES[t].2);
        p.theme = t;
    }
    let (lcd, leds, down, enc, turning, out) = unsafe {
        (std::slice::from_raw_parts(lcd, 240 * 240), &*(leds as *const [f32; 41]), std::slice::from_raw_parts(down, 41),
         &*(enc as *const [i32; 7]), &*(turning as *const [u32; 8]), std::slice::from_raw_parts_mut(out, panel::W * panel::H))
    };
    let st = panel::State { lcd, enc_clicks: enc, pot: pot.min(1023) as u16, down: &std::array::from_fn(|i| down[i] != 0),
                            leds, turning };
    panel::draw(out, &p.base, &st, &panel::THEMES[t].2);
}

/// What is at a point of the panel: -1 nothing, 0..6 an encoder (the panel's order), 7 MASTER, 100 + id a button or key.
#[no_mangle]
pub extern "C" fn ew_panel_hit(x: f32, y: f32) -> i32 {
    match panel::hit(x, y) {
        Some(panel::Ctl::Enc(i)) => i as i32,
        Some(panel::Ctl::Pot) => 7,
        Some(panel::Ctl::Btn(id)) | Some(panel::Ctl::Key(id)) => 100 + id as i32,
        None => -1,
    }
}

/// The matrix encoder of the panel's encoder `i`.
#[no_mangle]
pub extern "C" fn ew_panel_enc_id(i: u32) -> u32 {
    panel::ENCS.get(i as usize).map_or(0, |e| e.1 as u32)
}
