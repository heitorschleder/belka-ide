# Plano da V3: quadro de post-its

Proposto em 16/12/2026, para revisão. A ideia nasceu em `proximas-features.md` (V3: quadro de tarefas do manager) e ficou mais ampla: um lugar visível para tudo que hoje está espalhado em docs e no chat (features futuras, pendências, decisões em aberto). Começa depois que a V2 estiver estável no uso diário (fase D).

## O que é

- Uma quarta ferramenta na barra de ícones, **Quadro**, depois de Console, Git e Canal.
- Um **mural de post-its**, não um kanban: sem colunas obrigatórias. Cada post-it tem estado (aberto, fazendo, feito), e a pessoa pode, quando quiser, agrupar por estado e ver como colunas.
- **Um quadro por space**, mais um quadro **Geral** para o que não é de nenhum space (ideias de produto, decisões da própria Belka).
- **A pessoa e os agentes escrevem.** A pessoa pela janela; o agente pelo MCP local, só no quadro do próprio space (mesma regra do escopo por space da V2).
- Os post-its vivem no `belka-server` (SQLite), então sobrevivem à janela fechada como os terminais.

## Post-it

| Campo | O que é |
|---|---|
| `id` | `n1`, `n2`… |
| `boardId` | id do space, ou `general` |
| `title` | uma linha |
| `body` | texto curto (markdown simples: negrito, lista, link) |
| `color` | amarelo, azul, verde, rosa, cinza (paleta fixa, legível no tema escuro) |
| `status` | `open`, `doing`, `done` |
| `tags` | lista livre (`feature`, `bug`, `decisão`, `v4`…) |
| `author` | `user` ou o id do terminal do agente que criou |
| `assignee` | opcional: id do terminal responsável |
| `links` | opcional: caminho de doc, worktree, URL de PR |
| `x`, `y`, `order` | posição no mural e ordem na visão por estado |
| `createdAt`, `updatedAt`, `doneAt` | datas |

Feito não some: vai para o rodapé "Feitos" (recolhido), e some de vez só arquivando.

## Tela

- **Barra de cima:** seletor do quadro (Geral, ou um space), alternância **Mural / Por estado**, filtro por tag e por autor (pessoa, agente), busca, botão **+ Post-it**.
- **Mural:** post-its soltos, arrastáveis, num fundo com grade leve; tamanho fixo (cerca de 220 × 160) com o título, as primeiras linhas do texto, as tags e um selo de autor (ícone de pessoa ou o nome do agente com a bolinha de estado dele).
- **Por estado:** três faixas (Aberto, Fazendo, Feito) com os mesmos post-its; arrastar entre faixas muda o estado.
- **Abrir um post-it:** painel lateral à direita para editar título, texto, cor, tags, responsável e links; link de worktree leva à ferramenta Git, link de terminal leva ao Console.
- **Atividade:** post-it criado ou concluído por agente acende um ponto no ícone do Quadro, como o contador de bloqueados no Console.

O desenho navegável fica no canvas do protótipo (ver *Referências* no contexto), ao lado da tela principal, antes da implementação.

## Protocolo (servidor)

Métodos novos, no mesmo socket de controle:

| Método | Parâmetros | Resposta |
|---|---|---|
| `board.list` | `{ "boardId" }` | `{ "notes": [Note] }` |
| `note.create` | `{ "boardId", "title", "body"?, "color"?, "tags"?, "assignee"?, "links"? }` | `Note` |
| `note.update` | `{ "noteId", ...campos }` | `Note` |
| `note.move` | `{ "noteId", "x"?, "y"?, "status"?, "order"? }` | `Note` |
| `note.archive` | `{ "noteId" }` | `{}` |

Eventos: `note.created`, `note.updated`, `note.archived`. Escopo: conexão identificada (agente) só vê e mexe no quadro do próprio space; nunca no Geral nem em outro space (`forbidden`). Tabela `notes` no SQLite da V2.

## MCP local

- Executável `belka-mcp` (stdio), que fala com o socket do servidor. Configurado uma vez no agente (`claude mcp add belka -- belka-mcp`, ou o equivalente de cada ferramenta). Agnóstico: Claude Code, Codex, Gemini e outros falam MCP.
- Identidade pelo `BELKA_TERMINAL_TOKEN` do ambiente (o mesmo do escopo por space): o MCP só funciona dentro de um terminal da Belka e só enxerga o quadro do próprio space.
- Ferramentas: `list_notes` (filtro por estado e tag), `add_note`, `update_note`, `set_status`, `assign_to_me`. Sem apagar nem arquivar: isso é da pessoa.
- O texto de cada ferramenta diz ao agente para que serve: anotar pendências em vez de listar no chat, marcar como fazendo ao começar e como feito ao entregar.

## Fora da V3

- Sincronizar com Jira, GitHub Issues ou similares.
- Datas e agenda (fica para quando fizer falta).
- O Canal pelo mesmo MCP (dúvida 2 do contexto): o MCP nasce pronto para isso, mas a tela do Canal é outra tarefa.

## Ordem

1. **A, desenho:** tela no canvas, revisada pela pessoa.
2. **B, servidor:** tabela `notes`, métodos, eventos e escopo, com testes.
3. **C, janela:** ferramenta Quadro (mural, por estado, painel de edição).
4. **D, MCP:** `belka-mcp` com as ferramentas e o teste de ponta a ponta com um agente real.
5. **E, migração:** as anotações de `proximas-features.md` e as dúvidas em aberto viram os primeiros post-its do Geral (os docs continuam como detalhe, com link no post-it).

## Dúvidas para a revisão

1. Quadro Geral: só da pessoa, ou um agente "manager" pode escrever nele também (com permissão explícita)?
2. Post-it feito: arquivar sozinho depois de N dias, ou só à mão?
3. Mural livre por padrão, ou "Por estado" por padrão?
