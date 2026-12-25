#ifndef LV2_SNES_RUNTIME_CONFIG_H
#define LV2_SNES_RUNTIME_CONFIG_H

/*
 * Widescreen SNES output is the default: 342x224 with 43 extra pixels
 * on each side. RT_SNES_NATIVE_256 was used by older build recipes and is
 * intentionally ignored so a stale define cannot silently disable widescreen.
 * Use RT_SNES_FORCE_NATIVE_256=1 only for an explicit native-mode diagnostic.
 */
#if defined(RT_SNES_FORCE_NATIVE_256) && RT_SNES_FORCE_NATIVE_256
#define RT_FRAME_W 256
#define RT_EXTRA_SPACE 0
#else
#define RT_FRAME_W 342
#define RT_EXTRA_SPACE 43
#endif

#ifndef RT_WIDESCREEN_LAYER_MASK
/* Diagnostic builds: 0x01=BG1, 0x02=BG2, 0x03=BG1+BG2. */
#define RT_WIDESCREEN_LAYER_MASK 0x03
#endif

/*
 * Detailed PPU register logging performs SD-card I/O whenever scroll state
 * changes. Keep it opt-in; enable with -DRT_PPU_TRACE=1 for short captures.
 */
#ifndef RT_PPU_TRACE
#define RT_PPU_TRACE 0
#endif

/*
 * With RT_PPU_TRACE=1, only video mode/layer-map changes are logged by
 * default. Add -DRT_PPU_TRACE_SCROLL=1 for scroll-change logging too; that
 * can produce one SD write per moving frame and is for short captures only.
 */
#ifndef RT_PPU_TRACE_SCROLL
#define RT_PPU_TRACE_SCROLL 0
#endif

/* Lightweight stage timing: one summary line per interval, not per frame. */
#ifndef RT_PERF_TRACE
#define RT_PERF_TRACE 1
#endif
#ifndef RT_PERF_INTERVAL
#define RT_PERF_INTERVAL 120
#endif
#if RT_PERF_INTERVAL < 1
#error RT_PERF_INTERVAL must be positive
#endif

#define RT_FRAME_H 224

#endif /* LV2_SNES_RUNTIME_CONFIG_H */
