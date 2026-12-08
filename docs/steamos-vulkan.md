# Vulkan no SteamOS

A fundação Vulkan e os testes de integração podem ser compilados no Linux sem
os arquivos do jogo. O apresentador baseado no ReXGlue já compila com a
superfície XCB usada pelo backend X11 do SDL. A ligação do executável
recompilado ainda depende da separação entre a captura dos comandos gráficos
do jogo e o código Direct3D 12 usado pelo build Windows.

A primeira meta de desempenho no Steam Deck é uma saída de **1280 × 800** com
**30 FPS** e intervalo de aproximadamente **33,3 ms por quadro**. O modo de
teste usa o mesmo controle de cadência do apresentador do jogo.

## Compilar e testar

O build de testes requer CMake 3.25+, compilador C++23, cabeçalhos Vulkan
v1.3.290 ou mais recentes, DXC para Linux com suporte a SPIR-V e cabeçalhos e
biblioteca de desenvolvimento XCB. Os testes com GPU em Linux usam
`VK_EXT_headless_surface`. Para também compilar o apresentador integrado ao
ReXGlue, passe `-DSR_VULKAN_REXGLUE_HEADERS=/caminho/sdk/linux-amd64/include`
para a versão 0.10.0 do SDK.

```bash
cmake -S tests/vulkan -B build/vulkan-linux -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DSR_VULKAN_HEADERS=/caminho/Vulkan-Headers/include \
  -DSR_VULKAN_DXC=/caminho/dxc/bin/dxc \
  -DSR_VULKAN_XCB_SMOKE=ON -DSR_VULKAN_GPU_TESTS=ON
cmake --build build/vulkan-linux
ctest --test-dir build/vulkan-linux --output-on-failure
```

Em uma sessão X11 ou XWayland, o teste abaixo abre uma janela de 1280 × 800,
apresenta quadros com Vulkan e exercita redimensionamento, ocultação e
restauração. O driver pode ajustar o tamanho da janela.

```bash
build/vulkan-linux/vulkan/sr_vulkan_smoke --steam-deck --self-test --validation
```

Para medir a cadência sem abrir uma janela, rode com `--headless` e salve os
intervalos entre chamadas Vulkan de apresentação aceitas. O CSV mede a
cadência do teste, sem medir a renderização do jogo ou o momento em que o
quadro chega ao painel.

```bash
SR_PRESENTATION_CSV=deck-smoke.csv build/vulkan-linux/vulkan/sr_vulkan_smoke \
  --headless --steam-deck --frames=300 --validation
```
