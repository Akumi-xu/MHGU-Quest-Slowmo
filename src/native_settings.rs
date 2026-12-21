use core::ffi::{CStr, c_char};

pub const COUNT: u32 = 0;
pub const DESCRIBE: u32 = 1;
pub const READ: u32 = 2;
pub const WRITE: u32 = 3;
pub const CAPTION: u32 = 4;
#[allow(dead_code)]
pub const BOOL: u32 = 4;

#[repr(C)]
pub struct Setting {
    label: *const c_char,
    unit: *const c_char,
    pub min: i32,
    pub max: i32,
    step: i32,
    format: u32,
}

// The raw pointers refer only to immutable strings with static lifetime.
unsafe impl Sync for Setting {}

impl Setting {
    pub const fn new(label: &'static CStr, unit: &'static CStr, min: i32, max: i32,
        step: i32, format: u32) -> Self
    {
        Self { label: label.as_ptr(), unit: unit.as_ptr(), min, max, step, format }
    }
}
