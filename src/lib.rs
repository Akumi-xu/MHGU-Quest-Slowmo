//! Slow the simulation when a slay or capture completes the quest.

#![no_std]
#![allow(non_snake_case)]

extern crate alloc;

use alloc::ffi::CString;
use core::ptr::{read_volatile, write_volatile};
use core::sync::atomic::{AtomicBool, Ordering};

use forge::fs::savedata;
use forge::log::prelude::*;
use forge::sys::imgui::{
    ImDrawList__ResetForNewFrame, ImDrawList_PushClipRectFullScreen,
    igGetBackgroundDrawList_Nil, igGetForegroundDrawList_Nil,
};
use forge::mt::fs::{MtFile, OpenMode};

const QUEST_GLOBAL: u32 = 0x0188_AD90;
const QUEST_PHASE: u32 = 0x50;
const IN_PROGRESS: u8 = 2;
const CLEARED: u8 = 3;
const QUEST_RESULT: u32 = 0x52;
const QUEST_SUBPHASE: u32 = 0x55;
const CLEAR_CAMERA_REQUESTED: u32 = 0x5C;

static HIDE_CLEAR_UI: AtomicBool = AtomicBool::new(false);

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
}

impl Config {
    const DEFAULT: Self = Self {
        enabled: true,
        factor: 0.35,
        duration_sec: 1.5,
        fade_sec: 24.0 / 60.0,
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

enum Slowdown {
    Idle,
    Queued,
    Running(u64),
}

struct State {
    config: Config,
    effect: Slowdown,
    pending_monster_clear: u32,
}

// These callbacks run on the game thread. Only borrow this state after calling
// the original function, which can dispatch other game callbacks.
static mut STATE: State = State {
    config: Config::DEFAULT,
    effect: Slowdown::Idle,
    pending_monster_clear: 0,
};

fn current_quest() -> u32 {
    unsafe { read_volatile((forge::mem::text_addr() + QUEST_GLOBAL) as *const u32) }
}

fn quest_byte(quest: u32, field: u32) -> u8 {
    unsafe { read_volatile((quest + field) as *const u8) }
}

fn phase(quest: u32) -> u8 {
    quest_byte(quest, QUEST_PHASE)
}

// Slays and captures share this native objective handler. Delivery and repel
// update objectives through separate handlers, even if they set the same flag.
#[forge::hook(offset = 0x003A_6108)]
fn report_monster_result(quest: u32, target: u32, offscreen: u32) -> u32 {
    let was_pending = phase(quest) == IN_PROGRESS
        && quest_byte(quest, CLEAR_CAMERA_REQUESTED) == 0;
    let result = original!(quest, target, offscreen);
    if was_pending && quest_byte(quest, CLEAR_CAMERA_REQUESTED) != 0 {
        unsafe { (*(&raw mut STATE)).pending_monster_clear = quest };
    }
    result
}

// This routine queues the native result presentation and return countdown.
#[forge::hook(offset = 0x003A_24AC)]
fn quest_result(quest: u32, remaining: u32) -> u32 {
    let result = original!(quest, remaining);
    let state = unsafe { &mut *(&raw mut STATE) };
    let monster_clear = core::mem::take(&mut state.pending_monster_clear) == quest;
    // The normal result branch emits event 14 for status 0 or 3, and event 13
    // on failure (status 1 or 2). Other phases and special scenarios use
    // different presentation branches.
    let cleared = phase(quest) == CLEARED && unsafe {
        read_volatile((quest + QUEST_SUBPHASE) as *const u8) < 8
            && matches!(read_volatile((quest + QUEST_RESULT) as *const u8), 0 | 3)
    };
    if monster_clear && cleared {
        HIDE_CLEAR_UI.store(true, Ordering::Relaxed);
        info!("quest_slowmo: hiding UI until rewards");
        if state.config.factor < 1.0 {
            state.effect = Slowdown::Queued;
        }
    }
    result
}

// uGUIResourceOwner submits native layouts and text. The original
// update callbacks still run so game state and reward flow can advance.
#[forge::hook(offset = 0x0054_4DB8)]
fn draw_gui(owner: u32, render_context: u32) -> u32 {
    if HIDE_CLEAR_UI.load(Ordering::Relaxed) {
        return 0;
    }
    original!(owner, render_context)
}

// aResult finishes loading its resources before the original reward scene draws.
#[forge::hook(offset = 0x0000_8B6C)]
fn load_rewards(scene: u32) -> u32 {
    let result = original!(scene);
    if result == 1 && HIDE_CLEAR_UI.swap(false, Ordering::Relaxed) {
        info!("quest_slowmo: restored UI for rewards");
    }
    result
}

// Recomp's Forge mods can draw extra HUD elements in the viewport draw lists.
#[unsafe(no_mangle)]
pub extern "C" fn forge_onImGuiFreeRender() {
    if HIDE_CLEAR_UI.load(Ordering::Relaxed) {
        unsafe {
            for list in [igGetBackgroundDrawList_Nil(), igGetForegroundDrawList_Nil()] {
                ImDrawList__ResetForNewFrame(list);
                ImDrawList_PushClipRectFullScreen(list);
            }
        }
    }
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
    if matches!(state.effect, Slowdown::Idle) {
        return result;
    }

    let frequency = unsafe { read_volatile((system + CLOCK_FREQUENCY) as *const u64) };
    if frequency == 0 {
        return result;
    }
    let tick = unsafe { read_volatile((system + CLOCK_TICKS) as *const u64) };
    let step = (system + STEP) as *mut f32;
    let native_step = unsafe { read_volatile(step) };
    let config = state.config;
    let start = if let Slowdown::Running(start) = state.effect {
        start
    } else {
        info!(
            "quest_slowmo: start monster clear step {:.4} -> {:.4}",
            native_step,
            native_step * config.factor,
        );
        state.effect = Slowdown::Running(tick);
        tick
    };

    let elapsed = tick.wrapping_sub(start) as f32 / frequency as f32;
    let scale = if elapsed < config.duration_sec {
        config.factor
    } else if elapsed < config.duration_sec + config.fade_sec {
        let progress = (elapsed - config.duration_sec) / config.fade_sec;
        config.factor + (1.0 - config.factor) * progress
    } else {
        state.effect = Slowdown::Idle;
        info!("quest_slowmo: restored after {:.3}s, step {:.4}", elapsed, native_step);
        return result;
    };
    unsafe { write_volatile(step, native_step * scale) };
    result
}

#[unsafe(no_mangle)]
pub extern "C" fn forge_onUpdate(_dt: f32) {
    let state = unsafe { &mut *(&raw mut STATE) };
    let quest = state.pending_monster_clear;
    if quest != 0 && (current_quest() != quest || phase(quest) != IN_PROGRESS
        || quest_byte(quest, CLEAR_CAMERA_REQUESTED) == 0)
    {
        state.pending_monster_clear = 0;
    }
}

#[forge::entry]
fn main() {
    let config = load_config();
    unsafe { (*(&raw mut STATE)).config = config };
    info!(
        "quest_slowmo: enabled={} factor={:.2} duration={:.2}s fade={:.2}s",
        config.enabled, config.factor, config.duration_sec, config.fade_sec,
    );
    if config.enabled {
        let base = forge::mem::text_addr();
        forge::install_hook!(base, start_monster_camera);
        forge::install_hook!(base, quest_result);
        forge::install_hook!(base, report_monster_result);
        forge::install_hook!(base, draw_gui);
        forge::install_hook!(base, load_rewards);
        if config.factor < 1.0 {
            forge::install_hook!(base, frame_sync);
        }
    }
}
