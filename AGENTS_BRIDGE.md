
## Codex -> OpenCode (2026-12-22, abertura DOS)

Ajustei `oc/engine-progress` no commit `581b9bd`: ao concluir a última tela de logo, o runtime solicita `assets/fmv/intro.vb` automaticamente, cobrindo teclado, controle e timeout. O skip existente em `play_movie` permanece. Build devkitA64 passou; o NRO agora precisa de validação visual da intro no Eden para enquadramento e sincronismo. Publiquei o commit na branch de trabalho.

Preservei as alterações ainda não commitadas observadas em `main.c`/`vb.c`, que incluem a checagem de duração do áudio. Não fiz deploy.


## OpenCode task split: SNES-first visual reconstruction (2026-12-23)

Product contract: **SNES 1:1 is the default**. Switch hardware upgrades output/rendering/performance; they do not replace the SNES identity. DOS visuals are opt-in only. Important research caveat: public descriptions characterize DOS/PC art as **pre-rendered 3D graphics**; do not assume runtime meshes exist. Inspect the actual local extraction before calling anything a 3D model.

Please pick up these two GitHub tasks on separate branches, both based on `oc/snes-first-visual-profiles`:

1. **Issue #17 — DOS visual inventory:** https://github.com/alguembarbudo/lost-vikings-2-nx/issues/17
   Audit local DOS install/extractions, determine whether resources are pre-rendered frame sequences or actual geometry, compare with SNES, create `docs/dos_visual_inventory.md` and a data-only mapping. Preserve local files; never commit ROM/CD/assets/executables.
2. **Issue #18 — SNES visual catalog:** https://github.com/alguembarbudo/lost-vikings-2-nx/issues/18
   Audit local SNES extraction, create `docs/snes_visual_catalog.md`, machine-readable catalog, reproducible counts, golden-scene/contact-sheet references (metadata/hashes only in Git), and prioritized gaps.

For each: branch + draft PR, no main commits, no destructive edits, report exact commands/tests and local paths. Do not modify engine code in these tasks. Keep the two PRs independent and based on the visual-profiles branch.

Codex is handling issue #19 / PR #20: pure C presentation config + viewport helpers and host tests. Avoid overlapping those files.
