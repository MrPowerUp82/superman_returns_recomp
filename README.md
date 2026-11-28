# Superman Returns Recomp

Projeto experimental de recompilação estática da versão Xbox 360 de **Superman Returns** para PC com [ReXGlue v0.10.0](https://github.com/rexglue/rexglue-sdk). O código-fonte C++ é gerado localmente a partir do `default.xex` fornecido pelo usuário. O renderer nativo já chega à gameplay (ainda sem validação completa de imagem e de todas as fases), então o projeto está em estágio experimental, não finalizado.

## Versão analisada

- Xbox 360 Title ID: `454107ED`; Media ID: `64A4002A`; versão do XEX: `0.0.0.1`.
- SHA-256 de `default.xex`: `C8F243ACD99DE9A91F5AE4F409721C0E954E3D5EB96861419D3DA07B8106DB2B`.
- A ISO contém `default.xex` e 12 arquivos `.AST` em `DATA/`. Os arquivos do jogo ficam em `game/`, ignorados pelo Git.

## Estado atual

O objetivo do projeto é um **renderizador nativo próprio** (`sr_renderer=native`, o padrão), com dois backends: **Direct3D 12** e **Vulkan** (`--sr_native_api=d3d12|vulkan`). Ele intercepta as chamadas Direct3D do XDK e desenha direto na GPU do PC, sem emular a GPU Xenos do Xbox 360. O jogo compila, chega à gameplay com áudio, e o renderer nativo desenha a cidade, o Superman, o HUD e o minimapa. A imagem ainda não está validada em todas as fases, então o projeto continua experimental.

O backend **Xenos** (a emulação da GPU herdada do Xenia, plugin `xenos`) continua disponível só como compatibilidade, quando escolhido explicitamente (`--sr_renderer=xenos` ou "Xenos (compatibilidade)" no launcher). Opções desse backend, como `render_target_path_d3d12` (RTV/ROV), **não afetam o renderer nativo**.

Marcos recentes:

- 2026-10-05: backend Vulkan; correção da queda silenciosa para o Xenos quando o launcher mandava uma GPU em branco (o nativo nunca mais troca de backend sozinho).
- 2026-10-27/28: limite interno de 30 Hz removido do padrão, correção da música que parava após a decolagem (último bloco do XMA), otimizações de CPU no D3D12 nativo, [benchmark embutido](#benchmark) e binds de `Shift`/`Ctrl`/`Alt` sozinhos no teclado.
- 2026-10-29: [trajes](#trajes) (Golden Age sem desbloquear e a skin Reino do Amanhã) e [dump e troca de texturas](#texturas-dump-e-troca).

Histórico e validações: [gameplay nativa](docs/native-gameplay-validation.md), [Vulkan](docs/vulkan-m3.md), [pistas de desempenho de 28/10](docs/perf-hunt-game-xenia-2026-10-28.md).

### Correções específicas do jogo

- **Travamento do áudio / crash após 1–2 min em cenas 3D** ([`port/src/xma_fixes.cpp`](port/src/xma_fixes.cpp)): o mixer de áudio fica em espera ativa pelo decodificador XMA sem timeout. Sob a emulação de XMA do runtime alguns contextos nunca entregam amostras (contexto já liberado, ou buffer de saída marcado cheio), a thread de áudio travava, a fila de comandos de 1 MB (`sub_8264C540`) parava de ser esvaziada e transbordava sobre o heap. Um hook midasm em `0x826595B8` reativa o contexto e, se ele estiver liberado, se o kick não mudar nada (sem entrada ou buffer de saída cheio) ou se não entregar em 1 ms, faz o mixer seguir para o próximo stream.
- **Som engasgando quando o Jor-El começa a falar** (mesmo hook): o `XMAEnableContext` do runtime decodifica na hora, então um contexto sem dados de entrada (a voz do Jor-El vem em stream do disco) não vai entregar nada enquanto o mixer espera. A versão anterior do hook esperava até 4 ms por stream em todo passe do mixer; com a voz dividida em vários contextos isso passava de um quadro de áudio (5,3 ms), o mixer ficava atrás do tempo real e só o som engasgava. Agora o hook desiste assim que um kick não faz progresso.

As dicas de limites de função estão em [`port/superman_returns_manifest.toml`](port/superman_returns_manifest.toml). A maior parte foi encontrada por [`tools/analysis/find_missing_funcs.py`](tools/analysis/find_missing_funcs.py), que procura thunks de vtable e funções pequenas que a análise estática do ReXGlue não descobre. O código gerado não tem nenhum `REX_FATAL`.

## Instalar sem compilar

Quem não quer compilar pode usar a página do instalador (GitHub Pages deste repositório): ela lê o seu ISO ou a sua pasta do jogo **no navegador**, confere o `default.xex`, baixa o build pré-compilado e grava tudo em uma pasta ou em um `.zip`. O pacote não contém dados do jogo nem shaders traduzidos: os shaders são traduzidos no seu PC na primeira execução e ficam em cache. Detalhes, limites e como gerar e publicar um build em [`docs/installer.md`](docs/installer.md).

## Como jogar

O launcher com GUI permite escolher a API gráfica (Direct3D 12, o padrão recomendado, ou Vulkan, experimental), GPU, resolução, controles e opções gráficas antes
de iniciar. Preferências já salvas mantêm a API escolhida. Com Vulkan, escala interna, FXAA, MSAA, sombras e filtro anisotrópico ficam no padrão do jogo; essas opções só valem em Direct3D 12. Compile o launcher com `powershell -File tools/build_launcher.ps1` e abra
`artifacts/launcher/SupermanReturnsLauncher.exe`. A versão portátil inclui .NET;
detalhes em [launcher/README.md](launcher/README.md). O pacote de distribuição também
inclui o launcher. A seleção de GPU exige o executável do jogo da mesma build.

Para jogar em dupla, marque **Cooperativo — 2 jogadores (experimental)** no
launcher, conecte dois controles e clique em **JOGAR**. O co-op inicia desligado:
carregue a gameplay e pressione **F2** para criar o P2 perto do P1 com tela dividida.
Durante essa sessão, **F2** desativa/ativa o co-op. Desativar remove o P2 e volta
à tela inteira; reativar cria outro P2 perto da posição atual do P1. Use o atalho
durante a gameplay. O modo usa Nativo + Direct3D 12 e resolução interna de 100%; as preferências solo
retornam ao desmarcá-lo. Não há spawn automático ao carregar a fase.

Depois de compilar com `build.cmd`:

| Script | Uso |
| --- | --- |
| `run.cmd` | Controle de Xbox (ou compatível com XInput/SDL). Conecte-o antes de abrir o jogo. |
| `run_keyboard.cmd` | Teclado e mouse. O runtime emula um controle de Xbox 360 e o mouse move a câmera. |

Os dois aceitam opções extras, por exemplo `run.cmd --fullscreen`. O log fica em `logs/game.log`. Para escolher a API fora do launcher, use `--sr_native_api=d3d12` ou `--sr_native_api=vulkan` (o padrão do executável continua `d3d12`).

### Benchmark

O botão **BENCHMARK** do launcher abre o jogo direto no sobrevoo da cidade da tela de título, sem logo nem menu, com as configurações escolhidas. Depois de 5 s de aquecimento, ele mede 60 s e mostra FPS médio, mínimo, 1% e 0,1% low, tempos de quadro e as configurações usadas. `Esc` ou `Enter` fecham o jogo. O resultado também é salvo em `benchmarks\benchmark-AAAAMMDD-HHMMSS.json`, com o tempo de cada quadro num `.csv`. Teclado e controle ficam desligados durante a rodada.

- Por linha de comando: `run.cmd --sr_benchmark=true`. Com `--sr_benchmark_exit=true`, o jogo fecha sozinho depois de salvar, com código de saída 0 se a rodada for válida e 1 se não for.
- Sem janela na tela (para scripts): `--sr_benchmark_headless=true`. A janela vai para fora da tela assim que o jogo começa a apresentar quadros, o foco do teclado volta para a janela que abriu o jogo, e ao fim o jogo fecha sozinho (como `--sr_benchmark_exit`) e escreve uma linha de resumo no stdout (redirecione a saída para lê-la). O jogo continua renderizando normalmente na GPU: ocultar ou minimizar a janela pararia a apresentação, por isso ela só é movida.
- A rodada é marcada como inválida se a cena 3D parar ou se o vídeo de demonstração do título começar (~77 s depois da cena).
- O voo não é idêntico a cada abertura: no mesmo PC, a média variou ±4,5% entre rodadas. Para comparar builds, use a média de três rodadas.
- Medido em 28/10 num i5-13420H + Intel UHD, 1280x720, sem limite: Direct3D 12 com 55,1 / 57,9 / 53,0 FPS e Vulkan com 41,6 FPS.

Detalhes no [design do benchmark](docs/superpowers/specs/2026-10-28-title-benchmark-design.md).

### Trajes

O campo **Traje** do launcher escolhe a roupa do Superman sem desbloquear nada e sem gravar no save:

| Opção | Linha de comando | O que faz |
| --- | --- | --- |
| Padrão do jogo | (nada) | O traje que o jogo escolher. |
| Golden Age | `--sr_costume=2` | Veste o Golden Age Superman, mesmo bloqueado. |
| Reino do Amanhã | `--sr_costume_skin=kingdom_come` | Repinta o traje do filme como o Superman do Reino do Amanhã da CW: escudo vermelho com o S recortado em preto, sunga e botas vermelhas, cinto preto com fivela oval dourada. |

- O Reino do Amanhã é uma receita no código que repinta, durante o jogo, as texturas do traje lidas do **seu** disco. Nenhuma imagem do jogo vem com o projeto.
- A skin aparece quando o Superman está com o traje do filme. Com outro traje vestido no menu do jogo, o log avisa.
- `--sr_costume` também aceita `1` (Pod Suit), que ainda não foi testado. O jogo volta ao traje do filme quando recria o Superman em cinemáticas e cargas de fase, e o traje escolhido é vestido de novo nessas horas.

#### Slots personalizados na Fortaleza

Com uma cópia local de [Superman-Returns-PC](https://github.com/gangg111/Superman-Returns-PC), rode na raiz do projeto:

```powershell
python tools/graphics/native_costumes.py --data game/DATA --pc-tools ../Superman-Returns-PC/tools/ui
```

O comando gera `ui_costumes.AST` e `text_costumes.AST` a partir dos arquivos locais. O jogo monta os dois na próxima inicialização. Fora de um objetivo ativo, abra o mapa com **Back** (`Tab`), use **Y** (`P`) para entrar na **Fortaleza da Solidão** e abra **Trajes** para acessar os slots 4, 5 e 6. Use o traje **Padrão do jogo** no launcher para que o jogo controle a seleção.

- Coloque os PNGs em `textures/Suits/Slot4`, `Slot5` ou `Slot6`, ao lado do executável. Cada slot aceita `body.png`, `briefs_boots.png`, `body_normal.png`, `briefs_boots_normal.png` e substituições por [chave deste projeto](docs/kingdom-come-texture-map-2026-10-28.md). Use a chave local para editar outras texturas, incluindo as da capa.
- Em `costume.toml`, use `name = "Meu traje"` para renomear um slot e `cape = false` para começar com a capa escondida. O botão **Y** alterna a capa no menu.
- Para incluir `thumb.png` ou `fullsize.png` como prévias, instale o Pillow e acrescente `--suits-dir <caminho-para-textures/Suits>` ao comando de geração. Gere os arquivos novamente após editar as prévias.

### Texturas (dump e troca)

Funciona nos dois backends nativos (Direct3D 12 e Vulkan):

Guia completo para criar skins (em inglês): [docs/texture-modding.md](docs/texture-modding.md). No launcher, o campo **Mods de textura** tem os três modos abaixo.

- `--sr_texture_dump_dir=<pasta>` grava cada textura 2D distinta uma vez, como `<chave>.png`, e uma linha por textura em `index.csv` (`key,width,height,format`). A chave é um hash do conteúdo e do formato, a mesma em toda execução e nos dois backends. Texturas com alfa também ganham `<chave>.color.png` (as cores, opacas) e `<chave>.alpha.png` (o alfa em cinza).
- `--sr_texture_tag=all` pinta cada textura de uma cor com a chave escrita nela, para achar no jogo qual arquivo editar. Também aceita prefixos de chave: `--sr_texture_tag=7D58,D25F`.
- A pasta `textures\` ao lado do executável (ou `--sr_texture_replace_dir=<pasta>`), com subpastas, troca as texturas. O PNG precisa ter o mesmo tamanho da original; senão, o log avisa e a original fica. Um PNG vence a skin para a mesma chave.
  - `<chave>.png` troca cor e alfa.
  - `<chave>.color.png` ou `<chave>.rgb.png` troca só a cor e mantém o alfa original. O jogo usa o alfa como máscara (cabelo, brilho), não como transparência, e editores de imagem gravam preto embaixo do alfa 0: foi isso que deixou a cabeça e as mãos pretas.
  - `<chave>.alpha.png` troca só o alfa (cinza).
  - Num `<chave>.png` antigo, o jogo devolve a cor original onde o editor gravou preto sob alfa 0, e mantém o alfa original se o PNG foi salvo sem alfa.
- `--sr_texture_replace=false` desliga as trocas e as skins.
- O mapa das texturas do Superman está em [docs/kingdom-come-texture-map-2026-10-28.md](docs/kingdom-come-texture-map-2026-10-28.md).
- `tools/texture_mods/find_costume_textures.py <dump A> <dump B>` lista as texturas que só aparecem no segundo dump.
- `sr_skin_preview <dump> <saída>` (em `tests/native`) aplica a skin aos PNGs de um dump, para ver a arte sem abrir o jogo.

### Desempenho

O limite nativo de 30 FPS foi retirado do padrão: o executável e novas preferências
do launcher usam `sr_native_fps_limit=0`. É possível selecionar 30, 60 ou 120 no
launcher ou passar `--sr_native_fps_limit=60`. O modo sem limite agora usa o
mecanismo do Xenia Canary: `sr_native_fps_limit=0`, VSync desligado e vblank
seguido de espera de 1 ms. Esse é o padrão nativo para opções não definidas;
opções explícitas prevalecem. Com limite zero e VSync ligado, a cadência de
vblank fica em 60 Hz. O port também faz o contador de varredura avançar.
Um segundo gate, interno ao scheduler de renderização do jogo, também segue
o alvo de FPS: limite zero usa um piso de 1 ms; 30 mantém o comportamento
original. O peer de simulação permanece com seu tick original. Para comparar
com o gate interno de 30 Hz, use `--sr_native_guest_render_scheduler=false`.
O desempenho medido na cidade ainda não comprova 60 FPS. Detalhes e limites em
[desbloqueio do Xenia Canary](docs/xenia-canary-fps-unlock-2026-10-27.md).

O `build.cmd` agora inclui por padrão o runtime verificado com rastreamento de
escritas, necessário para evitar hashes de texturas com conteúdo comprovadamente
inalterado. O D3D12 já usa staging em CPU, leituras limitadas de constantes e
cache de resolves por identidade completa. Sem cobertura segura, a validação
por hash continua. `set SR_MEMORY_TRACKING_SDK=OFF` permite compilar com o runtime
original. Detalhes e validação em
[CPU e desbloqueio de FPS](docs/cpu-optimization-unlock-fps-2026-10-27.md).

O SDK dos milestones é preparado em `.tools/rexglue-object-motion-source`, com
os patches de pacing e teclado. A variável `SR_MEMORY_SDK_CHECKOUT` permite
escolher outro checkout isolado; [detalhes da seleção](docs/build-sdk-selection-2026-11-07.md).
Com o corpus local preparado e `SR_EMBED_SHADERS=ON` (padrão), a build gera
`superman_returns_shaders.srsl` e as bibliotecas Vulkan
`superman_returns_vulkan.srvk` e `superman_returns_vulkan_global.srvk` ao lado do
executável. O preparo inicial do corpus continua em `tools/shaders/build_corpus.ps1`.
As builds de distribuição com `SR_EMBED_SHADERS=OFF` não incluem essas bibliotecas.

Em 29/10, o D3D12 passou a verificar texturas intactas pelas épocas das páginas
sem consultar os locks do runtime quando a prova do upload continua válida.
Também foram corrigidos o tamanho do pacote em bits e o argumento do segundo
kick no flush XMA. Build, testes e limites da comparação de desempenho estão no
[relatório das otimizações das referências](docs/reference-optimizations-2026-10-29.md).

O renderer também evita preparar slots de textura não usados pelos shaders,
com fallback completo para shaders desconhecidos. A opção
`--sr_native_used_texture_mask=false` restaura o caminho anterior após reiniciar.
Testes e medições em [máscara de texturas usadas](docs/used-texture-mask-2026-10-29.md).

Texturas que diferem apenas em filtros, clamp ou LOD bias também compartilham
armazenamento no D3D12, preservando seus samplers e versões de conteúdo.
No Vulkan, esse compartilhamento é experimental e fica desligado por padrão
após regressão nos ensaios desta máquina. `SR_NATIVE_TEXTURE_STORAGE_REUSE=0`
desliga nas duas APIs; `=1` força nas duas. Defina a variável antes de iniciar.
Testes e limites em [compartilhamento de texturas](docs/texture-storage-reuse-2026-10-29.md).

O reaproveitamento de bancos por constantes usadas pelo shader está
**experimental e desligado por padrão**: eliminou escritas, mas piorou os dois
pares D3D12 medidos. Pode ser testado com `SR_NATIVE_USED_CONSTANT_MASK=1`;
no Vulkan portável depende também de `SR_VULKAN_CONSTANT_BANK_CACHE=1`.
[Validação e medições](docs/used-constant-mask-2026-10-29.md).

O runtime do build padrão também drena o PCM XMA já decodificado quando a
entrada acaba, respeitando espaço/padding e retornando se não houver progresso.
[Correção e testes de drenagem XMA](docs/xma-pending-drain-2026-10-30.md).

A última etapa, atualizações seletivas de texturas, está implementada nas duas
APIs e é experimental (`SR_NATIVE_TEXTURE_UPDATES=1`, padrão desligado).
Ela reaproveita recursos compatíveis após concluir seu uso e preserva versões
pendentes; o decode continua completo. [Implementação e testes](docs/texture-updates-2026-10-30.md).

No Windows, o monitor de memória agrupa consultas e proteção por regiões,
preservando os limites observados e os direitos de cada alias. Esse caminho
fica ligado por padrão; `SR_TRACKING_BATCH_ARM=0` restaura o legado após
reiniciar. Nos ensaios, o ganho mais claro foi remover pausas longas em Compare;
o FPS normal variou entre pares. [Pesquisa e benchmarks de CPU](docs/cpu-web-bench-2026-10-30.md).
Para repetir A/B sequencial sem instrumentação: `python tools/bench/cpu_web_sweep.py --suite arm --blocks 3 --cpu-profile 0`.

DLSS Quality funciona no renderer nativo **D3D12**, com SDK oficial instalado e
GPU RTX compatível. O build detecta o SDK local; `SR_DLSS=OFF` permite desabilitar
o suporte. Ative NVIDIA DLSS no menu ou use `--sr_dlss=quality`. Há movimento
apenas de câmera, portanto objetos em movimento ainda podem deixar rastros.
[Correção e validação na RTX 2060](docs/dlss-gpu-validation-2026-10-30.md).

No renderer nativo, num i5-13420H + Intel UHD, o quadro é limitado pela GPU integrada: a cena principal ocupa ~72% do tempo de GPU. O trabalho de CPU do worker D3D12 fica em ~13 ms por quadro. Números atuais na seção [Benchmark](#benchmark); análise em [pistas de desempenho de 28/10](docs/perf-hunt-game-xenia-2026-10-28.md).

As medições abaixo são históricas e registram explicitamente os limites usados. Medido no fechamento do ciclo 3 em 2026-10-06 no mesmo i5-13420H + Intel UHD, com `tools\bench\bench_api.ps1` (New Game, 20 s parado e 20 s andando, janela 1280x720, limite de 30 FPS; o script só mede depois de ver o HUD do jogo na tela):

| Renderer | Parado | Andando | Observação |
| --- | --- | --- | --- |
| `native`, Direct3D 12 | 25,5 FPS | 27,5 FPS | execução final; GPU a 72–77%; resultados históricos ~30 FPS variam com a cena |
| `native`, Vulkan (ciclo 3, 2026-10-06) | 17,4 / 17,6 FPS | 18,4 / 17,5 FPS | duas execuções seguidas; gates de imagem PASS; gravação ~28–32 ms; meta ≥ 29 FPS não atingida |

O ciclo 3 reduziu o custo da gravação Vulkan de ~50–56 ms para ~28–32 ms, mantendo texturas exatas por quadro e posse dos recursos até o fence. O FPS ainda depende do worker de replay, da captura na thread do jogo e da GPU. No fechamento, o D3D12 mediu 25,5 FPS parado e 27,5 andando; a câmera variável impede concluir ausência de regressão com uma única execução. Resultados por tarefa e limitações dos testes estão no [spec do ciclo 3](docs/superpowers/specs/2026-10-06-vulkan-fps-parity-cycle3-design.md#resultado-2026-10-06-ciclo-3). Novas otimizações exigem uma decisão de escopo.

#### Backend Xenos (compatibilidade)

O backend `xenos` emula a GPU do Xbox 360 e só roda quando você o escolhe. Ele não é o foco do projeto e é bem mais pesado que o nativo: numa GPU integrada fica a ~98% nas cenas 3D. As opções abaixo valem **só para ele**. Medições num i5-13420H com Intel UHD:

| Modo de render (`--render_target_path_d3d12`) | Vídeos de abertura | Cena 3D (tela de título) |
| --- | --- | --- |
| `rov` (padrão do runtime) | 30 FPS | ~2 FPS |
| `rtv` (padrão deste projeto) | ~16 FPS | ~10 FPS |

Neste hardware o RTV ficou bem à frente, então o jogo aplica por padrão, em `port/src/superman_returns_app.h`: `render_target_path_d3d12=rtv`, `depth_float24_convert_in_pixel_shader=true` (sem ela o céu e o fundo ficam pretos no `rtv`) e `native_stencil_value_output_d3d12_intel=true` (dica do Xenia para GPUs Intel, [xenia-canary#542](https://github.com/xenia-canary/xenia-canary/issues/542): 7,6 → 10,2 FPS na rua). Em outras GPUs o ROV pode se sair melhor: qualquer opção passada na linha de comando prevalece, por exemplo `run.cmd --sr_renderer=xenos --render_target_path_d3d12=rov`.

Se o D3D12 nativo ficar em 9–11 FPS com a GPU a 100%, o jogo provavelmente está no backend Xenos: confira o log (veja [Solução de problemas](#solução-de-problemas)).

Para medir, `F3` abre um painel com o FPS do jogo, e `set SR_LOG_FPS=1` antes de rodar grava o FPS em `logs/game.log` a cada 2 s. `F4` abre as configurações do runtime.

#### Presets (`sr_preset`)

`--sr_preset=quality` (padrão) mantém o visual atual; `--sr_preset=performance` hoje não muda nada (o `sr_post_effects=false` foi retirado do preset após a validação abaixo); `--sr_preset=custom` não altera nenhuma opção. O preset só preenche opções que continuam no padrão: uma opção passada na linha de comando, no ambiente ou no `.toml` prevalece. `sr_render_scale` ainda é experimental e nenhum preset o altera. Detalhes e limitações em [`docs/performance-design.md`](docs/performance-design.md).

#### Pós-processamento (`sr_post_effects`, experimental, não validado)

`--sr_post_effects=false` (padrão `true`, exige reiniciar) desliga a cadeia de bloom/raios de luz. Exige o backend D3D12 em processo (`tools/setup_gpu_source.ps1` antes do `build.cmd`); sem ele a opção é ignorada com aviso no log. Com a opção desligada, o processador de comandos do projeto pula os quads (primitiva 13 = *quad list*) das superfícies menores que a cena (640, 320, 160 e 80 pixels de largura) e o resolve que segue cada um. Os passes na superfície de 1280 (entre eles a composição final) e o HUD continuam. A lista fica em [`port/src/native_renderer/post_effects.h`](port/src/native_renderer/post_effects.h) e foi derivada do trace [`docs/data/gpu_groups_gameplay_intel_uhd.csv`](docs/data/gpu_groups_gameplay_intel_uhd.csv). **Validado em 2026-09-29 (i5-13420H + Intel UHD, `post_effects_check.ps1`, 2 pares): nenhum ganho de FPS (−1% parado, −6% andando, dentro do ruído) e imagem corrompida com a opção desligada (ruído na tela: os resolves pulados deixam lixo nas texturas que a composição final lê). Não use `false` até a opção ser refeita.** O teste anterior que pulou todos os draws de primitiva 13 (inclusive os de 1280 e o HUD) deu 8,4 FPS contra 7,1, com imagem não verificada; não é uma estimativa desta opção.

Para validar em casa: `powershell -File tools\bench\post_effects_check.ps1 -Pairs 2 -Trace`. O script roda o `tools\bench\bench.ps1` com a opção ligada e desligada, compara os screenshots (`logs\post_effects_<nome>_*_diff.png`), confere no log quantos passes foram pulados e, com `-Trace`, lista a ordem dos passes de um quadro com `tools\bench\post_effects_trace.py`. Se a imagem quebrar (tela preta, brilho congelado ou lixo), o relatório do trace indica quais passes mantidos leem as texturas que deixaram de ser atualizadas.

### Desenvolvimento do renderizador próprio

O modo experimental `--sr_renderer=trace` já usa um processador de comandos do projeto. Ele registra draws, cópias, swaps, hashes de shaders e estados gráficos, mas **ainda delega a renderização ao backend Xenos D3D12**. É uma ferramenta de migração, sem ganho de FPS esperado. O modo padrão é `native` (veja abaixo).

Para compilar o modo de captura, execute `powershell -File tools\setup_gpu_source.ps1` antes de `build.cmd`. O script baixa somente o código gráfico do ReXGlue v0.10.0 para `.tools/`. Para capturar 120 quadros de gameplay após o início de um jogo novo, execute `powershell -File tools\analysis\capture_gpu_trace.ps1 -Name gameplay -Gameplay -Frames 120`. O script fecha o processo que iniciou e grava o CSV bruto, o resumo e uma imagem de referência em `logs/`. Veja a [análise e os critérios de migração](docs/native-renderer.md).

#### Ferramentas de otimização para rodar em casa

- `powershell -File tools\bench\bisect_codegen_flags.ps1`: testa cada opção de registrador do codegen (`cr_as_local`, `ctr_as_local`, `xer_as_local`, `reserved_as_local`, `non_argument_as_local`) sozinha — codegen, `build.cmd`, boot com `--sr_skip_intro=true` e `tools\bench\bench.ps1` se bootar — e grava `logs\codegen_bisect.csv`. Restaura o manifesto e recompila no final. Ligadas juntas, elas deixaram o jogo sem nenhum quadro.
- `python tools\analysis\find_spin_loops.py`: lista em `port\generated\default\` laços curtos de espera ativa (com `db16cyc` ou que só releem memória e comparam) em `logs\spin_loops.csv`, candidatos a hooks de espera real. É análise estática: confirmar com um perfil antes de criar hooks.

### Teclado e mouse (padrão)

Os atalhos vêm do ReXGlue SDK v0.10.0. Cada botão aceita várias teclas separadas por vírgula.

| Controle Xbox 360 | Teclado / mouse |
| --- | --- |
| Analógico esquerdo | `W` `A` `S` `D` |
| Analógico direito (câmera) | Mouse ou setas `↑` `↓` `←` `→` |
| Clique no analógico esquerdo (L3) | `F` |
| Clique no analógico direito (R3) | `K` |
| A | `Espaço` ou `;` |
| B | `Backspace` ou `'` |
| X | `L` |
| Y | `P` |
| LT (gatilho esquerdo) | `Q` ou `I` |
| RT (gatilho direito) | `E` ou `O` |
| LB (ombro esquerdo) | `1` |
| RB (ombro direito) | `3` |
| D-pad | `Shift` + setas |
| Start | `Enter` ou `X` |
| Back | `Tab` ou `Z` |

As ações de cada botão são as do jogo original no Xbox 360. Para mudar um atalho, passe a opção correspondente, por exemplo:

```bat
run_keyboard.cmd --keybind_a=Space,LMB --keybind_x=RMB --mnk_sensitivity=1.5
```

Opções disponíveis: `--keybind_a`, `_b`, `_x`, `_y`, `_left_trigger`, `_right_trigger`, `_left_shoulder`, `_right_shoulder`, `_lstick_up/down/left/right/press`, `_rstick_up/down/left/right/press`, `_dpad_up/down/left/right`, `_back`, `_start`, `_guide`. As teclas aceitam letras e números, `Space`, `Return`, `Tab`, `Backspace`, `Escape`, setas (`Up`, `Down`, `Left`, `Right`), combinações com `Shift+`/`Control+`/`Alt+` e os botões do mouse `LMB`, `RMB`, `MMB`. `Shift`, `Ctrl` e `Alt` também podem ser usados sozinhos, como botão (por exemplo `--keybind_a=Shift`); um modificador usado assim não bloqueia os outros binds (WASD continua respondendo com ele pressionado). Sem bind assim, a comparação de modificadores é exata, e por isso as setas ficam livres para o D-pad em `Shift` + setas. Sem `--mnk_mouse`, a câmera fica só nas setas. `--mnk_sensitivity` ajusta a velocidade do mouse (padrão `1.0`).

## Estrutura

No repositório (versionado):

- `port/`: projeto CMake e manifesto ReXGlue (`port/src/native_renderer/` é o renderer nativo; `port/src/graphics/vulkan/` é o backend Vulkan).
- `launcher/`: launcher WPF ([launcher/README.md](launcher/README.md)).
- `tools/`: scripts de apoio, com índice em [tools/README.md](tools/README.md): compilar e publicar na raiz, `bench/` (medir desempenho), `analysis/` (capturas e análises), `shaders/` (corpus) e `release/`. `tools\clean.ps1` apaga o que é gerado.
- `tests/`: testes que não precisam do jogo (renderer nativo, Vulkan, shaders, launcher, ferramentas).
- `docs/`: documentação técnica, a página do instalador (GitHub Pages) e as notas de sessão em `docs/checkpoints/`.
- `build.cmd`: configura e compila a versão Windows x64.
- `run.cmd` / `run_keyboard.cmd`: iniciam o jogo com controle ou com teclado e mouse.

Só na sua máquina (ignorado pelo Git, recriável, exceto `game/`):

- `game/`: arquivos extraídos da ISO.
- `.tools/`: ferramentas e SDK baixados (clang, ReXGlue, DXC, cabeçalhos Vulkan).
- `port/out/build/`: o executável do jogo (`win-amd64-release` é o build padrão; `win-amd64-dist` é o de empacotamento).
- `port/generated/`: o C++ gerado a partir do `default.xex`.
- `build/`: testes e builds avulsos (`tests-native`, `tests-vulkan`, `vulkan-game`) e, em `vulkan-m2` e `vulkan-m3-runtime`, o tradutor de shaders e o cache do Vulkan em desenvolvimento.
- `artifacts/`: corpus de shaders e launcher gerados pelos scripts.
- `logs/`: logs, screenshots do bench, dumps de shaders de runtime e `bench_results.csv`. Os dumps de shaders (`native_shaders`, `rt_corpus3`, `rt_shaders2`) e `port/logs` são entrada do `tools\shaders\build_corpus.ps1`: não os apague.

## Preparação no Windows

1. Instale Visual Studio Build Tools com a carga de trabalho C++ e o Windows SDK.
2. Extraia o [ReXGlue SDK v0.10.0 para Windows](https://github.com/rexglue/rexglue-sdk/releases/tag/v0.10.0) em `.tools/rexglue-sdk/`, deixando `rexglue.exe` em `.tools/rexglue-sdk/win-amd64/bin/`.
3. Extraia o pacote portátil [Clang/LLVM 23.1.2 x86_64 Windows](https://github.com/llvm/llvm-project/releases/tag/llvmorg-23.1.2) em `.tools/`, deixando `clang++.exe` em `.tools/clang+llvm-23.1.2-x86_64-pc-windows-msvc/bin/`.
4. Extraia sua própria ISO com [xdvdfs](https://github.com/antangelo/xdvdfs): copie `default.xex` para `game/default.xex` e `DATA/` para `game/DATA/`.
5. Execute `build.cmd` na raiz do projeto. O executável, quando compilado, fica em `port/out/build/win-amd64-release/`. O `build.cmd` compila com o backend Vulkan por padrão (e baixa os cabeçalhos Vulkan com `tools\setup_vulkan.ps1` na primeira vez); use `set SR_VULKAN=OFF` antes dele para compilar só o D3D12.
6. Gere a biblioteca de pré-shaders com `powershell -File tools\shaders\build_corpus.ps1` (veja [Pré-shaders](#pré-shaders-sr_native_preshaders)); sem ela o renderer nativo não tem como desenhar.

O `build.cmd` usa o manifesto para regenerar o C++ automaticamente. O diretório `port/generated/default/` é descartável e não deve ser editado diretamente. Ajustes para o jogo devem ficar no manifesto, em `port/src/` ou em uma etapa de patch reproduzível.

### Renderizador nativo (padrão, experimental)

`port/src/native_renderer/` traz o renderizador D3D12 do [rexglue-native-kit](https://github.com/crazyriddler/rexglue-native-kit), que intercepta as funções Direct3D do XDK e desenha sem emular a GPU Xenos. **Ele é o padrão do projeto**: o `build.cmd` compila com `SR_NATIVE=RENDERER` (e baixa o código de GPU com `tools/setup_gpu_source.ps1` na primeira vez) e `sr_renderer` vale `native`. Se o renderer não puder ser usado (build sem o código de GPU, sem a biblioteca de shaders, ou falha ao iniciar), o jogo **não troca sozinho de backend**: ele para com a mensagem `Native renderer unavailable: <motivo>` (também no log). O backend Xenos só roda quando você o escolhe. Para usá-lo: `run.cmd --sr_renderer=xenos` ou "Xenos (compatibilidade)" no launcher (com D3D12); para compilar sem o renderer: `set SR_NATIVE=OFF` antes do `build.cmd`. O renderer precisa da biblioteca de pré-shaders (abaixo). O plano, a lista de endereços e a checklist para validar em casa (`tools/native_validate.ps1`) estão em [`docs/native-port-plan.md`](docs/native-port-plan.md). Os testes que não precisam do jogo ficam em `tests/`.

#### Pré-shaders (`sr_native_preshaders`)

Como no [nfsmw-nx](https://github.com/StevensND/nfsmw-nx), os shaders do jogo são traduzidos **antes** de jogar e ficam em um arquivo local, `superman_returns_shaders.srsl`, ao lado do `superman_returns.exe`. Ele guarda cada container original (do seu jogo) junto com o DXIL já compilado. Durante o jogo, o renderer reconhece cada shader comparando o container que o Direct3D do XDK recebe com esses originais, em vez de calcular um hash da memória do jogo na hora do desenho (o Direct3D altera essas cópias, e por isso os hashes nunca batiam).

- Gerar: `powershell -File tools\shaders\build_corpus.ps1` gera a biblioteca D3D12 `.srsl` e a Vulkan `superman_returns_vulkan.srvk`, construindo o emissor Vulkan específico e copiando ambas para cada `superman_returns.exe` em `port/out/build`. `-NoSpirv` pula a geração Vulkan. Um build `SR_NATIVE=RENDERER` também gera a `.srsl` ao lado do executável.
- Sem `-DumpDir`, o script usa os dumps de runtime que existirem em `logs\` (`native_shaders\*`, `rt_corpus3`, `rt_shaders*`; veja o diagnóstico abaixo para criá-los). **Eles são necessários**: só os containers dos arquivos do jogo cobrem 185 shaders, e os que o jogo cria em tempo de execução ficam de fora; o D3D12 então mostra tela preta com som. Com os dumps do autor a biblioteca tem 362 shaders. Para usar outra pasta: `-DumpDir <pasta>[,<pasta>...]`.
- `--sr_native_preshaders=true` (padrão): usa a biblioteca se ela existir; sem ela, volta ao pack embutido e aos hashes antigos.
- `--sr_native_preshaders_path=<arquivo>`: outro caminho para a biblioteca.
- `--sr_native_pipeline_cache=true` (padrão): pré-compila no início os PSOs conhecidos. O build nativo D3D12 agora embute 376 descrições observadas (somente estados e hashes, sem código de shader); registros novos são gravados em `superman_returns_pipelines.bin` por uma thread de baixa prioridade, evitando escrita em disco no worker de renderização. `-DSR_NATIVE_PIPELINE_SEED=<arquivo>` substitui a base e `-DSR_NATIVE_EMBED_PIPELINE_SEED=OFF` desativa a base embutida no CMake.
- `--sr_native_shared_staging=true` e `--sr_native_resolve_identity_cache=true` (padrão D3D12, exigem reinício): montam constantes em memória CPU antes do upload e mantêm resolves separados por identidade completa. Para investigar regressões, cada opção pode ser desligada individualmente.
- Diagnóstico: com `--sr_native_dump_shader_dir=logs\native_shaders`, os containers não reconhecidos vão para `logs\native_shaders\unmatched\`; `python tools\shaders\make_preshaders.py --diagnose logs\native_shaders\unmatched` mostra o original mais próximo e as palavras que diferem.

A biblioteca contém dados derivados do jogo: não a envie para o Git.

### Renderizador nativo Vulkan (experimental)

O mesmo renderer nativo também pode desenhar com Vulkan, em vez de D3D12. É o padrão do launcher, mas continua experimental e, em GPU integrada, bem mais lento que o D3D12 (veja [Desempenho](#desempenho)). Os detalhes, as otimizações e o que ainda falta validar estão em [`docs/vulkan-m3.md`](docs/vulkan-m3.md) (e em `vulkan-m1.md` e `vulkan-m2.md`).

O Vulkan também carrega pré-shaders em `superman_returns_vulkan.srvk`, ao lado do executável. O instalador do navegador pode gerá-los com WebAssembly a partir dos seus arquivos `.AST`, incluí-los no pacote ou salvar somente a biblioteca. Shaders ausentes continuam sendo compilados ao jogar; os pipelines do driver continuam específicos da GPU. Geração local, cobertura e testes em [pré-shaders Vulkan](docs/vulkan-preshaders.md).

- Selecionar: `--sr_native_api=vulkan` (precisa de `--sr_renderer=native`). `--sr_native_vulkan_gpu_uuid=<32 dígitos hex>` escolhe a GPU pelo UUID Vulkan que aparece no log; o LUID do DXGI não vale aqui.
- Compilar: o `build.cmd` já inclui o Vulkan (`SR_VULKAN=ON`). Por CMake: `-DSR_NATIVE=RENDERER -DSR_VULKAN_FOUNDATION=ON -DSR_VULKAN_GAME=ON`. Sem esse build, pedir Vulkan é um erro explícito.
- Não há fallback: se o Vulkan não iniciar, o jogo para com o motivo. Ele também não volta para D3D12 nem para Xenos.
- Opções que o Vulkan ainda não implementa (FXAA, SSAO, LSFG, modo A/B, escala interna, MSAA, qualidade de sombras e de bloom, filtro anisotrópico, antialiasing de folhagem) são recusadas com mensagem em vez de serem ignoradas. O launcher as mantém no padrão do jogo.
- Shaders: são traduzidos no seu PC na primeira execução e ficam em cache (`shader_cache\vulkan` na release; `build/vulkan-m3-runtime` no repositório). A primeira execução leva alguns minutos. Em desenvolvimento ele usa o Python do PATH, o XenosRecomp corrigido e o DXC; a release empacota um Python próprio. Para preparar as ferramentas no repositório: `powershell -File tools\build_vulkan_m2.ps1`.
- Diagnóstico: `SR_VULKAN_PROFILE=1` registra a divisão do tempo por quadro; `SR_VULKAN_DUMP_FRAME=<n>` (ou `SR_VULKAN_DUMP_TRIGGER=<arquivo>`, com `SR_VULKAN_DUMP_DIR`) grava os draws e as texturas de um quadro.
- Testes: `powershell -File tools\verify_vulkan_m3.ps1` roda as suítes nativa, Vulkan e de texturas, os scripts de shader e os testes do launcher.

## Solução de problemas

O log fica em `logs/game.log` (ao lado do executável quando aberto pelo launcher).

| Sintoma | Causa provável | O que fazer |
| --- | --- | --- |
| D3D12 em 9–11 FPS, GPU a 100% | Rodando no backend Xenos. Versões antigas voltavam sozinhas para ele quando o renderer nativo falhava na inicialização (por exemplo, `invalid launcher GPU identity`). | Atualize para uma build com a correção do commit `bfa3e87`. Hoje o jogo para com `Native renderer unavailable` em vez de trocar de backend. |
| Tela preta, só o som toca (D3D12) | Biblioteca de pré-shaders incompleta: o log traz muitos `shader ... not in the pre-shader library` e `unsupported pipeline`. | Rode `tools\shaders\build_corpus.ps1` com os dumps de runtime disponíveis (veja [Pré-shaders](#pré-shaders-sr_native_preshaders)) e confira a contagem `pre-shaders: N shaders` no log. |
| Vulkan lento ou o jogo fecha logo ao abrir | Tradução de shaders na primeira execução, ou falta de Python, DXC ou GPU Vulkan 1.1. | Aguarde alguns minutos na primeira vez e leia as linhas `native Vulkan:` do log. Em GPU integrada, use D3D12. |

## Próximos marcos técnicos

1. Validar a imagem do renderer nativo (iluminação, geometria deformada, pipelines ausentes) contra o backend Xenos. A arquitetura e os critérios de aceite estão em [`docs/native-renderer.md`](docs/native-renderer.md).
2. Fechar o M3 do Vulkan (cenas, HUD, War World, ciclo de vida da janela) e reduzir o custo de gravação por quadro; hoje ele é bem mais lento que o D3D12 em GPU integrada.
3. Testar menus, entrada e gameplay real de ponta a ponta; só considerar o jogo jogável após essa validação.

Os arquivos originais do jogo não são incluídos no projeto.
