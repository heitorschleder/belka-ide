# Worktree informada pelo agente (MCP)

Combinado em 16/12/2026. Até aqui a janela descobria sozinha onde cada agente trabalhava (pasta do terminal e varredura das worktrees do space), o que errava e custava CPU.

## Decisões

- **O agente informa** pelo MCP a worktree em que está trabalhando (`set_worktree`) e tira quando termina (`clear_worktree`). Pode haver mais de uma por agente.
- **Sem reserva automática:** a janela não descobre mais worktrees nem usa a pasta do terminal para a revisão. Space sem worktree informada mostra, na tela Git, uma mensagem lembrando o comando do MCP. Isso também tira a varredura de pastas que ninguém está revisando.
- A varredura de alterações (contagem de arquivos, ícone do Git, linha "N arquivos alterados" no console) cobre só as worktrees informadas.
- A pessoa também pode adicionar e remover uma worktree de um agente pela tela Git.
- Fica no `belka-server` (SQLite) e sobrevive à janela fechada; fechar o terminal apaga as worktrees dele; fechar o space, também.
- Backend sem suporte (herdr): a tela Git mostra que a revisão precisa do servidor da Belka.

## Protocolo

| Método | Parâmetros | Resposta |
|---|---|---|
| `worktree.list` | `{ "spaceId" }` | `{ "worktrees": [AgentWorktree] }` |
| `worktree.set` | `{ "terminalId", "path", "base"? }` | `{ "worktrees": [...] }` do terminal; `path` tem de ser absoluto e um repositório git (`bad_request` se não for); repetir o mesmo `path` atualiza a `base` |
| `worktree.clear` | `{ "terminalId", "path" }` | `{ "worktrees": [...] }` do terminal |

Evento: `worktree.changed { spaceId }` a cada mudança. `AgentWorktree`: `terminalId`, `spaceId`, `path` (canônico), `base` (vazio = a janela descobre a base como hoje), `createdAt`.

Escopo: conexão identificada só mexe no próprio terminal (`forbidden` para outro `terminalId`) e lista só o próprio space. Janela: acesso total.

## MCP

`set_worktree(path, base?)`, `clear_worktree(path)`, `list_worktrees` (as do próprio terminal). As `instructions` pedem: ao criar ou entrar numa worktree para trabalhar, chame `set_worktree`; ao terminar ou abandonar, `clear_worktree`.

## Contrato no código

`protocol::AgentWorktree` em `src/protocol/protocol.h`; no `AgentBackend`: `supportsAgentWorktrees`, `listAgentWorktrees`, `setAgentWorktree`, `clearAgentWorktree`, sinal `agentWorktreesChanged(spaceId)`.
