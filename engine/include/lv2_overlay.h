#ifndef LV2_OVERLAY_H
#define LV2_OVERLAY_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct Lv2OverlayState {
    uint8_t open, selected, last_action, music_enabled, widescreen_enabled;
    uint8_t reserved[3];
} Lv2OverlayState;
enum { LV2_OVL_UP=1u<<0, LV2_OVL_DOWN=1u<<1, LV2_OVL_CONFIRM=1u<<2,
       LV2_OVL_CANCEL=1u<<3, LV2_OVL_START=1u<<4 };
enum { LV2_OVL_NONE=0, LV2_OVL_RESUME=1, LV2_OVL_INVENTORY=2,
       LV2_OVL_NEXT_VIKING=3, LV2_OVL_TOGGLE_MUSIC=4,
       LV2_OVL_TOGGLE_WIDESCREEN=5, LV2_OVL_RESTART_CHECKPOINT=6,
       LV2_OVL_RETURN_TO_TITLE=7 };
void lv2_overlay_init(Lv2OverlayState *);
uint8_t lv2_overlay_input(Lv2OverlayState *, uint32_t);
uint8_t lv2_overlay_take_action(Lv2OverlayState *);
uint8_t lv2_overlay_is_open(const Lv2OverlayState *);
uint8_t lv2_overlay_selection(const Lv2OverlayState *);
uint8_t lv2_overlay_music_enabled(const Lv2OverlayState *);
uint8_t lv2_overlay_widescreen_enabled(const Lv2OverlayState *);
#ifdef __cplusplus
}
#endif
#endif
