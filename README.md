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
- KSyntaxHighlighting para as cores do código.
- CLI `gh` para falar com o GitHub.
- libvterm para o terminal, com desenho próprio.

## Requisitos

- herdr 0.9.5 ou superior, disponível em https://herdr.dev.
- Linux como alvo inicial.

## Como compilar

Linux (Ubuntu 24.04 ou derivados):

```
sudo apt install cmake ninja-build qt6-base-dev qt6-svg-dev libgit2-dev libvterm-dev
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build
./build/src/app/belka-ide
```

Com o herdr rodando, a IDE se conecta sozinha ao socket dele.

## Documentação

O contexto das decisões de design está em [docs/contexto-inicial.md](docs/contexto-inicial.md).

## Aviso

A Belka IDE é um projeto independente, sem ligação oficial com o herdr.

## Licença

MIT. Veja [LICENSE](LICENSE).
