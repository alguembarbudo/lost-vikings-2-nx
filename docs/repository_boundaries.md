# Repository boundaries and migration plan

## Repository roles

| Repository | Visibility | Responsibility |
|---|---|---|
| `lost-vikings-2-nx` | Public | Nintendo Switch source, frontend, build tooling, tests, CI, and redistributable documentation. No ROM or game assets. |
| `lost-vikings-2-assets` | Private | Original game files, extracted assets, local manifests, and other non-redistributable working material. |
| `lost-vikings-2-snesrecomp-windows` | Private initially | Windows SNESRecomp runtime, generated sources, host frontend, and ROM-specific configuration. Revisit visibility only after license and redistribution review. |

## Public repository rules

- Never commit ROM images, extracted graphics/audio/video, proprietary game data, or generated binaries.
- Never make public CI authenticate to or download from the private assets repository.
- Public CI must build only from public, redistributable inputs. Asset-dependent runtime tests belong to local workflows or private infrastructure.
- Keep ROM identity/configuration, local paths, checksums used for local identification, and private logs out of public commits, issues, PRs, and CI logs.
- Do not copy coordination bridges or private handoff logs into this repository.

## Migration procedure

1. Freeze writes while classifying the current repository and all branches.
2. Inventory tracked files, ignored files, Git LFS objects, releases, Actions artifacts, caches, and branch/tag history. Do not assume the default branch is the whole exposure surface.
3. Create the private assets repository and transfer game files there without publishing them.
4. Create the private Windows runtime repository. Keep it private pending review of the SNESRecomp PolyForm Noncommercial terms, generated-code licensing, and ROM-specific configuration.
5. Build clean public history from an allowlisted source tree. Do not mirror the existing repository history wholesale: branches may contain coordination notes or other local operational information.
6. Scan the proposed public tree and full proposed history for ROMs, assets, generated binaries, local paths, credentials, and ROM-identifying configuration.
7. Re-establish public CI without credentials or dependencies on private assets.
8. Only after private copies and backups are verified, remove exposed public branches and purge sensitive objects from reachable and cached history as appropriate. Deleting a branch or replacing a file does not erase old commits, forks, caches, or already-created copies.
9. Rotate any credentials if an actual credential was exposed. Do not assume that a path or checksum is itself a credential.

## SNESRecomp Switch status

The reported ARM64 syntax-check success for the runtime core is a compile-stage result, not proof of a linked NRO, boot, first frame, or gameplay. Continue isolating the core from the SDL3 desktop runner and validate those gates independently. Preserve the existing SDL2/libnx frontend until an integration boundary is demonstrated.

## Coordination

Use a private coordination channel for local build logs and OpenCode handoffs. Public documentation should contain only reproducible, redistributable technical information.
