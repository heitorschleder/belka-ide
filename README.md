<p align="center"><img src="assets/logo-orbita.svg" alt="Belka IDE" width="200"></p>

# Belka IDE

IDE leve em Qt 6/C++ para acompanhar agentes de código e revisar o diff de cada um.

## Status

Em uso diário pelo autor, ainda sem release. Console, Git e revisão funcionam; o servidor próprio de terminais (V2) já é o padrão, com o herdr como opção. O Canal ainda não. Próximos passos em [`docs/proximas-features.md`](docs/proximas-features.md).

## O que é

Quem trabalha com agentes de código costuma usar o [herdr](https://herdr.dev) para acompanhar vários deles ao mesmo tempo: cada agente roda num pane, e o herdr mostra se está trabalhando, bloqueado, concluído ou ocioso. Esse acompanhamento funciona bem, mas revisar o que cada agente produziu obriga a sair para outra ferramenta, como o VS Code ou a página do pull request no GitHub.

A Belka IDE junta as duas coisas na mesma janela: o estado dos agentes, vindo do próprio servidor da Belka (ou do herdr), e a revisão de código no estilo do IntelliJ, com a lista de alterações e o diff lado a lado.

O nome vem da cachorrinha Belka, que foi à órbita em 1960 e voltou viva. A metáfora é a mesma: os agentes saem para trabalhar e voltam com o resultado para revisão.

## O que já tem

- **Console:** árvore de spaces com os terminais e agentes de cada um (estado ao vivo: trabalhando, bloqueado, concluído), abas por terminal e o terminal ocupando a área principal. Criar e renomear spaces e terminais, reabrir um terminal parado e retomar a sessão do Claude Code.
- **Terminal próprio** sobre libvterm: copiar ao selecionar, links clicáveis, rolagem do histórico, fontes JetBrains Mono e Inter embutidas.
- **Servidor de terminais** (`belka-server`): sobe sozinho, mantém os terminais vivos com a janela fechada, detecta o Claude Code e o estado dele, guarda spaces e terminais em SQLite. Importa as sessões do herdr.
- **Git:** árvore de alterações de cada worktree do agente, diff lado a lado no estilo do IntelliJ (conectores, destaque por palavra, realce de sintaxe) ou unificado, e "revisado" por arquivo.
- **Revisão:** comentários por linha, enviados ao agente (como prompt) ou ao pull request (comentários inline pelo `gh`).
- **Quadro:** mural de post-its por space e um quadro Geral, para lembretes de bater o olho (não é kanban). Marcar como feito remove o post-it, com desfazer. Os agentes escrevem nele pelo MCP da Belka (`belka-mcp`), só no quadro do próprio space; configuração em Configurações → Agentes e MCP.
- **Moldura:** janela sem barra do sistema, contadores de agentes por estado, três tamanhos de fonte, tela de abertura.
- **Plataformas:** Linux (AppImage) e macOS (`.dmg` sem assinatura).

## Princípios

- Os terminais vivem no servidor da Belka (ou no herdr, se você preferir): fechar a janela não encerra nenhum agente.
- A IDE nunca aprova um diálogo de permissão de agente. Quem responde é a pessoa, no próprio terminal.
- A revisão é feita por worktree do agente, não pelo checkout principal.
- Comentário de revisão fica pendente até ser enviado, para o agente ou para o PR.

## Stack

- Qt 6 Widgets, C++20 e CMake.
- `belka-server`, o servidor de terminais, em Qt Core, com SQLite (driver `QSQLITE`) para guardar spaces e terminais.
- libgit2 para ler as alterações.
- realce de sintaxe próprio para as cores do código.
- CLI `gh` para falar com o GitHub.
- libvterm para o terminal, com desenho próprio.

## Requisitos

- Linux (Ubuntu 24.04 e derivados primeiro) e macOS (Apple Silicon).
- Opcional: herdr 0.9.5 ou superior, disponível em https://herdr.dev, se você quiser usar o herdr no lugar do servidor da Belka.

## Instalar

O jeito mais simples é o AppImage, publicado na página de releases do GitHub:

1. Baixe `Belka_IDE-x86_64.AppImage`.
2. Dê permissão de execução e rode:

```
chmod +x Belka_IDE-x86_64.AppImage
./Belka_IDE-x86_64.AppImage
```

O `belka-server` vem junto, no mesmo pacote, e sobe sozinho quando a IDE abre.

## macOS

Baixe `Belka_IDE-macos-arm64.dmg` na página de releases, abra-o e arraste o Belka IDE para a pasta Aplicativos.

O app não é assinado (o projeto não tem conta de desenvolvedor Apple). Na primeira vez, abra-o com o botão direito sobre o ícone e escolha **Abrir**. Se o macOS ainda bloquear, rode no Terminal:

```
xattr -dr com.apple.quarantine "/Applications/Belka IDE.app"
```

O `belka-server` já vem dentro do app, em `Contents/MacOS`, e sobe sozinho quando a IDE abre. O herdr é opcional: instale-o em https://herdr.dev se quiser usá-lo.

Para compilar no macOS, use os mesmos scripts (dependências pelo Homebrew):

```
scripts/install-deps.sh --yes
scripts/build.sh
scripts/run.sh
```

## Compilar do código

Instale as dependências de build (no Ubuntu 24.04 e derivados, use `--yes` para instalar pelo apt; sem ele, o script só mostra o comando):

```
scripts/install-deps.sh
```

Depois compile e rode:

```
scripts/build.sh            # release (padrão); use --debug para depuração
scripts/run.sh              # compila se preciso e abre a IDE
```

Os testes ficam em `ctest --test-dir build --output-on-failure`.

## Servidor de terminais

A Belka traz o próprio servidor, o `belka-server`. Ele mantém os terminais vivos mesmo com a janela fechada: ao abrir a IDE de novo, os agentes continuam onde estavam. A janela inicia o servidor quando ele não responde, e a trava de instância única garante que só exista um.

- Socket: `$XDG_RUNTIME_DIR/belka/belka.sock` (no macOS, `~/Library/Application Support/belka/belka.sock`). A variável `BELKA_SOCKET_PATH` troca o caminho.
- Banco e log: `~/.local/share/belka/belka.db` e `~/.local/share/belka/server.log` (no macOS, `~/Library/Application Support/belka/`). A variável `BELKA_DATA_DIR` troca a pasta.
- Para encerrar o servidor, use Configurações → Encerrar servidor. Isso encerra todos os terminais e, com eles, os agentes, então a janela pede confirmação.

### Importar do herdr

O herdr é opcional. Em Configurações → Servidor de terminais, escolha o herdr no lugar da Belka, ou use "Importar do herdr…" para criar na Belka os spaces que já existem no herdr.

`BELKA_BACKEND=herdr` força o uso do herdr na linha de comando. `scripts/run.sh` só avisa quando esse backend está escolhido e o herdr não está instalado.

### Hooks do Claude Code (opcional)

Sem hooks, a Belka descobre o estado do agente lendo a tela do terminal. Com os hooks abaixo, o próprio Claude Code avisa a Belka quando o agente pede permissão, termina ou volta a trabalhar, e esse aviso é mais preciso. Adicione em `~/.claude/settings.json`:

```json
{
  "hooks": {
    "Notification": [
      { "hooks": [ { "type": "command", "command": "belka-server report --status blocked" } ] }
    ],
    "Stop": [
      { "hooks": [ { "type": "command", "command": "belka-server report --status done" } ] }
    ],
    "UserPromptSubmit": [
      { "hooks": [ { "type": "command", "command": "belka-server report --status working" } ] }
    ]
  }
}
```

Se o `belka-server` não estiver no `PATH`, use o caminho completo do executável no lugar de `belka-server`. Os hooks rodam dentro dos terminais da Belka, que já recebem `BELKA_TERMINAL_ID` e `BELKA_SOCKET_PATH`. Fora da Belka não há servidor para avisar.

## Documentação

O contexto das decisões de design está em [docs/contexto-inicial.md](docs/contexto-inicial.md).

## Aviso

A Belka IDE é um projeto independente, sem ligação oficial com o herdr.

## Fontes

A interface e o terminal usam duas fontes livres, embutidas no app:

- [JetBrains Mono](https://github.com/JetBrains/JetBrainsMono), de JetBrains, sob a SIL Open Font License 1.1 (`resources/fonts/OFL-JetBrainsMono.txt`).
- [Inter](https://github.com/rsms/inter), de The Inter Project Authors, sob a SIL Open Font License 1.1 (`resources/fonts/OFL-Inter.txt`).

## Licença

MIT. Veja [LICENSE](LICENSE).
