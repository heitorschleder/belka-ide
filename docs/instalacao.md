# Instalação no Linux

A Belka IDE sai como AppImage, mas o AppImage roda de uma pasta temporária que some quando a janela fecha. Se a janela subisse o `belka-server` dali, os agentes morreriam junto com ela. Por isso o instalador copia a versão para `~/.local` e cria comandos fixos.

## Instalar

```
curl -fsSL https://github.com/thiemmerich/belka-ide/releases/latest/download/install.sh | bash
```

Sem `curl`, use `wget -qO- ... | bash`. Para uma versão específica:

```
bash install.sh --version v0.1.0
```

Para instalar um AppImage já baixado (sem rede):

```
bash install.sh --appimage ./Belka_IDE-x86_64.AppImage
```

O script cria:

- `~/.local/opt/belka-ide/<versão>/`: a versão extraída;
- `~/.local/opt/belka-ide/current`: link para a versão em uso;
- `~/.local/bin/belka-ide`, `belka-server` e `belka-mcp`: comandos que apontam para `current`;
- `~/.local/share/applications/belka-ide.desktop` e `~/.local/share/icons/hicolor/scalable/apps/belka-ide.svg`: atalho e ícone do menu.

Se `~/.local/bin` não estiver no `PATH`, o script avisa e mostra a linha para adicionar ao shell.

## Atualizar

Rode a mesma linha de instalação de novo. O script baixa a versão mais recente, troca o `current` e mantém só as duas versões mais recentes. Os dados não mudam.

O `belka-server` que estiver rodando continua na versão anterior até ser reiniciado. As novidades dele entram no próximo reinício.

## Desinstalar

```
bash install.sh --uninstall
```

Remove `~/.local/opt/belka-ide`, os comandos, o atalho e o ícone. **Não** apaga `~/.local/share/belka`, onde ficam os dados (quadro, atividades e configurações). Apague essa pasta à mão se quiser remover tudo.

## Claude Code e MCP

O instalador não mexe no Claude Code: não altera MCP, hooks nem `~/.claude`. Para ligar os agentes ao quadro e às atividades, abra **Configurações → Agentes e MCP** na Belka. A tela mostra o comando `claude mcp add` já com o caminho de `~/.local/bin/belka-mcp`.

## Se o belka-server rodar do AppImage

Se você abrir o AppImage direto, sem instalar, a janela sobe o `belka-server` de dentro da pasta temporária. A Belka mostra um aviso na barra de status: ao fechar a janela, o servidor para e os agentes saem com ele. Rode o `install.sh` para resolver.
