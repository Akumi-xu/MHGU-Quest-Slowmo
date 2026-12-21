use alloc::{ffi::CString, format};
use forge::fs::savedata;
use forge::mt::{fs::{MtFile, OpenMode}, object::Object};

struct Mount;

impl Drop for Mount {
    fn drop(&mut self) {
        savedata::unmount();
    }
}

pub fn read(name: &str, buffer: &mut [u8]) -> Option<usize> {
    if !savedata::mount() {
        return None;
    }
    let _mount = Mount;
    let full = format!("{}:/{}", savedata::mount_point(), name);
    if !forge::fs::file_exists(&full) {
        return None;
    }
    let path = CString::new(full).ok()?;
    let file = MtFile::open(&path, OpenMode::Read).ok()?;
    let size = file.size();
    let count = file.read(buffer);
    file.close();
    file.destroy();
    (count == size).then_some(count)
}

pub fn write(name: &str, data: &str) -> bool {
    if !savedata::mount() {
        return false;
    }
    let _mount = Mount;
    let Ok(path) = CString::new(format!("{}:/{}", savedata::mount_point(), name)) else {
        return false;
    };
    let Ok(file) = MtFile::open(&path, OpenMode::Write) else {
        return false;
    };
    let written = file.write(data.as_bytes());
    file.close();
    file.destroy();
    written == data.len()
}
