# Switch SNESRecomp bootstrap: initialization and ROM contract

Status: engineering contract / first integration slice. This document does not claim that the Switch runtime is initialized or that a ROM has been tested.

## Scope

Integrate the pinned SNESRecomp HLE runtime into the existing SDL2/libnx application without replacing the LVM2 investigation frontend yet. This slice ends after a ROM has been read, validated, and passed to the runtime initialization path. It does not execute a guest frame and does not implement PPU presentation, controller mapping, or APU delivery.

## Existing Switch frontend

`engine/source/main.c` is currently the only frontend. It initializes SDL2 video/audio/joystick, creates the window and renderer, then loads the exported LVM2 manifest and the project's sprite, VBV1, SFX, and music assets. The asset root is `sdmc:/switch/lost-vikings-2-nx` with `romfs:/` as a fallback.

The current `engine/Makefile` compiles every `.c` and `.cpp` directly in `engine/source`; adding a source file there automatically adds it to the target. It chooses the C++ linker if any C++ source exists. Runner sources are not currently part of this Makefile.

## ROM contract

- Keep the ROM separate from LVM2 and other exported assets.
- Initial SD location: `sdmc:/switch/lost-vikings-2-nx/rom/lost-vikings-2.sfc`.
- Do not add ROM bytes, hashes derived from a private ROM, or copyrighted assets to this public repository.
- The ROM must be opened as a file, checked for read/size failures, and validated before any machine initialization.
- The pinned framework revision `7ef57e08b7ee76b94eea613ae257972e8520067d` provides `snes_rom_identity_check_file(path, catalog, count, required_sha256, subject, help, facts, explain, explain_cap)`. Its verdict distinguishes OK, wrong dump, unknown dump, archive, and unreadable file. It strips a 512-byte copier header for digest calculation when the file size indicates one.
- The port must not accept an unknown image as verified. The supported dump's expected SHA-256 and any revision catalog must come from the project's private/local ROM configuration or an independently verified public source; they must not be guessed or copied from private operational notes.
- Do not pass an unchecked `size_t` to the runtime's `int` size parameter. Reject sizes above `INT_MAX` before conversion.

## Runtime initialization contract

At the pinned framework revision, `runner/src/common_cpu_infra.h` declares:

```c
Snes *SnesInit(const uint8 *data, int data_size);
void RtlRegisterGame(const RtlGameInfo *info);
```

`RtlGameInfo` is also declared there. The title must register its game info before `SnesInit`. The existing title's generated dispatch/module registration and beam-frame-driver registration must be completed before machine initialization; the isolated `core_batch` link result does not establish that those registrations are connected to the SDL2/libnx frontend.

The first integration implementation must identify and include the exact generated game-info / frame-driver objects from the local pinned build. It must not invent a generic `RtlGameInfo`, call desktop `snesrecomp_desktop_main()`, or pull in the desktop host wholesale.

## Lifecycle and failure behavior

1. Initialize libnx/SDL2 using the existing frontend's lifecycle.
2. Resolve the ROM path and emit a breadcrumb before opening it.
3. Validate the file identity; on any non-OK verdict, log the explanation and leave the existing LVM2 frontend operational.
4. Ensure the image length fits the runtime API's `int` parameter.
5. Register the exact title `RtlGameInfo` and any required generated module/frame-driver state.
6. Call `SnesInit(image, (int)size)`; treat NULL as failure.
7. Keep the ROM allocation alive for as long as the runtime requires it. Confirm ownership and teardown behavior against the pinned implementation before freeing it.
8. Do not call `RtlRunFrame` in this slice. On shutdown/failure, use only the pinned runtime's verified teardown API; do not guess a free function.

Breadcrumb milestones should distinguish: path resolution, file identity result, registration, SnesInit entry, SnesInit success/failure, and teardown. Never log ROM contents.

## Acceptance for this slice

- Existing LVM2 investigation mode still starts when no ROM is present.
- A valid, configured ROM is read and identity-checked before `SnesInit`.
- Missing, unreadable, archive, wrong, unknown, and oversized inputs fail closed with a useful log.
- The exact title game-info and generated dispatch/frame-driver registration are used.
- `SnesInit` success/failure is observable; no guest frame is run.
- No ROM, private hash, or proprietary asset is committed.

## Not in this slice

- `RtlDrawPpuFrame` / SDL2 texture presenter.
- Joy-Con to SNES joypad mapping.
- SDL2 audio callback and `RtlRenderAudio`.
- First guest frame or boot claim.
