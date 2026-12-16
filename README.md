<p align="center"><img src="assets/logo-orbita.svg" alt="Belka IDE" width="200"></p>

# Belka IDE

IDE leve em Qt 6/C++ para acompanhar agentes de código no herdr e revisar o diff de cada um.

## Status

Projeto em fase inicial. A V1 está em construção: Console, Git e revisão já funcionam; o Canal ainda não.

## O que é

Quem trabalha com agentes de código costuma usar o [herdr](https://herdr.dev) para acompanhar vários deles ao mesmo tempo: cada agente roda num pane, e o herdr mostra se está trabalhando, bloqueado, concluído ou ocioso. Esse acompanhamento funciona bem, mas revisar o que cada agente produziu obriga a sair para outra ferramenta, como o VS Code ou a página do pull request no GitHub.

A Belka IDE junta as duas coisas na mesma janela: o estado dos agentes, vindo do herdr, e a revisão de código no estilo do IntelliJ, com a lista de alterações e o diff lado a lado.

O nome vem da cachorrinha Belka, que foi à órbita em 1960 e voltou viva. A metáfora é a mesma: os agentes saem para trabalhar e voltam com o resultado para revisão.

## O que a V1 vai ter

- **Console:** a tela do herdr, com lista de spaces e agentes, abas por agente e um terminal ocupando a área principal.
- **Git:** alterações de cada worktree do agente, com diff lado a lado, conectores entre os dois lados e comentários de revisão.
- **Canal:** linha do tempo das mensagens trocadas entre os agentes.

## Princípios

- O herdr é a fonte da verdade: a IDE não cria spaces nem agentes, e fechá-la não encerra nenhum agente.
- A IDE nunca aprova um diálogo de permissão de agente. Quem responde é a pessoa, no próprio terminal.
- A revisão é feita por worktree do agente, não pelo checkout principal.
- Comentário de revisão fica pendente até ser enviado, para o agente ou para o PR.

## Stack

- Qt 6 Widgets, C++20 e CMake.
- libgit2 para ler as alterações.
- realce de sintaxe próprio para as cores do código.
- CLI `gh` para falar com o GitHub.
- libvterm para o terminal, com desenho próprio.

## Requisitos

- herdr 0.9.5 ou superior, disponível em https://herdr.dev. A Belka não traz o herdr: instale-o à parte.
- Linux (Ubuntu 24.04 e derivados primeiro) e macOS (Apple Silicon).

## Instalar

O jeito mais simples é o AppImage, publicado na página de releases do GitHub:

1. Baixe `Belka_IDE-x86_64.AppImage`.
2. Dê permissão de execução e rode:

```
chmod +x Belka_IDE-x86_64.AppImage
./Belka_IDE-x86_64.AppImage
```

Lembre que o [herdr](https://herdr.dev) é obrigatório para ver os agentes. Sem ele, a IDE abre, mas as listas ficam vazias.

## macOS

Baixe `Belka_IDE-macos-arm64.dmg` na página de releases, abra-o e arraste o Belka IDE para a pasta Aplicativos.

O app não é assinado (o projeto não tem conta de desenvolvedor Apple). Na primeira vez, abra-o com o botão direito sobre o ícone e escolha **Abrir**. Se o macOS ainda bloquear, rode no Terminal:

```
xattr -dr com.apple.quarantine "/Applications/Belka IDE.app"
```

O herdr também é obrigatório no macOS: instale-o em https://herdr.dev.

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

Com o herdr rodando, a IDE se conecta sozinha ao socket dele.

## Sem o herdr

Se o herdr não estiver instalado ou não estiver rodando, a Belka abre normalmente, sem agentes: a barra de status mostra "herdr · desconectado", o seletor de space mostra "sem space" e as listas do console ficam vazias. `scripts/run.sh` avisa no terminal que falta o herdr, sem bloquear a execução.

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
