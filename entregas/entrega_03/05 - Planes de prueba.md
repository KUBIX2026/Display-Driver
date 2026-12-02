# Plan de pruebas del Display Driver — versión final

Cada fila de este plan indica **qué se comprueba**, **qué se le manda al módulo**, **qué debe pasar** y si la prueba **ya se hizo**. Todas las pruebas de simulación están en [`codigos_verilog_sim/`](codigos_verilog_sim) y se ejecutan con un solo comando.

> Plan de la primera versión: [entrega 01](../entrega_01/05%20-%20Planes%20de%20prueba.md).

## 1. Cómo ejecutar

Desde `codigos_verilog_sim/`:

```
make sim       # corre las 7 pruebas y compara con el modelo en Python
make report    # síntesis y place & route: recursos y frecuencia
```

Se necesitan `iverilog`, `yosys`, `nextpnr-ecp5` y `python3`. Las pruebas se ejecutan desde esa carpeta porque el módulo lee `assets/*.hex` con ruta relativa.

## 2. Pruebas de simulación

| # | Prueba (archivo) | Qué se manda | Qué debe pasar | Hecha |
|---|---|---|---|---|
| P01 | `spi_receiver_TB` | Una trama válida de 40 bits (`01 00 02 0A 14`) | El receptor entrega los 40 bits recibidos sin modificar | ✔ |
| P02 | `spi_invalid_TB` | 15 casos: trama válida de 40 bits; incompleta (39) y excedida (41); orden desconocida; `COMMIT` con dato; `SET_BG` fuera de rango y con byte reservado; `SET_SPRITE`/`HIDE_SPRITE` con slot ≥ 16; `SET_TEXT_CELL`/`HIDE_TEXT_CELL` con celda ≥ 64 | Cada caso marca error, **no modifica** ningún registro (fondo, slot 0, celda 0) y el error queda marcado | ✔ |
| P03 | `top_TB` | Escena completa: fondo, dos sprites, texto y `COMMIT`; espera 6 ms | Ningún error de protocolo | ✔ |
| P04 | `framebuffer_TB` | `SET_BG` 0 a 3, cada uno con `COMMIT` | `init_done` se activa y los 4096 píxeles del buffer coinciden con el fondo, para los 4 fondos | ✔ |
| P05 | `pending_commit_TB` | Un segundo `COMMIT` (otro fondo) **durante** la composición del primero | Queda pendiente; el primer cuadro conserva su fondo; el segundo render empieza al cambiar de buffer y usa el fondo nuevo | ✔ |
| P06 | `hw_check_TB` | Fondo 0, pala en (4, 24), pelota en (30, 30), "P" en la celda 0; se lee lo que sale por los pines del panel | La pala sale en las columnas 4–7, la pelota en 30–33 y la "P" en las filas 0 y 1 en las columnas exactas. Comprueba también que cada línea tenga 64 relojes | ✔ |
| P07 | `spec_rules_TB` + `tools/ref_model.py` | Una escena con 10 sprites y texto que ejercita las reglas: prioridad (slot 0 sobre slot 1), recorte por la izquierda (X = −2), por arriba (Y = −2) y por la derecha/abajo (62, 62), sprite fuera de pantalla (70, 10), transparencia (damero sobre pala), `HIDE_SPRITE` y sprite sobre texto | Los **4096 píxeles** que salen por los pines coinciden con un modelo en Python escrito aparte, a partir de las reglas de la especificación | ✔ |

**Cómo funciona P07:** `spec_rules_TB` imprime el cuadro que sale por los pines del panel (`W` blanco, `Y` amarillo, `.` apagado). `ref_model.py` calcula el mismo cuadro con las reglas de la especificación (fondo → texto → sprites 15…0, recorte, transparencia) leyendo los mismos `.hex`, y `make sim` compara los dos.

## 3. Síntesis (`make report`)

| Qué se comprueba | Resultado | Hecha |
|---|---|---|
| El diseño cabe en la ECP5-25K | 29 de 56 EBR (51 %) · 7 558 LUTs (31 %) · 4 362 registros (17 %) | ✔ |
| Cumple el reloj de 25 MHz | 73,96 MHz máximos → pasa con margen | ✔ |
| Todos los pines tienen restricción | Sin avisos de pines libres (`init_done` y `error_flag` no son pines) | ✔ |

## 4. Prueba en hardware

| Qué se comprueba | Cómo | Resultado | Hecha |
|---|---|---|---|
| El panel muestra fondo, sprites y texto mandados por SPI | ESP32 (1 MHz) conectada a la Colorlight 5A-75E y al panel HUB75 | Imagen estable y orientada correctamente (el texto se lee de izquierda a derecha) | ✔ |
| Los sprites se mueven y reaccionan al usuario | Programas de [`firmware/display_test/`](firmware/display_test): Pong y Space Invaders con teclado Bluetooth; disparo con el botón en D4 | Pala, pelota, balas y texto se dibujan y se mueven con las órdenes SPI | ✔ |
| Prioridad entre capas en el panel | `layer_priority_test` | Sprites sobre texto y texto sobre fondo | ✔ |

> Pendiente: guardar foto y video de estas pruebas en `evidencia/` y enlazarlos aquí.

## 5. Problemas que las pruebas ayudaron a encontrar

| Problema | Cómo se encontró | Solución |
|---|---|---|
| La imagen salía **corrida 2 columnas** (cada sprite aparecía 2 píxeles a la izquierda de su posición) | `hw_check_TB` (la pala debía estar en las columnas 4–7 y salía en 2–5) | Se alinearon los contadores de fila, dirección y PWM con el inicio de cada línea de 64 ciclos |
| El diseño **no cabía en la FPGA** (113 % de LUTs; ningún EBR) | Síntesis (`make report`) | Memorias con lectura síncrona (EBR), framebuffer partido en dos mitades y registros de 1 ciclo en las señales de control. Ahora 31 % de LUTs |
| Con Yosys 0.33 el diseño volvía a **no colocar** (13 563 LUTs) | `make report` en la máquina de desarrollo | Atributo `keep_hierarchy` en el compositor: 7 558 LUTs |

## 6. Pruebas pendientes

| # | Prueba | Motivo |
|---|---|---|
| P08 | Recepción SPI a 5 MHz (el máximo del diseño) con distintas fases de reloj | Hoy todo se probó a 1 MHz |
| P09 | Reforzar la detección de fallos en las pruebas | Algunos testbenches avisan con `ERROR` o `ERRFLAG` y el Makefile solo se detiene con `FAIL` |
| P10 | `STATUS` por bus y `MISO` | Quedan para la integración con el SoC femtoRV32 |
