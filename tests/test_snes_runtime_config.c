#include "snes_runtime_config.h"

#if defined(TEST_EXPECT_NATIVE)
#define EXPECTED_FRAME_W 256
#define EXPECTED_EXTRA_SPACE 0
#else
#define EXPECTED_FRAME_W 342
#define EXPECTED_EXTRA_SPACE 43
#endif

#if RT_FRAME_W != EXPECTED_FRAME_W
#error Unexpected SNES runtime framebuffer width
#endif
#if RT_EXTRA_SPACE != EXPECTED_EXTRA_SPACE
#error Unexpected SNES runtime extra-side-space value
#endif
#if RT_FRAME_H != 224
#error Unexpected SNES runtime framebuffer height
#endif
#if RT_WIDESCREEN_LAYER_MASK != 0x03
#error Unexpected default widescreen layer mask
#endif
#if RT_PPU_TRACE != 0
#error PPU trace must default to disabled
#endif
#if RT_PPU_TRACE_SCROLL != 0
#error PPU scroll trace must default to disabled
#endif
#if RT_PERF_TRACE != 1
#error Performance telemetry must default to enabled
#endif
#if RT_PERF_INTERVAL != 120
#error Performance telemetry interval must default to 120 frames
#endif

int main(void)
{
    return 0;
}
