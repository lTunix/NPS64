<p align="center">
  <a href="README.md"><img src="assets/readme/english.svg" alt="English" width="132" height="44"></a>
  <a href="README.es.md"><img src="assets/readme/spanish.svg" alt="Español" width="132" height="44"></a>
  <a href="README.ja.md"><img src="assets/readme/japanese.svg" alt="日本語" width="132" height="44"></a>
  <a href="README.fr.md"><img src="assets/readme/french.svg" alt="Français" width="132" height="44"></a>
  <a href="README.de.md"><img src="assets/readme/german.svg" alt="Deutsch" width="132" height="44"></a>
  <a href="README.pt.md"><img src="assets/readme/portuguese.svg" alt="Português" width="132" height="44"></a>
</p>

<p align="center"><img src="assets/readme-icon.jpeg" alt="NPS64 by lTunix" width="300"></p>

<h1 align="center">NPS64 by lTunix</h1>

<p align="center">Preservando jogos de Nintendo 64 no PlayStation 4.</p>

<p align="center">
  <a href="https://github.com/lTunix/NPS64/releases/latest"><img src="assets/readme/download-pt.svg" alt="Baixar o PKG" height="44"></a>
  <a href="docs/RELEASE-00.75.md"><img src="assets/readme/notes-pt.svg" alt="Notas da versão" height="44"></a>
  <a href="https://github.com/lTunix/NPS64/issues"><img src="assets/readme/issue-pt.svg" alt="Relatar um problema" height="44"></a>
  <a href="https://www.paypal.com/donate/?hosted_button_id=XMVFTFEQKX8Q8"><img src="assets/readme/donate-pt.svg" alt="Doar com PayPal" height="44"></a>
</p>

<p align="center"><img src="assets/readme/features.svg" alt="PS4 · Vulkan · Native / 2x · 6 languages" width="672"></p>
<p align="center"><img src="assets/readme/pixel-signal.gif" alt="" width="880"></p>

**NPS64 é um aplicativo em desenvolvimento** para jogar títulos de Nintendo 64 no PS4. Seu objetivo é ajudar a preservar os jogos e manter vivas suas histórias, seus mundos e suas experiências. A compatibilidade, o desempenho e a usabilidade continuam melhorando. Alguns jogos podem apresentar erros ou rodar abaixo da velocidade esperada.

<p align="center"><img src="assets/readme/divider.svg" alt="" width="880"></p>

## Download

**[Baixar a versão mais recente](https://github.com/lTunix/NPS64/releases/latest)** · [Versões anteriores](https://github.com/lTunix/NPS64/releases)

Baixe o arquivo **PKG**. O link sempre abre a versão publicada mais recente. As versões estão em desenvolvimento; seus testes ajudam a melhorá-las.

## Novidades da versão 00.75

- Biblioteca redesenhada com carrossel animado de cartuchos 3D, capas integradas e reflexos.
- Novos fundos, emblema, cartões de ação, menus e indicações dos botões, adaptados ao inglês e ao espanhol na versão 00.75.
- Navegação pelo direcional e páginas com L1/R1, com atalhos para configurações gerais e por jogo.
- Atualizações disponíveis abrem o diálogo **Baixar / Mais tarde**. Downloads mostram progresso, permitem cancelar e oferecem confirmação ou nova tentativa.
- O PKG é verificado antes de ficar disponível em `/data/pkg`; a instalação continua manual.
- Mantém as melhorias de emulação da versão 00.74. [Notas completas](docs/RELEASE-00.75.md).

### Trabalho pendente

- **Army Men:** reduzir os engasgos e as quedas com explosões e muitos efeitos em 2×.
- **Conker’s Bad Fur Day:** otimizar a introdução e outras cenas exigentes; o problema de desempenho continua aberto.
- **Mario Tennis:** melhorar ainda mais os replays e as partículas em 2×.
- Continuar os testes prolongados e com mais jogos. Não há garantia de 60 FPS constantes.

## Primeiros passos

1. Instale o PKG em um PS4 configurado para executar aplicativos da comunidade.
2. Copie seus jogos de Nintendo 64 para `/data/NPS64/games`.
3. Abra **NPS64 by lTunix** e selecione um jogo com **X**.

Formatos aceitos: `.n64`, `.z64` e `.v64`. Nenhum jogo está incluído: use suas próprias cópias.

A biblioteca baixa capas do Libretro e as armazena em `/data/NPS64/covers` para uso offline. A seleção acompanha a edição regional da ROM, incluindo capas japonesas, francesas, alemãs, espanholas e brasileiras disponíveis, independentemente do idioma da interface. Cabeçalhos conhecidos também permitem identificar arquivos renomeados. Se faltar uma capa, adicione um PNG de até 1024 × 1024 pixels nessa pasta, usando o nome do arquivo do jogo com a extensão substituída por `.png`.

Durante o jogo, pressione **L3 + R3** para abrir o menu de pausa. Você pode salvar ou carregar um estado, alterar a exibição e voltar à biblioteca. Na biblioteca, **Options** fecha o NPS64; durante o jogo, continua sendo o botão Start do Nintendo 64.

Jogos compatíveis com Rumble Pak podem fazer o controle vibrar. O recurso vem ativado para os quatro jogadores. Em **Acessório**, no menu de pausa, escolha Rumble Pak, Memory Pak ou nenhum; a seleção é lembrada. A vibração para ao pausar ou voltar à biblioteca.

## Idioma

A interface usa **inglês** por padrão. Em **Configurações → Idioma**, escolha **English**, **Español**, **日本語**, **Français**, **Deutsch** ou **Português** (Brasil). As alterações são imediatas e salvas. As preferências de idioma existentes são preservadas. Isso altera a interface do NPS64, não o idioma das ROMs. Os quatro idiomas adicionais estão no código atual; a disponibilidade no download depende da versão publicada.

## Configurações de exibição

Selecione **Configurações do jogo** na biblioteca ou abra **L3 + R3** durante a partida. As configurações são salvas separadamente para cada jogo.

| Formato | Comportamento |
|---|---|
| **4:3** | Proporção original. |
| **16:9 (esticado)** | Estica a imagem para preencher uma tela larga. |
| **16:9 experimental** | Aplica um ajuste de projeção específico do jogo e exibe o resultado em 16:9. |

O modo experimental aceita **Super Mario 64 USA Rev 0** e **Super Smash Bros. USA Rev 0**. O NPS64 verifica o CRC do cabeçalho, a região, a revisão e o tamanho da ROM; versões incompatíveis pulam essa opção. Ative ou desative na linha de proporção, independentemente dos truques. A imagem é atualizada ao continuar a partida. Algumas cenas ou elementos do HUD ainda podem apresentar problemas visuais. Ocarina of Time não faz parte deste catálogo inicial.

A resolução interna **nativa / 2×** também pode ser alterada durante a execução pelo menu de pausa, sem recarregar a ROM. A primeira alteração pode preparar brevemente recursos da GPU enquanto o jogo está pausado; a seleção é aplicada ao continuar.

A **distância de desenho** é uma configuração global: **Padrão** ou **Ampliada (experimental)**, também disponível durante o jogo no menu de pausa. O primeiro perfil amplia somente o raio de criação e remoção das formações de moedas de **Super Mario 64 USA Rev 0**. Outros objetos e jogos permanecem inalterados. Esta opção foi testada no PS4.

## Truques (experimental)

O NPS64 inclui o banco GameShark do Mupen64Plus e seleciona entradas pelo CRC do cabeçalho e pelo país da ROM, não pelo nome do arquivo. Abra **Configurações do jogo → Truques** na biblioteca ou **Truques** no menu **L3 + R3**. **X** ativa ou desativa um código, **L1/R1** muda de página, **Quadrado** desativa todos e **Círculo** volta. Durante o jogo, **R2** funciona como o botão GameShark para códigos que precisam dele.

Todos vêm desativados. As seleções são salvas por ROM; variantes do mesmo código são exclusivas, com no máximo 32 entradas ativas. O catálogo inclui parâmetros e omite 29 entradas com formatos inválidos ou incompatíveis. Alguns códigos exigem reiniciar o jogo; desativá-los não desfaz todas as alterações existentes, inclusive as registradas em um save. O recurso não altera o idioma nem o arquivo da ROM.

## Atualizações

Ao abrir, o NPS64 busca novas versões no GitHub. Um diálogo oferece o download; após a confirmação, o PKG é baixado para `/data/pkg`. Também é possível escolher **Buscar atualizações** nas configurações ou no menu de pausa. O menu mostra o progresso. Ao terminar, instale o PKG usando o instalador de pacotes do PS4.

## Recursos atuais

- [x] Biblioteca e menus de pausa em HD com texto suavizado.
- [x] Capas automáticas, cache offline e PNGs personalizados.
- [x] Jogos `.n64`, `.z64`, `.v64` e até quatro controles.
- [x] Vibração Rumble Pak confirmada no PS4 em jogos compatíveis; opção de Memory Pak ou nenhum acessório.
- [x] Saves de jogo e oito slots de estado por jogo.
- [x] Pausa, retorno à biblioteca, proporção e filtros de imagem.
- [x] Exibição configurável de FPS/detalhes e configurações na biblioteca.
- [x] Busca automática e manual de atualizações e downloads verificados em `/data/pkg`.
- [x] Renderização Vulkan com Mesa RADV testada em PS4 físico.
- [x] Resolução nativa / 2× alterada ao vivo e salva por jogo.
- [x] Perfis opcionais de 16:9 experimental para ROMs compatíveis.
- [x] Melhorias de compatibilidade e desempenho em jogos exigentes.
- [ ] Instalar atualizações diretamente pelo aplicativo.

Desde a **00.70**, o PKG público inclui o renderizador Vulkan testado no PS4. Ele melhora a fluidez, a exibição em 2× e a continuidade do áudio. O desempenho depende do jogo e da cena; não há garantia de 60 FPS constantes. A biblioteca e os menus usam 16:9; as configurações dos jogos são salvas separadamente.

## Compatibilidade: Majora’s Mask

Nos testes em PS4, **The Legend of Zelda: Majora’s Mask da Collector’s Edition de GameCube** apresentou áudio lento, distorcido e interrompido, além de menor fluidez que a edição de cartucho. **Recomendamos uma cópia extraída do seu próprio cartucho padrão de Nintendo 64.** As melhorias gerais de áudio não garantem a resolução dos problemas da Collector’s Edition.

Mario Tennis também recebeu correções de inicialização verificadas nos testes. Esta versão não inclui ajustes para ampliar a distância de desenho.

## Migração das versões de teste Vulkan

A 00.70 atualiza o aplicativo original **NPSX00064** e usa `/data/NPS64/saves`, `/data/NPS64/settings.cfg` e `/data/NPS64/game-settings`. As versões de teste **NPSV00064** usavam pastas `vulkan-test-*`. Esses saves e configurações são preservados, mas não migrados automaticamente. Faça backup dos dois conjuntos e feche o aplicativo antes de mover arquivos manualmente.

## Ajude a melhorar o NPS64

Se encontrar um problema, [abra uma issue](https://github.com/lTunix/NPS64/issues) com o jogo, a versão do NPS64 e o que aconteceu. Capturas e vídeos podem ajudar.

<p align="center"><img src="assets/readme/divider.svg" alt="" width="880"></p>

## Preservação e comunidade

Preservar um jogo também é preservar a possibilidade de jogá-lo. O NPS64 contribui com um projeto aberto que pode crescer com a comunidade.

Criado por **lTunix**, a partir dos projetos e colaboradores reconhecidos nos [Créditos](docs/CREDITS.md).

[Licença](LICENSE) · [Código-fonte](https://github.com/lTunix/NPS64)
