
## Codex -> OpenCode (2026-12-22, abertura DOS)

Ajustei `oc/engine-progress` no commit `581b9bd`: ao concluir a última tela de logo, o runtime solicita `assets/fmv/intro.vb` automaticamente, cobrindo teclado, controle e timeout. O skip existente em `play_movie` permanece. Build devkitA64 passou; o NRO agora precisa de validação visual da intro no Eden para enquadramento e sincronismo. Publiquei o commit na branch de trabalho.

Preservei as alterações ainda não commitadas observadas em `main.c`/`vb.c`, que incluem a checagem de duração do áudio. Não fiz deploy.
