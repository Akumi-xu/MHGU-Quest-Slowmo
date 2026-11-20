//! Slow the simulation briefly when the native quest-clear transition succeeds.

#![no_std]
#![allow(non_snake_case)]

extern crate alloc;

use alloc::ffi::CString;
use core::ptr::{read_volatile, write_volatile};

use forge::fs::savedata;
use forge::input::{Button, Input};
use forge::log::prelude::*;
use forge::mt::fs::{MtFile, OpenMode};

const QUEST_GLOBAL: u32 = 0x0188_AD90;
const QUEST_PHASE: u32 = 0x50;
const IN_PROGRESS: u8 = 2;
const CLEARED: u8 = 3;
const QUEST_RESULT: u32 = 0x52;
const QUEST_SUBPHASE: u32 = 0x55;
const CLEAR_CAMERA_REQUESTED: u32 = 0x5C;

const STEP: u32 = 0x68;
// The frame-sync routine samples the raw system counter and its frequency here.
const CLOCK_TICKS: u32 = 0x380E8;
const CLOCK_FREQUENCY: u32 = 0x38110;
const DEFAULT_INI: &str = include_str!("../quest_slowmo.ini");

#[derive(Clone, Copy)]
struct Config {
    enabled: bool,
    factor: f32,
    duration_sec: f32,
    fade_sec: f32,
    preview_hotkey: bool,
}

impl Config {
    const DEFAULT: Self = Self {
        enabled: true,
        factor: 0.35,
        duration_sec: 1.5,
        fade_sec: 24.0 / 60.0,
        preview_hotkey: false,
    };

    fn parse(text: &str) -> Self {
        let mut config = Self::DEFAULT;
        for line in text.trim_start_matches('\u{feff}').lines() {
            let line = line.split([';', '#']).next().unwrap_or("");
            let Some((key, value)) = line.split_once('=') else {
                continue;
            };
            let value = value.trim();
            match key.trim() {
                "enabled" if matches!(value, "0" | "1") => config.enabled = value == "1",
                "preview_hotkey" if matches!(value, "0" | "1") => {
                    config.preview_hotkey = value == "1";
                }
                "factor" => {
                    if let Ok(value) = value.parse::<f32>() {
                        if (0.05..=1.0).contains(&value) {
                            config.factor = value;
                        }
                    }
                }
                "duration_sec" => {
                    if let Ok(value) = value.parse::<f32>() {
                        if (0.1..=10.0).contains(&value) {
                            config.duration_sec = value;
                        }
                    }
                }
                "fade_frames" => {
                    if let Ok(value) = value.parse::<u32>() {
                        if value <= 180 {
                            config.fade_sec = value as f32 / 60.0;
                        }
                    }
                }
                _ => {}
            }
        }
        config
    }
}

fn load_config() -> Config {
    let path = CString::new(alloc::format!("{}:/quest_slowmo.ini", savedata::mount_point()))
        .expect("valid savedata path");
    if !savedata::mount() {
        return Config::DEFAULT;
    }
    let result = if let Ok(file) = MtFile::open(&path, OpenMode::Read) {
        let mut buf = [0u8; 4096];
        let size = file.read(&mut buf);
        file.close();
        core::str::from_utf8(&buf[..size]).map_or(Config::DEFAULT, Config::parse)
    } else {
        if let Ok(file) = MtFile::open(&path, OpenMode::Write) {
            let _ = file.write(DEFAULT_INI.as_bytes());
            file.close();
        }
        Config::DEFAULT
    };
    savedata::unmount();
    result
}

#[derive(Clone, Copy)]
enum Trigger {
    Quest,
    Preview,
}

struct Slowdown {
    trigger: Trigger,
    start: Option<u64>,
}

struct State {
    config: Config,
    effect: Option<Slowdown>,
    preview_down: bool,
}

// These callbacks run on the game thread. Only borrow this state after calling
// the original function, which can dispatch other game callbacks.
static mut STATE: State = State {
    config: Config::DEFAULT,
    effect: None,
    preview_down: false,
};

fn current_quest() -> u32 {
    unsafe { read_volatile((forge::mem::text_addr() + QUEST_GLOBAL) as *const u32) }
}

fn phase(quest: u32) -> u8 {
    unsafe { read_volatile((quest + QUEST_PHASE) as *const u8) }
}

// This routine queues the native result presentation and return countdown.
#[forge::hook(offset = 0x003A_24AC)]
fn quest_result(quest: u32, remaining: u32) -> u32 {
    let result = original!(quest, remaining);
    // The normal result branch emits event 14 for status 0 or 3, and event 13
    // on failure (status 1 or 2). Other phases and special scenarios use
    // different presentation branches.
    let cleared = phase(quest) == CLEARED && unsafe {
        read_volatile((quest + QUEST_SUBPHASE) as *const u8) < 8
            && matches!(read_volatile((quest + QUEST_RESULT) as *const u8), 0 | 3)
    };
    if cleared {
        unsafe {
            (*(&raw mut STATE)).effect = Some(Slowdown {
                trigger: Trigger::Quest,
                start: None,
            });
        }
    }
    result
}

// Called when the death-camera delay expires, or immediately for an already dead target.
#[forge::hook(offset = 0x0006_F87C)]
fn start_monster_camera(monster: u32, delayed: u32) -> u32 {
    let quest = current_quest();
    if quest != 0 && matches!(phase(quest), IN_PROGRESS | CLEARED | 4) {
        let clear_camera = unsafe {
            read_volatile((quest + QUEST_SUBPHASE) as *const u8) == 0
                && read_volatile((quest + CLEAR_CAMERA_REQUESTED) as *const u8) != 0
        };
        if clear_camera {
            info!("quest_slowmo: keeping hunter camera at quest clear");
            return 0;
        }
    }
    original!(monster, delayed)
}

#[forge::hook(offset = 0x00BA_5824)]
fn frame_sync(system: u32, arg: u32) -> u32 {
    let result = original!(system, arg);
    let state = unsafe { &mut *(&raw mut STATE) };
    let Some(effect) = &mut state.effect else {
        return result;
    };

    let frequency = unsafe { read_volatile((system + CLOCK_FREQUENCY) as *const u64) };
    if frequency == 0 {
        return result;
    }
    let tick = unsafe { read_volatile((system + CLOCK_TICKS) as *const u64) };
    let step = (system + STEP) as *mut f32;
    let native_step = unsafe { read_volatile(step) };
    let config = state.config;
    if effect.start.is_none() {
        info!(
            "quest_slowmo: start {} step {:.4} -> {:.4}",
            match effect.trigger {
                Trigger::Quest => "quest clear",
                Trigger::Preview => "preview",
            },
            native_step,
            native_step * config.factor,
        );
    }

    let start = *effect.start.get_or_insert(tick);
    let elapsed = tick.wrapping_sub(start) as f32 / frequency as f32;
    let scale = if elapsed < config.duration_sec {
        config.factor
    } else if elapsed < config.duration_sec + config.fade_sec {
        let progress = (elapsed - config.duration_sec) / config.fade_sec;
        config.factor + (1.0 - config.factor) * progress
    } else {
        state.effect = None;
        info!("quest_slowmo: restored after {:.3}s, step {:.4}", elapsed, native_step);
        return result;
    };
    unsafe { write_volatile(step, native_step * scale) };
    result
}

#[unsafe(no_mangle)]
pub extern "C" fn forge_onUpdate(_dt: f32) {
    let state = unsafe { &mut *(&raw mut STATE) };
    if !state.config.enabled || !state.config.preview_hotkey || state.config.factor == 1.0 {
        return;
    }

    let down = Input::is_button_down(Button::L)
        && Input::is_button_down(Button::R)
        && Input::is_button_down(Button::Up);
    let pressed = down && !state.preview_down;
    state.preview_down = down;
    if pressed && state.effect.is_none() {
        let quest = current_quest();
        if quest != 0 && phase(quest) == IN_PROGRESS {
            state.effect = Some(Slowdown {
                trigger: Trigger::Preview,
                start: None,
            });
        }
    }
}

#[forge::entry]
fn main() {
    let config = load_config();
    unsafe { (*(&raw mut STATE)).config = config };
    info!(
        "quest_slowmo: enabled={} factor={:.2} duration={:.2}s fade={:.2}s preview={}",
        config.enabled, config.factor, config.duration_sec, config.fade_sec, config.preview_hotkey,
    );
    if config.enabled {
        let base = forge::mem::text_addr();
        forge::install_hook!(base, start_monster_camera);
        if config.factor < 1.0 {
            forge::install_hook!(base, frame_sync);
            forge::install_hook!(base, quest_result);
        }
    }
}

