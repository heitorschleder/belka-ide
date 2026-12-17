<p align="center"><img src="assets/logo-orbita.svg" alt="Belka IDE" width="200"></p>

# Belka IDE

IDE leve em Qt 6/C++ para acompanhar agentes de código e revisar o diff de cada um, na mesma janela.

![Console com dois spaces e um agente bloqueado](docs/img/console.png)

## O que faz

- **Agentes que sobrevivem à janela.** Os terminais vivem no `belka-server`, que sobe sozinho e segue rodando com a janela fechada. Fechar a IDE não encerra nenhum agente.
- **Console.** Árvore de spaces e terminais, com o estado de cada agente (trabalhando, bloqueado, concluído, ocioso). Um agente bloqueado ganha uma linha de aviso no topo do terminal: quem responde é você, no próprio terminal.
- **Revisão no estilo IntelliJ, por worktree.** A tela Git mostra as alterações da worktree de cada agente, com diff lado a lado, conectores entre os dois lados, destaque da palavra alterada e a marca "revisado" por arquivo. Comentários por linha ficam pendentes até você enviá-los ao agente (como prompt) ou ao pull request (comentários inline pelo `gh`).

  ![Revisão com diff lado a lado](docs/img/git.png)

- **Quadro.** Post-its por space e um quadro Geral. A faixa **Priorizados** guarda a ordem de implantação, que só você define; a área **Ideias** é um mural solto. Os agentes leem e escrevem pelo MCP, cada um no quadro do próprio space.

  ![Quadro com Priorizados e Ideias](docs/img/quadro.png)

- **Atividade.** Um cartão por agente com a lista do que ele está fazendo agora. O agente atualiza pelo MCP; você também pode acrescentar ou concluir pela tela.

  ![Atividades dos agentes](docs/img/atividade.png)

- **MCP para os agentes.** O `belka-mcp` expõe quadro, atividades e worktree aos agentes.

## Instalar

### Linux

Instale com uma linha. O script copia a versão para `~/.local` e cria os comandos `belka-ide`, `belka-server` e `belka-mcp`:

```
curl -fsSL https://github.com/thiemmerich/belka-ide/releases/latest/download/install.sh | bash
```

Rodar a mesma linha de novo atualiza. Para desinstalar, `bash install.sh --uninstall` (os dados em `~/.local/share/belka` são mantidos). Detalhes e a opção de AppImage direto em [docs/instalacao.md](docs/instalacao.md).

### macOS

Baixe `Belka_IDE-macos-arm64.dmg` na página de releases, abra-o e arraste o Belka IDE para a pasta Aplicativos.

O app não é assinado, porque o projeto não tem conta de desenvolvedor Apple. Na primeira vez, clique com o botão direito sobre o ícone e escolha **Abrir**. Se o macOS ainda bloquear, rode no Terminal:

```
xattr -dr com.apple.quarantine "/Applications/Belka IDE.app"
```

## Primeiros passos

1. **Criar um space.** Um space agrupa os terminais de um projeto. Use o botão `+` da lista de spaces.
2. **Criar um agente.** Dentro do space, crie um terminal de agente (Claude Code) ou um shell comum, com a pasta do projeto.
3. **Configurar o MCP.** Quando um agente abre sem o MCP da Belka, o Console mostra a linha **Configurar MCP pelo agente**. **Enviar ao agente** manda um prompt pronto: aprove no diálogo de permissão do agente e reinicie a sessão dele. A Belka não escreve na configuração do agente; ela confirma pela conexão do MCP.
4. **Instalar as instruções para os agentes.** Na mesma tela, em **Instruções para os agentes**, grave as instruções da Belka no arquivo que o agente lê. Assim ele sabe usar o quadro, as atividades e a worktree.
5. **Informar a worktree.** Quando o agente trabalha numa worktree, ele chama `set_worktree` com o caminho dela. É assim que a tela Git sabe o que revisar. Sem isso, a tela Git mostra o comando para pedir ao agente.

### Hooks do Claude Code (opcional)

Sem hooks, a Belka descobre o estado do agente lendo a tela do terminal. Com os hooks abaixo, o próprio Claude Code avisa a Belka quando o agente pede permissão, termina ou volta a trabalhar. O prompt do passo 3 já inclui estes três hooks para o Claude Code; se preferir colar à mão, adicione em `~/.claude/settings.json`:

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

Se o `belka-server` não estiver no `PATH`, use o caminho completo do executável. Os hooks rodam dentro dos terminais da Belka, que já recebem `BELKA_TERMINAL_ID` e `BELKA_SOCKET_PATH`. Fora da Belka não há servidor para avisar.

## Importar do herdr

A Belka não depende do [herdr](https://herdr.dev). Se você já usa o herdr, em **Configurações → Servidor de terminais**, "Importar do herdr…" cria na Belka, uma vez, os spaces que existem lá. Depois disso a Belka não se conecta mais ao herdr.

## Compilar do código

Instale as dependências de build. No Ubuntu 24.04 e derivados, `--yes` instala pelo apt; sem ele, o script só mostra o comando:

```
scripts/install-deps.sh --yes
```

Depois compile e rode:

```
scripts/build.sh            # release (padrão); use --debug para depuração
scripts/run.sh              # compila se preciso e abre a IDE
```

Os testes ficam em `ctest --test-dir build --output-on-failure`. No macOS, use os mesmos scripts, com as dependências pelo Homebrew.

## Documentação

- [docs/contexto-inicial.md](docs/contexto-inicial.md): o que é a Belka, o posicionamento e as decisões de design.
- [docs/protocolo-servidor.md](docs/protocolo-servidor.md): protocolo do `belka-server`.
- [docs/proximas-features.md](docs/proximas-features.md): próximos passos.

## Aviso

A Belka IDE é um projeto independente, sem ligação oficial com o herdr.

## Fontes

A interface e o terminal usam duas fontes livres, embutidas no app:

- [JetBrains Mono](https://github.com/JetBrains/JetBrainsMono), de JetBrains, sob a SIL Open Font License 1.1 (`resources/fonts/OFL-JetBrainsMono.txt`).
- [Inter](https://github.com/rsms/inter), de The Inter Project Authors, sob a SIL Open Font License 1.1 (`resources/fonts/OFL-Inter.txt`).

## Licença

MIT. Veja [LICENSE](LICENSE).
