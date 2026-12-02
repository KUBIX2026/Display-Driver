# Entrega 03: Display Driver (PPU) — implementación final

**Consola NoNIENTENDO · Diseño Digital 1**

Responsable del módulo: Felipe Diaz

Esta es la **entrega final** del Display Driver. Todo lo que está en esta carpeta describe lo que realmente está implementado, y **los diagramas, los documentos y el código coinciden entre sí**. Las entregas [01](../entrega_01/README.md) y [02](../entrega_02/Readme.md) son el proceso que llevó hasta aquí; las versiones antiguas de los diagramas de esta entrega están en [`legacy/`](legacy).

## ¿Qué hace el módulo?

El Display Driver es la **unidad de video (PPU)** de la consola. La lógica del juego no le manda imágenes: le manda **órdenes cortas por SPI** (qué fondo, qué sprite en qué posición, qué texto) y el Display Driver se encarga de:

- dibujar el fondo, el texto (fuente de 8×8) y los sprites (con transparencia, recorte y prioridad entre ellos);
- guardar la escena terminada en un buffer y mostrarla de una vez (doble buffer, sin parpadeos);
- enviarla al panel HUB75 de 64×64 con color mediante PWM.

## Estructura de la carpeta

```text
entrega_03/
├── README.md                          ← este documento
├── 00 - Protocolo de comunicación del Display Driver.md
├── 01 - Display Driver timing controller.md
├── 02 - Diagramas de flujo.md
├── 03 - Especificación del Display Driver.md
├── 04 - Diagramas display driver.md
├── 05 - Planes de prueba.md
├── 06 - Seguimiento del Display Driver.md
├── diagramas/                         ← diagramas finales (fuentes .mmd)
├── codigos_verilog_sim/               ← RTL, pruebas, Makefile, assets y herramientas
├── firmware/                          ← programas de prueba para la ESP32
└── legacy/                            ← diagramas y documentos anteriores (no vigentes)
```

## Documentos de la entrega

| Documento | Qué explica |
|---|---|
| [00 - Protocolo de comunicación](00%20-%20Protocolo%20de%20comunicaci%C3%B3n%20del%20Display%20Driver.md) | La trama SPI de 40 bits, las 6 órdenes con ejemplos y las señales HUB75 de salida |
| [01 - Timing controller](01%20-%20Display%20Driver%20timing%20controller.md) | Cómo se genera el barrido del panel, el PWM y el refresco de 381 Hz |
| [02 - Diagramas de flujo](02%20-%20Diagramas%20de%20flujo.md) | El flujo del programa: de la energía al panel, recepción de una trama, composición y barrido |
| [03 - Especificación](03%20-%20Especificaci%C3%B3n%20del%20Display%20Driver.md) | Qué hace el módulo, órdenes, registros, memorias, reglas de dibujo y números |
| [04 - Diagramas](04%20-%20Diagramas%20display%20driver.md) | Arquitectura: contexto, bloques, máquinas de estado, datapath, decisiones de diseño y trazabilidad |
| [05 - Planes de prueba](05%20-%20Planes%20de%20prueba.md) | Qué se probó, cómo, y el resultado |
| [06 - Seguimiento](06%20-%20Seguimiento%20del%20Display%20Driver.md) | Estado de cada tarea |

## Arquitectura en una vista

> Verde: bloque implementado y probado · Amarillo: registros y memorias.

```mermaid
flowchart LR
    RX["Receptor SPI<br/>spi_receiver.v"]:::ok
    DEC["Decodificador de órdenes<br/>spi_decoder.v"]:::ok
    REG["Registros shadow<br/>fondo · 16 sprites · 64 celdas de texto<br/>(scene_compositor.v)"]:::mem
    EST["Estado del sistema<br/>init_done · error_flag<br/>(señales internas)"]:::mem
    ROM[("Memorias fijas en EBR<br/>fondos · sprites · fuente")]:::mem
    META["Tabla de tamaños de sprites<br/>(en LUTs)"]:::mem
    COMP["Compositor<br/>scene_compositor.v<br/>fondo → texto → sprites"]:::ok
    FB[("Framebuffer A / B<br/>2 × (2048 + 2048) × 16 bits<br/>8 EBR")]:::mem
    SCAN["Barrido HUB75 + PWM<br/>scan_counter.v · panel_pwm.v · delay_unit.v"]:::ok
    PAN["Panel"]:::pan
    RX --> DEC --> REG --> COMP
    DEC -.->|errores| EST
    COMP -.->|init_done| EST
    ROM --> COMP
    META --> COMP
    COMP --> FB --> SCAN --> PAN
    classDef ok fill:#4CAF50,stroke:#2e7d32,color:#fff;
    classDef mem fill:#FFF3B0,stroke:#b59b00,color:#000;
    classDef pan fill:#ECECFF,stroke:#9370DB,color:#000;
```

## Órdenes SPI

| Orden | Nombre | Qué hace |
|---|---|---|
| `0x01` | `SET_SPRITE` | Pone un sprite en un slot (0–15), con posición X, Y con signo |
| `0x02` | `SET_BG` | Elige el fondo (0–3) |
| `0x03` | `COMMIT` | Muestra todo lo configurado |
| `0x04` | `HIDE_SPRITE` | Oculta el sprite de un slot |
| `0x05` | `SET_TEXT_CELL` | Escribe un carácter con color en una de las 64 celdas de texto |
| `0x06` | `HIDE_TEXT_CELL` | Oculta una celda de texto |

El slot 0 se dibuja encima de los demás. Orden de capas: sprites > texto > fondo. El color `0x0843` (`#0F081F`) es transparente.

## Código incluido

| Archivo | Qué hace |
|---|---|
| [`top.v`](codigos_verilog_sim/top.v) | Une todos los módulos y alinea las señales del panel |
| [`spi_receiver.v`](codigos_verilog_sim/spi_receiver.v) | Sincroniza SPI y recibe la trama de 40 bits |
| [`spi_decoder.v`](codigos_verilog_sim/spi_decoder.v) | Separa la orden y los datos y valida la trama |
| [`scene_compositor.v`](codigos_verilog_sim/scene_compositor.v) | Registros, composición de fondo, texto y sprites, y doble buffer |
| [`scan_counter.v`](codigos_verilog_sim/scan_counter.v) | Contadores de columna, fila y nivel PWM |
| [`panel_pwm.v`](codigos_verilog_sim/panel_pwm.v) | Convierte el color en encendido/apagado según el nivel PWM |
| [`delay_unit.v`](codigos_verilog_sim/delay_unit.v) | Genera `clk_out`, `latch` y `oe` |
| `*_TB.v` | 7 pruebas de simulación |
| [`constraints.lpf`](codigos_verilog_sim/constraints.lpf) | Asignación de pines |
| [`assets/`](codigos_verilog_sim/assets) | Fondos, sprites, tamaños y fuente (`.hex`) |
| [`tools/`](codigos_verilog_sim/tools) | `generate_assets.py` (genera los `.hex`) y `ref_model.py` (modelo de referencia) |

## Cómo simular y sintetizar

Desde `codigos_verilog_sim/`:

```bash
make sim        # pruebas de simulación + comparación con el modelo en Python
make report     # síntesis y place & route (recursos y frecuencia)
make bit        # genera el bitstream (necesita ecppack)
make program    # carga la FPGA (necesita openFPGALoader)
make assets     # regenera los .hex desde tools/generate_assets.py
```

Requisitos: `iverilog`, `yosys`, `nextpnr-ecp5`, `python3`; `ecppack` y `openFPGALoader` solo para `bit` y `program`. Los comandos se ejecutan desde esa carpeta porque el RTL lee `assets/` con ruta relativa.

## Firmware de prueba (ESP32)

Programas en [`firmware/display_test/`](firmware/display_test). **Sirven solo para comprobar que las órdenes llegan y se dibujan bien**; no forman parte del módulo.

| Programa | Qué hace |
|---|---|
| `display_test.ino` | Escena fija: fondo, sprites y texto |
| `display_test_shoot.ino/` | Demostración con botón en D4: cada pulsación dispara un sprite |
| `layer_priority_test/` | Prueba de prioridad entre capas |
| `pong_playable/` | Pong jugable con teclado Bluetooth |
| `2_games/` | Menú con Pong y Space Invaders |
| `text/` | Menú, juegos y modo de escritura de texto en vivo |

## Resultados

| Medida | Valor |
|---|---|
| Pruebas de simulación | 7 de 7 aprobadas (incluye 4096 píxeles contra un modelo de referencia) |
| Memoria EBR | 29 de 56 (51 %) |
| Lógica (LUTs) | 7 558 de 24 288 (31 %) |
| Frecuencia máxima | 73,96 MHz (objetivo 25 MHz) |
| Refresco del panel | ≈ 381 Hz |
| Prueba en hardware | Fondo, sprites y texto mostrados en el panel con una ESP32 |

## Relación con las entregas anteriores

| Entrega | Contenido |
|---|---|
| [Entrega 01](../entrega_01/README.md) | Investigación, especificación inicial y primer timing controller (diseño previo) |
| [Entrega 02](../entrega_02/Readme.md) | Prototipo con memoria de video y envío de píxeles por SPI |
| **Entrega 03** | **Versión final: la que describen estos documentos y la que se entrega** |
