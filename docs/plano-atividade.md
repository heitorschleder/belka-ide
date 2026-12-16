# Atividade: o que cada agente está fazendo

Combinado em 16/12/2026. Protótipo local em `docs/prototipo/atividade.html` (abre direto no navegador).

## O que é

- A ferramenta **Atividade** toma o lugar do **Canal** na barra de ícones. O Canal sai.
- Por space: um cartão por agente, com estado e há quanto tempo, worktree, branch, arquivos alterados, botões Terminal e Revisar (N), o título do terminal quando houver, e **uma lista de atividades** (não post-its).
- Na lista, uma atividade pode ser a **atual** (destacada) e as outras ficam pendentes embaixo. Cada item diz quem pôs (agente ou pessoa) e há quanto tempo.
- **Concluir remove** a atividade (com Desfazer por alguns segundos), como os post-its. Não há histórico.
- **Quem escreve:** o agente pelo MCP, só na própria lista; a pessoa pela tela, em qualquer agente do space (adicionar e remover).
- **Ordem:** por data, mais antigas primeiro: os itens dentro do cartão e os cartões (pela atividade mais antiga de cada agente; agentes sem atividade no fim). Revisar depois da homologação.
- **Ícone na barra:** a contagem de atividades do space.
- As atividades vivem no `belka-server` (SQLite) e sobrevivem à janela fechada. Fechar um terminal apaga as atividades dele; fechar o space, também.

## Protocolo

| Método | Parâmetros | Resposta |
|---|---|---|
| `activity.list` | `{ "spaceId" }` | `{ "activities": [Activity] }` |
| `activity.create` | `{ "terminalId", "text", "current"? }` | `Activity` |
| `activity.start` | `{ "activityId" }` | `Activity`; marca como atual e desmarca as outras do mesmo terminal |
| `activity.done` | `{ "activityId" }` | `{ "undoToken" }`; remove |
| `activity.undo` | `{ "undoToken" }` | `Activity`; volta a que foi concluída |
| `activity.delete` | `{ "activityId" }` | `{}`; remove sem desfazer (o ✕ da tela) |

Eventos: `activity.changed { activity }` e `activity.removed { activityId, terminalId, text, byTerminalId }` (`byTerminalId` vazio quando foi a pessoa).

Escopo: conexão identificada (`session.identify`) só lista e mexe nas atividades do próprio terminal; `terminalId` diferente → `forbidden`. A janela (sem identificação) tem acesso total. `author` é o terminal ou `user`.

## MCP

`list_activities`, `add_activity(text, current?)`, `start_activity(id)`, `done_activity(id)`. A descrição das ferramentas pede ao agente para manter a lista atualizada: uma atividade por tarefa que vai fazer, `start_activity` ao começar, `done_activity` ao terminar.

## Contrato no código

`protocol::Activity` em `src/protocol/protocol.h`; no `AgentBackend`: `supportsActivities`, `listActivities`, `createActivity`, `startActivity`, `doneActivity`, `undoActivity`, `deleteActivity`, sinais `activityChanged` e `activityRemoved`.
