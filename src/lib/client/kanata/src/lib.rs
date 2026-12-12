// SPDX-FileCopyrightText: (C) 2026 Seamline contributors
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception

use kanata_state_machine::{
    Kanata, ValidatedArgs,
    oskbd::{InputEvent, KeyEvent, KeyValue},
};
use std::ffi::{CStr, c_char, c_void};
use std::panic::{AssertUnwindSafe, catch_unwind};
use std::sync::mpsc::{self, Receiver};

pub struct Keyboard {
    engine: Kanata,
    output: Receiver<InputEvent>,
    pressed: [bool; 256],
}

impl Keyboard {
    fn load(path: &str) -> Option<Self> {
        let mut engine = Kanata::new(&ValidatedArgs {
            paths: vec![path.into()],
            nodelay: true,
        })
        .ok()?;
        let (tx, output) = mpsc::channel();
        engine.kbd_out.tx_kout = Some(tx);
        Some(Self {
            engine,
            output,
            pressed: [false; 256],
        })
    }

    // A usage of zero advances tap-holds and sequences without pressing a key.
    fn step(&mut self, usage: u8, down: bool, elapsed: u16) -> Option<bool> {
        if elapsed > 0 {
            self.engine.tick_ms(elapsed.into(), &None).ok()?;
        }
        if usage != 0 {
            let held = &mut self.pressed[usize::from(usage)];
            if down || *held {
                let mut event = KeyEvent::try_from(InputEvent {
                    page: 7,
                    code: usage.into(),
                    value: down.into(),
                })
                .ok()?;
                if down && *held {
                    event.value = KeyValue::Repeat;
                }
                *held = down;
                self.engine.handle_input_event(&event).ok()?;
                self.engine.tick_ms(1, &None).ok()?;
            }
        }
        Some(self.engine.can_block_update_idle_waiting(elapsed))
    }
}

// All calls are serialized on the Seamline event thread. No Rust unwind crosses the ABI.
/// # Safety
/// path must be a NUL-terminated local UTF-8 config path.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn seamline_kanata_open(path: *const c_char) -> *mut Keyboard {
    catch_unwind(|| {
        let path = unsafe { CStr::from_ptr(path) }.to_str().ok()?;
        Keyboard::load(path).map(|k| Box::into_raw(Box::new(k)))
    })
    .ok()
    .flatten()
    .unwrap_or(std::ptr::null_mut())
}

/// # Safety
/// The caller owns a live, exclusive keyboard. The callback is synchronous and must not reenter.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn seamline_kanata_step(
    keyboard: *mut Keyboard,
    usage: u8,
    down: bool,
    elapsed: u16,
    context: *mut c_void,
    emit: extern "C" fn(*mut c_void, u8, bool),
) -> i32 {
    catch_unwind(AssertUnwindSafe(|| {
        let keyboard = unsafe { &mut *keyboard };
        let idle = keyboard.step(usage, down, elapsed)?;
        for event in keyboard.output.try_iter() {
            if event.page == 7 && event.code <= 255 {
                emit(context, event.code as u8, event.value != 0);
            }
        }
        Some(i32::from(idle))
    }))
    .ok()
    .flatten()
    .unwrap_or(-1)
}

/// # Safety
/// keyboard was returned by open and must not be used after this call.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn seamline_kanata_close(keyboard: *mut Keyboard) {
    if !keyboard.is_null() {
        let _ = catch_unwind(AssertUnwindSafe(|| {
            drop(unsafe { Box::from_raw(keyboard) })
        }));
    }
}
