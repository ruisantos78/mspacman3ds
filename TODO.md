# mspacman3ds — Final Product TODO (revisto)

Diagnóstico da build anterior: tela preta (renderer/HUD stub), ícone/banner copiados do Pitfall,
labirinto derivado de bits crus (injogável), player preso a 1D. Tudo refeito abaixo.

- [x] types.hpp: coordenadas XZ, direções cardinais, InputState com 4 direções + circle axis
- [x] map_data.hpp (gerado por script): 4 labirintos 28x31 validados (BFS alcança todos os dots, 4 power pellets, casa/túnel)
- [x] models: paredes voxel rosas (estilo screenshot), chão, dots, power pellet, Pac-Man, fantasmas, fruta (cereja)
- [x] world: grade do labirinto, pellets, fantasmas com IA (chase/scatter/frightened/eaten/pen), túnel com wrap, fruta
- [x] player: movimento cardinal clássico com fila de direção, câmera FP com yaw suavizado, coleta, vidas, extra life
- [x] renderer3d REAL: alvos C3D, shader, FOV/eye split, paredes/dots/fantasmas/MPac em 1ª pessoa, fog
- [x] hud2d REAL: menu/options/pause/gameover bilíngue (citro2d), HUD score/vidas/rack, minimapa do labirinto
- [x] audio: SFX Pac-Man (waka, power, ghost eaten, death, extra life, fruit, start)
- [x] main: init order PICA200, READY/PLAYING/DYING/LEVELCLEAR, high score
- [x] Assets próprios via Lemonade: icon 48x48, banner 256x128, banner.wav (tema chiptune)
- [x] make limpo sem erros; teste de lógica no host (mock 3DS): movimento/coleta/IA/morte/túnel/level-clear OK
- [x] make final + .cia enviado via FTP para /cia do 3DS (192.168.1.96:5000)

## Revisão 2 (feedback do usuário)
- [x] Labirinto refeito a partir do screenshot arcade (decode 28x31 por tiles) — zero becos sem saída nos 4 racks (validador BFS + dead-end)
- [x] Direcionais relativos à câmera (Up=frente, Down=tras, Left/Right=virar 90° em relação à direção atual; edge-triggered)
- [x] Câmera em 3ª pessoa próxima (chase cam suavizada, olhos compartilhados entre os olhos 3D)
- [x] Ms Pac-Man voxel arredondada (grade fina 11x11, esferas por camadas, cunha de boca, laço rosa)
- [x] Teste de host atualizado (giros relativos Left/Right) + build limpo + FTP

## Revisão 3 (feedback do usuário)
- [x] Muros baixos (1.15m) + pequena elevação (pilar) nas esquinas convexas marcando entradas/curvas
- [x] Fog estendido (20m→75m) para ver fantasmas chegando de longe
- [x] Velocidades reduzidas (jogador 10.8 m/s, fantasmas 8.8 m/s base)
- [x] Correção do freeze de startup: Makefile sem dependência de headers recompilava objetos com layouts incompatíveis (struct Player) — dependências de headers adicionadas + build limpo
