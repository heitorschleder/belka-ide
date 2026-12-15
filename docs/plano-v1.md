# Plano de implementação da V1

Aprovado em 15/12/2026.

**Andamento (15/12/2026):** fases 1 a 3 entregues e integradas na janela principal; da fase 4, comentários e envio (agente ou PR) entregues. Faltam o Canal (depende da dúvida 2 do contexto), a janela Sobre com o logo (precisa do Qt Svg) e o teste de uso real com attach. O que a V1 faz está em `contexto-inicial.md`; aqui fica a ordem de construção e o modo de trabalho.

## Modo de trabalho

- **Um coordenador e quatro workers**, sessões de agente no herdr. O coordenador escreve os contratos (headers de interface, dados de exemplo, critério de pronto) e revisa; cada worker implementa um módulo pequeno e testável sozinho.
- **Uma worktree e uma branch por tarefa**, em `../belka-ide-wt/<tarefa>`. Worker não mexe no checkout principal.
- **Brief e entrega em arquivo**, em `coordenacao/` (fora do git). A entrega termina com a linha `FIM`.
- **Até a V1 funcionar, o merge é local**, feito pelo coordenador depois de revisar, sem PR. Depois da V1, o trabalho passa a entrar por PR.

## Fase 0: preparo

- Dependências (Ubuntu 24.04 / Mint 22): `cmake ninja-build qt6-base-dev libgit2-dev libvterm-dev`. Versões disponíveis lá: Qt 6.4.2, libgit2 1.7.2, libvterm 0.3.3; o código mira **Qt 6.4** como mínimo.
- KSyntaxHighlighting 6 não existe no apt do Ubuntu 24.04 (só o KF5, que é Qt 5). Decidir na fase 3: compilar do fonte pelo CMake ou usar um realçador próprio simples.
- Terminal: libvterm com desenho próprio. Licença do projeto: MIT.

## Fase 1: esqueleto (coordenador)

- `CMakeLists.txt` (C++20, Qt 6 Widgets), `src/{app,herdr,terminal,diff,git}`, `tests/` com Qt Test.
- Janela principal: barra superior, barra de ícones (Console, Git, Canal), três áreas vazias, barra de status; cores e fontes do contexto.
- CI no GitHub Actions compilando e testando no Linux.
- Headers de interface dos módulos da fase 2.

## Fase 2: módulos em paralelo

| Worker | Módulo | Pronto quando |
|---|---|---|
| 1 | Cliente do herdr: `QLocalSocket` em `~/.config/herdr/herdr.sock`, snapshot e `events.subscribe`, modelos de spaces e agentes | testes passam com JSON de exemplo genérico |
| 2 | Terminal: widget sobre libvterm com pty (`forkpty`), redimensionamento, teclado | demo abre `bash` e `herdr agent attach` |
| 3 | Git e diff (cálculo): libgit2 lista alterações da worktree (`base...HEAD` mais o sujo), trechos, diff por palavra | testes com repositório criado no próprio teste |
| 4 | Diff (tela): lado a lado com conectores curvos e rolagem sincronizada | demo mostra um diff de exemplo |

## Fase 3: integração

- Console: lateral de spaces e agentes, abas por agente, terminal anexado, linha laranja de agente bloqueado, "Revisar alterações".
- Git: lista de arquivos, troca de agente, "revisado", modo unificado.

## Fase 4: revisão

- Comentários pendentes; envio para o agente (`herdr agent prompt`) ou para o PR (`gh api`).
- Canal, depois de resolvida a dúvida 2 do contexto.

## Notas da execução

- O herdr atende uma requisição por conexão; o cliente abre uma conexão por snapshot.
- O scan de worktrees roda a cada 15 s e a cada snapshot. Num repositório grande leva ~2,5 s, porque calcula estatística de linha só para contar arquivos: otimizar com uma contagem barata.
- `BELKA_NO_ATTACH=1` desliga o attach (útil para testar sem tocar nas sessões reais); `--screenshot <arquivo>` com `BELKA_SCREENSHOT_DELAY_MS` grava a janela e sai.
