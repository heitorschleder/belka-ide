# Belka IDE 0.1.0

Primeira versão para uso diário. A Belka IDE junta os agentes de código, cada um num terminal, e a revisão do diff que cada agente produziu, na mesma janela.

## O que é

Uma IDE leve em Qt 6 e C++, sem Electron. Os terminais dos agentes vivem num servidor próprio, o `belka-server`, que sobe sozinho e mantém os terminais abertos quando a janela é fechada. Fechar a Belka não mata nenhum agente.

## Destaques

- **Servidor de terminais próprio.** Agentes sobrevivem à janela. O herdr só aparece na importação única ("Importar do herdr"), que copia spaces e pastas uma vez.
- **Console.** Lateral com spaces e agentes, abas por agente, terminal ocupando a área. Agente bloqueado num diálogo de permissão aparece com aviso; quem responde é a pessoa, no próprio terminal.
- **Revisão Git por worktree.** Cada agente informa a worktree em que trabalha (pelo MCP). A tela Git mostra as alterações dela, com diff lado a lado e unificado, conectores curvos entre os dois lados, destaque da palavra alterada e marcas na barra de rolagem que apontam as mudanças.
- **Comentários de revisão.** Um comentário fica pendente até ser enviado. No envio, a pessoa escolhe o destino: um prompt para o agente ou comentários inline num PR do GitHub (pela CLI `gh`).
- **Quadro.** Post-its por space e um quadro Geral. Faixa **Priorizados** com a ordem de implantação (só a pessoa ordena) e o mural **Ideias** embaixo. O agente lê a ordem pelo MCP.
- **Atividades.** Uma lista por agente com o que ele está fazendo; o agente escreve pelo MCP, a pessoa pela tela.
- **MCP local (`belka-mcp`).** Um servidor MCP que o agente usa para ler e escrever no quadro, informar a worktree e registrar atividades, só no próprio space.
- **Instruções para os agentes.** Configurações → Agentes e MCP mostra o bloco de instruções e o comando de instalação do MCP, pronto para copiar.
- **Importar do herdr.** Uma importação única do snapshot do herdr, para quem já tinha spaces e agentes lá.

## Plataformas

- **Linux:** AppImage (`Belka_IDE-x86_64.AppImage`) e o instalador `install.sh`, que o instala em `~/.local` (ver `docs/instalacao.md`).
- **macOS:** `.dmg` para Apple Silicon (`Belka_IDE-macos-arm64.dmg`), sem assinatura. O macOS pode bloquear a primeira abertura; é preciso permitir o app nas configurações de segurança.
- **Windows:** ainda não. Não há pacote nem testes.

## Limitações conhecidas

- Os pacotes não são assinados. No macOS, a primeira abertura exige permissão manual.
- Terminais com muita saída ficam lentos: cerca de 2 s para 200 mil linhas, por causa da camada de tela do libvterm.
- Reinício da máquina encerra os terminais. Ao subir de novo, o servidor recria spaces e abas e oferece retomar cada agente; não reabre sozinho.
- O estado do agente (trabalhando, bloqueado, concluído) é lido só para o Claude Code. Codex, Gemini e OpenCode são detectados como agente, mas o estado deles não foi testado nesta versão.
- A revisão depende de a worktree ser informada pelo agente (`set_worktree`). Sem isso, a tela Git mostra só a orientação de como informar.

## Como instalar

**Linux**

1. Instale com `curl -fsSL https://github.com/thiemmerich/belka-ide/releases/latest/download/install.sh | bash`. O script copia o AppImage para `~/.local/opt/belka-ide` e cria `belka-ide`, `belka-server` e `belka-mcp` em `~/.local/bin`. Detalhes em `docs/instalacao.md`.
2. Para ligar os agentes ao quadro e às atividades, abra Configurações → Agentes e MCP e copie o comando mostrado para o agente (por exemplo, `claude mcp add --scope user belka -- <caminho>/belka-mcp`).

**macOS**

1. Baixe `Belka_IDE-macos-arm64.dmg`, abra-o e arraste a Belka IDE para Aplicativos.
2. Na primeira abertura, permita o app nas configurações de segurança.
3. Configure o MCP como no Linux, pela mesma tela.
