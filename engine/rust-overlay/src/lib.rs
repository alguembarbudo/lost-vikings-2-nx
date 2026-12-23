#![cfg_attr(not(test), no_std)]

//! Allocation-free in-game overlay state machine.
//! SDL2 rendering and Switch input polling remain in the C host.

#[cfg(not(test))]
use core::panic::PanicInfo;

pub const BUTTON_UP: u32 = 1 << 0;
pub const BUTTON_DOWN: u32 = 1 << 1;
pub const BUTTON_CONFIRM: u32 = 1 << 2;
pub const BUTTON_CANCEL: u32 = 1 << 3;
pub const BUTTON_START: u32 = 1 << 4;

pub const ACTION_NONE: u8 = 0;
pub const ACTION_RESUME: u8 = 1;
pub const ACTION_INVENTORY: u8 = 2;
pub const ACTION_NEXT_VIKING: u8 = 3;
pub const ACTION_TOGGLE_MUSIC: u8 = 4;
pub const ACTION_TOGGLE_WIDESCREEN: u8 = 5;
pub const ACTION_RESTART_CHECKPOINT: u8 = 6;
pub const ACTION_RETURN_TO_TITLE: u8 = 7;
pub const MENU_ITEMS: u8 = 7;

#[repr(C)]
#[derive(Clone, Copy)]
pub struct OverlayState {
    pub open: u8,
    pub selected: u8,
    pub last_action: u8,
    pub music_enabled: u8,
    pub widescreen_enabled: u8,
    pub reserved: [u8; 3],
}

impl OverlayState {
    const fn initial() -> Self {
        Self { open: 0, selected: 0, last_action: 0,
               music_enabled: 1, widescreen_enabled: 1, reserved: [0; 3] }
    }

    fn activate(&mut self) {
        self.last_action = match self.selected {
            0 => { self.open = 0; ACTION_RESUME }
            1 => { self.open = 0; ACTION_INVENTORY }
            2 => ACTION_NEXT_VIKING,
            3 => { self.music_enabled ^= 1; ACTION_TOGGLE_MUSIC }
            4 => { self.widescreen_enabled ^= 1; ACTION_TOGGLE_WIDESCREEN }
            5 => { self.open = 0; ACTION_RESTART_CHECKPOINT }
            6 => { self.open = 0; ACTION_RETURN_TO_TITLE }
            _ => ACTION_NONE,
        };
    }
}

#[cfg(not(test))]
#[panic_handler]
fn panic(_info: &PanicInfo) -> ! { loop {} }

#[no_mangle]
pub extern "C" fn lv2_overlay_init(state: *mut OverlayState) {
    if !state.is_null() { unsafe { *state = OverlayState::initial() }; }
}

/// Process one normalized button-down edge bitmask. Returns a pending action ID.
#[no_mangle]
pub extern "C" fn lv2_overlay_input(state: *mut OverlayState, buttons: u32) -> u8 {
    if state.is_null() { return ACTION_NONE; }
    let state = unsafe { &mut *state };

    if buttons & BUTTON_START != 0 {
        state.open ^= 1;
        state.last_action = ACTION_NONE;
        return ACTION_NONE;
    }
    if state.open == 0 { return ACTION_NONE; }

    if buttons & BUTTON_CANCEL != 0 {
        state.open = 0;
        state.last_action = ACTION_RESUME;
    } else if buttons & BUTTON_UP != 0 {
        state.selected = if state.selected == 0 { MENU_ITEMS - 1 } else { state.selected - 1 };
    } else if buttons & BUTTON_DOWN != 0 {
        state.selected = (state.selected + 1) % MENU_ITEMS;
    } else if buttons & BUTTON_CONFIRM != 0 {
        state.activate();
    }
    state.last_action
}

#[no_mangle]
pub extern "C" fn lv2_overlay_take_action(state: *mut OverlayState) -> u8 {
    if state.is_null() { return ACTION_NONE; }
    let state = unsafe { &mut *state };
    let action = state.last_action;
    state.last_action = ACTION_NONE;
    action
}

#[no_mangle]
pub extern "C" fn lv2_overlay_is_open(state: *const OverlayState) -> u8 {
    if state.is_null() { 0 } else { unsafe { (*state).open } }
}
#[no_mangle]
pub extern "C" fn lv2_overlay_selection(state: *const OverlayState) -> u8 {
    if state.is_null() { 0 } else { unsafe { (*state).selected } }
}
#[no_mangle]
pub extern "C" fn lv2_overlay_music_enabled(state: *const OverlayState) -> u8 {
    if state.is_null() { 0 } else { unsafe { (*state).music_enabled } }
}
#[no_mangle]
pub extern "C" fn lv2_overlay_widescreen_enabled(state: *const OverlayState) -> u8 {
    if state.is_null() { 0 } else { unsafe { (*state).widescreen_enabled } }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn opens_navigates_and_wraps() {
        let mut s = OverlayState::initial();
        lv2_overlay_input(&mut s, BUTTON_START);
        assert_eq!(s.open, 1);
        lv2_overlay_input(&mut s, BUTTON_UP);
        assert_eq!(s.selected, MENU_ITEMS - 1);
        lv2_overlay_input(&mut s, BUTTON_DOWN);
        assert_eq!(s.selected, 0);
    }
    #[test]
    fn toggles_are_edge_triggered() {
        let mut s = OverlayState::initial();
        s.open = 1; s.selected = 3;
        assert_eq!(lv2_overlay_input(&mut s, BUTTON_CONFIRM), ACTION_TOGGLE_MUSIC);
        assert_eq!(s.music_enabled, 0);
        assert_eq!(lv2_overlay_take_action(&mut s), ACTION_TOGGLE_MUSIC);
        assert_eq!(lv2_overlay_take_action(&mut s), ACTION_NONE);
    }
    #[test]
    fn cancel_resumes_and_closes() {
        let mut s = OverlayState::initial(); s.open = 1;
        assert_eq!(lv2_overlay_input(&mut s, BUTTON_CANCEL), ACTION_RESUME);
        assert_eq!(s.open, 0);
    }
}
