# Protocolo do `belka-server`

Versão 1, de 16/12/2026. Contrato da fase A da V2 (`plano-v2.md`). Mudança aqui exige mudar os dois lados e os testes no mesmo commit.

## Socket

- Unix socket em `$XDG_RUNTIME_DIR/belka/belka.sock`; sem `XDG_RUNTIME_DIR`, `~/.local/state/belka/belka.sock`; no macOS, `~/Library/Application Support/belka/belka.sock`. A variável `BELKA_SOCKET_PATH` sobrepõe tudo (testes usam uma pasta temporária).
- Pasta criada com permissão `0700`. Só o próprio usuário conecta.
- Trava de instância única: `belka.lock` na mesma pasta (`QLockFile`).

## Dois modos de conexão

Toda conexão começa em **modo controle**. Uma conexão vira **modo terminal** depois de um `terminal.attach` bem-sucedido e não volta.

### Modo controle

- Cada mensagem é um objeto JSON numa linha terminada em `\n` (UTF-8, sem `\n` dentro).
- Requisição: `{"id": 7, "method": "space.create", "params": {...}}`. O `id` é inteiro escolhido pelo cliente.
- Resposta: `{"id": 7, "result": {...}}` ou `{"id": 7, "error": {"code": "not_found", "message": "..."}}`.
- Evento (só depois de `events.subscribe`): `{"event": "terminal.status_changed", "data": {...}}`, sem `id`.
- A conexão fica aberta; várias requisições podem estar em andamento (respostas podem chegar fora de ordem).

### Modo terminal

- Depois da resposta de `terminal.attach`, a conexão passa a carregar **bytes crus**: o que o servidor manda é saída do terminal; o que o cliente manda é entrada (teclado, colar).
- O primeiro bloco que o servidor manda é o **redesenho** (ver *Redesenho*), depois o fluxo ao vivo.
- Redimensionar vai por outra conexão em modo controle (`terminal.resize`).
- Fechar a conexão desanexa; o terminal continua vivo.

## Códigos de erro

`bad_request`, `not_found`, `forbidden`, `agent_blocked` (prompt para agente bloqueado, decisão 4), `already_exists`, `spawn_failed`, `internal`.

## Tipos

```json
Space    { "id": "s1", "name": "demo-app", "cwd": "/home/user/src/demo-app", "order": 0 }
Terminal { "id": "t3", "spaceId": "s1", "name": "claude", "cwd": "/home/user/src/demo-app",
           "foregroundCwd": "/home/user/src/demo-app/sub" | null,
           "cols": 120, "rows": 40, "alive": true, "exitCode": null,
           "agent": "claude" | null, "status": "idle" | "working" | "blocked" | "done" | "unknown",
           "agentSession": "uuid" | null, "title": "texto da janela do terminal", "order": 0 }
```

- Ids são gerados pelo servidor (`s<n>`, `t<n>`) e nunca reaproveitados, mesmo depois de reiniciar (o contador fica no banco).
- `agent` é `null` em terminal de shell; vira `"claude"` quando a detecção acha o Claude Code em primeiro plano.
- `status` é `"unknown"` quando `agent` é `null`.
- `foregroundCwd` é a pasta atual do processo em primeiro plano (muda com `cd`); `cwd` é a pasta em que o terminal foi criado. A janela usa `foregroundCwd` quando houver.
- `alive: false` quando o processo do terminal terminou (fica na lista até ser fechado, com `exitCode`).

## Métodos

| Método | params | result |
|---|---|---|
| `server.info` | — | `{ "version": "0.2.0", "protocol": 1, "pid": 1234 }` |
| `server.shutdown` | — | `{}`; encerra todos os terminais e o servidor |
| `state.snapshot` | — | `{ "spaces": [Space], "terminals": [Terminal] }` |
| `events.subscribe` | — | `{}`; a partir daí a conexão recebe eventos |
| `space.create` | `{ "name", "cwd" }` | `Space` |
| `space.rename` | `{ "spaceId", "name" }` | `Space` |
| `space.configure` | `{ "spaceId", "worktreePatterns": [string] }` | `Space` |
| `space.close` | `{ "spaceId" }` | `{}`; encerra os terminais dele |
| `terminal.create` | `{ "spaceId", "name"?, "cwd"?, "command"?: ["claude"], "cols", "rows" }` | `Terminal`; sem `command`, abre o shell do usuário (`$SHELL`); sem `cwd`, a do space |
| `terminal.rename` | `{ "terminalId", "name" }` | `Terminal` |
| `terminal.close` | `{ "terminalId" }` | `{}`; manda SIGHUP ao processo e remove |
| `terminal.resize` | `{ "terminalId", "cols", "rows" }` | `{}` |
| `terminal.attach` | `{ "terminalId" }` | `{ "terminal": Terminal }`; a conexão vira modo terminal |
| `terminal.restart` | `{ "terminalId", "resume"?: false, "cols", "rows" }` | `Terminal`; reabre um terminal com `alive: false` no mesmo id, com o mesmo comando; com `resume` e `agentSession`, roda `claude --resume <sessão>` |
| `terminal.read` | `{ "terminalId", "lines"?: 50 }` | `{ "text": "..." }`; texto da tela, sem cor |
| `agent.prompt` | `{ "terminalId", "text" }` | `{}`; escreve o texto e Enter; `agent_blocked` se o status for `blocked`; `bad_request` se não for agente |
| `agent.report` | `{ "terminalId", "status", "agentSession"? }` | `{}`; usado pelos hooks (ver *Hooks*) |

## Eventos

| Evento | data |
|---|---|
| `space.created`, `space.updated` | `Space` |
| `space.closed` | `{ "spaceId" }` |
| `terminal.created`, `terminal.updated` | `Terminal` (nome, título, agente, `alive`, `exitCode`) |
| `terminal.closed` | `{ "terminalId", "spaceId" }` |
| `terminal.status_changed` | `{ "terminalId", "status", "agent" }` |

O cliente faz um `state.snapshot` ao conectar e depois aplica os eventos.

## Redesenho

Ao anexar, o servidor manda bytes que, aplicados num terminal limpo do mesmo tamanho, reproduzem a tela atual:

1. Tela principal: `ESC[?1049h ESC[?1049l` (o `?1049l` sozinho, num terminal que já está na principal, apaga o fundo com a cor padrão errada); tela alternativa: `ESC[?1049h`. Depois `ESC[H ESC[2J`.
2. As últimas até 1000 linhas do scrollback, depois as linhas da tela, cada célula com SGR de cor (256 cores ou RGB) e atributos (negrito, itálico, sublinhado, inverso) só quando mudam; `\r\n` entre linhas.
3. Posição do cursor (`ESC[<row>;<col>H`), visibilidade (`ESC[?25h`/`l`) e modos que o programa ativou e que importam para a janela: teclado de aplicação (`ESC[?1h`), colar entre colchetes (`ESC[?2004h`), relato de mouse (`ESC[?1000h`/`1002h`/`1006h`).

## Pastas de worktree do space

Decidido em 16/12/2026. `Space.worktreePatterns` é uma lista de padrões glob relativos ao `cwd` do space (ex.: `.worktrees/*/*`, `../belka-ide-wt/*`) que dizem onde ficam as worktrees dos agentes daquele space. A aba Git lista essas worktrees. Lista vazia: a janela procura sozinha (`.worktrees/*/*`, `.worktrees/*`, `../<nome-da-pasta>-wt/*` e o `git worktree list` de cada repositório achado na pasta e nos padrões). Mudar pelo `space.configure` (só a janela; agente identificado recebe `forbidden`), que emite `space.updated`.

## Escopo por space

Decidido em 16/12/2026: um agente só fala com agentes do próprio space. É uma barreira contra erro e contra instrução maliciosa lida pelo agente (um agente comprometido num projeto não alcança os de outro), não uma segurança contra processos do mesmo usuário.

- Cada terminal recebe no ambiente `BELKA_TERMINAL_TOKEN`, um segredo aleatório (32 bytes, hex) gerado pelo servidor ao iniciar o processo e guardado só em memória.
- Uma conexão de controle pode mandar `session.identify` `{ "token" }` (resposta `{ "terminalId", "spaceId" }`; token inválido → `forbidden`). A partir daí a conexão fica **restrita ao space desse terminal**:
  - `state.snapshot` e os eventos só trazem o próprio space e os terminais dele;
  - `terminal.read`, `terminal.attach`, `terminal.resize`, `agent.prompt` e `terminal.rename` em terminal de outro space → `forbidden`;
  - `space.*`, `terminal.create`, `terminal.close`, `terminal.restart` e `server.shutdown` → `forbidden` (criar, fechar e encerrar é da pessoa, pela janela);
  - `agent.report` só vale para o próprio terminal.
- Conexão sem `session.identify` (a janela) tem acesso total.
- `belka-server report` manda `session.identify` com `BELKA_TERMINAL_TOKEN` antes do `agent.report`.
- Exceção futura, se precisar: opção por space "pode falar com: X", desligada por padrão.
- O MCP da V3 segue a mesma regra.

## Hooks

- Todo terminal recebe no ambiente `BELKA_TERMINAL_ID=t3`, `BELKA_TERMINAL_TOKEN` e `BELKA_SOCKET_PATH`.
- O executável `belka-server report --status <idle|working|blocked|done> [--session <id>]` lê essas variáveis e chama `agent.report`. Serve para os hooks do Claude Code (`Notification` → `blocked`, `Stop` → `done`, `UserPromptSubmit` → `working`, `SessionStart` → `--session`).
- Relato de hook vale mais que a leitura da tela por 30 s; depois disso a detecção volta a mandar.

## Persistência

SQLite em `~/.local/share/belka/belka.db` (macOS: `~/Library/Application Support/belka/belka.db`), modo WAL. `BELKA_DATA_DIR` sobrepõe (testes). Tabelas: `meta(key, value)` com `schema_version` e contadores de id; `spaces(id, name, cwd, worktree_patterns_json, ord)`; `terminals(id, space_id, name, cwd, command_json, agent, agent_session, ord)`. Ao subir, o servidor recria os spaces e lista os terminais do banco como `alive: false`; a janela oferece reabrir e, para agente com `agentSession`, retomar com `claude --resume <sessão>`.
