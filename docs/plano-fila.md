# Fila do Quadro: Priorizados e Ideias

Combinado em 16/12/2026. Protótipo local em `docs/prototipo/fila.html` (abre direto no navegador).

## O que é

- O Quadro ganha uma faixa fixa no topo, **Priorizados**, com a altura de um post-it: a ordem de implantação. Embaixo, o mural solto passa a se chamar **Ideias**.
- Na faixa, cada post-it leva um número (1, 2, 3…) num selo azul no canto.
- **Arrastar um post-it de Ideias para a faixa coloca no fim**, não importa onde soltou. Para mudar a ordem, arrasta-se dentro da faixa: os outros abrem espaço e os números se refazem.
- **Tirar da fila:** arrastar de volta para Ideias (fica onde soltou) ou "Tirar da fila" no painel.
- **Concluir** um priorizado tira da fila e os seguintes sobem (o 2 vira 1).
- A faixa aparece **sempre**, mesmo vazia, com uma mensagem sutil ("Arraste um post-it para cá para priorizar"). Com muitos, rola para o lado; a altura não muda.
- **A priorização é só da pessoa.** O agente lê a ordem pelo MCP (`fila: N` em `list_notes`, priorizados primeiro, na ordem), mas não põe, tira nem reordena.
- O botão **Organizar** arruma só as Ideias.

## Dados

`Note.queuePosition`: 0 fora da fila; 1..N na fila, sem buracos. Coluna `queue_position` na tabela `notes`.

## Protocolo

| Método | Parâmetros | Resposta |
|---|---|---|
| `note.enqueue` | `{ "noteId" }` | `{ "notes": [Note] }`: coloca no fim (N+1); já na fila: nada muda. Devolve os post-its do quadro cujas posições mudaram |
| `note.reorder` | `{ "noteId", "position" }` | `{ "notes": [Note] }`: move para `position` (1..N, limitado), deslocando os outros |
| `note.dequeue` | `{ "noteId", "x", "y" }` | `{ "notes": [Note] }`: `queuePosition` 0, nova posição no mural, os seguintes sobem |

- `note.done` de um priorizado compacta a fila (os seguintes sobem) e emite `note.changed` para cada um que mudou. `note.undo` devolve o post-it às Ideias (fora da fila).
- Cada post-it alterado também sai como `note.changed`.
- Conexão identificada (agente): `note.enqueue`, `note.reorder` e `note.dequeue` → `forbidden`. `note.update` do agente não mexe em `queuePosition`.

## Contrato no código

`protocol::Note::queuePosition`; no `AgentBackend`: `enqueueNote`, `reorderNote`, `dequeueNote` (devolvem a lista de post-its alterados).
