# Próximas features: V2 (Docker) e V3 (banco de dados)

Pedidas em 15/12/2026. Ordem decidida no mesmo dia: o foco agora é fechar a V1; o Docker é a V2 e o banco de dados é a V3. Ainda não têm brief nem data: este documento guarda a ideia e um primeiro desenho do layout, para planejar as telas no protótipo (`docs/prototipo/`) antes de escrever código.

As duas entram como ferramentas novas na barra de ícones à esquerda, depois de Console, Git e Canal, e seguem o mesmo padrão visual: lateral com lista, área principal, barra de status.

## V2: Docker local

**Objetivo:** ver e controlar os containers da máquina sem sair da Belka, principalmente os que os agentes sobem para rodar testes (bancos, filas, serviços de apoio).

**Fonte de dados:** a API do Docker Engine pelo socket `/var/run/docker.sock` (HTTP sobre socket Unix; `QLocalSocket` resolve, como no herdr). Eventos ao vivo com `GET /events`. Sem depender do CLI `docker`.

**Layout proposto:**
- Ícone na barra lateral com selo do número de containers rodando.
- Lateral com três listas recolhíveis, no estilo da lateral do Console:
  - *containers* (nome, imagem embaixo, bolinha de estado: rodando, parado, saindo com erro, reiniciando);
  - *compose* (projetos agrupados pelo label `com.docker.compose.project`);
  - *images* e *volumes* (contagem e espaço ocupado).
- Área principal com abas por container selecionado:
  - **Logs:** ao vivo, com busca e "seguir o fim"; usa o mesmo terminal da Belka.
  - **Terminal:** `exec` de um shell dentro do container, na mesma área de terminal do Console.
  - **Inspecionar:** portas, variáveis de ambiente (valores escondidos por padrão), volumes, rede, healthcheck.
  - **Estatísticas:** CPU, memória e rede em gráfico simples.
- Barra de ações no topo da aba: iniciar, parar, reiniciar, remover (remover sempre pede confirmação).
- Ligação com os agentes: quando o `cwd` de um agente tem `docker-compose.yml`/`compose.yaml`, a linha do agente pode mostrar "compose: 3 rodando".

**Dúvidas:** podman entra junto (API compatível)? Docker remoto (contexto, SSH) fica fora da primeira versão?

## V3: Banco de dados (estilo DBeaver)

**Objetivo:** consultar e explorar bancos locais e de desenvolvimento, em especial os que os agentes usam nos testes, com a mesma janela.

**Bancos da primeira versão:** PostgreSQL, MySQL/MariaDB e SQLite, pelo módulo Qt SQL (`QPSQL`, `QMYSQL`, `QSQLITE`). Os drivers vêm do apt (`libqt6sql6-psql`, `libqt6sql6-mysql`, `libqt6sql6-sqlite`).

**Layout proposto:**
- Ícone na barra lateral.
- Lateral com a árvore de conexões no estilo DBeaver: conexão → banco → schema → tabelas / views / funções / sequências; tabela → colunas, índices, chaves. Botão "nova conexão".
- Área principal com abas:
  - **Editor SQL:** com o realce de sintaxe da Belka (`codehighlighter`, linguagem SQL), executar a seleção ou o comando sob o cursor (Ctrl+Enter), histórico.
  - **Resultado:** grade embaixo do editor, com paginação, ordenação, copiar como CSV/INSERT, tempo de execução e número de linhas.
  - **Dados da tabela:** grade da tabela com filtro (`WHERE`) e edição de célula; as edições ficam pendentes até "Salvar", no mesmo espírito dos comentários de revisão.
  - **Estrutura:** colunas, tipos, índices, chaves estrangeiras e o DDL.
- **Conexão a partir do Docker:** container de banco conhecido (imagem `postgres`, `mysql`, `mariadb`) ganha a ação "Abrir no banco", que preenche host, porta e usuário pelas variáveis do container.

**Segurança:**
- Senhas no chaveiro do sistema (Secret Service, via QtKeychain), nunca em arquivo de configuração.
- Conexão marcada como "produção" fica só leitura por padrão e com faixa vermelha no topo.
- `UPDATE`/`DELETE` sem `WHERE` pede confirmação.

**Dúvidas:** túnel SSH entra na primeira versão? Exportar resultado para arquivo?

## Próximo passo

Desenhar as duas telas no protótipo (`Main.dc.html`), seguindo a referência do design-draft, e só depois escrever os contratos e os briefs.
