# Seguimiento del Display Driver — estado final

Responsable del módulo: Felipe Diaz

| ID | Tarea | Estado | Dónde está |
|---|---|---|---|
| T01 | Especificación final del Display Driver | Hecho | [`03`](03%20-%20Especificaci%C3%B3n%20del%20Display%20Driver.md) |
| T02 | Protocolo de comunicación (SPI y HUB75) | Hecho | [`00`](00%20-%20Protocolo%20de%20comunicaci%C3%B3n%20del%20Display%20Driver.md) |
| T03 | Documento del timing controller | Hecho | [`01`](01%20-%20Display%20Driver%20timing%20controller.md) |
| T04 | Diagramas de flujo y diagramas de arquitectura finales | Hecho | [`02`](02%20-%20Diagramas%20de%20flujo.md), [`04`](04%20-%20Diagramas%20display%20driver.md), [`diagramas/`](diagramas) |
| T05 | Barrido HUB75 y PWM (`scan_counter`, `delay_unit`, `panel_pwm`) | Hecho | `codigos_verilog_sim/` |
| T06 | Receptor SPI y decodificador de las 6 órdenes | Hecho | `spi_receiver.v`, `spi_decoder.v` |
| T07 | Registros shadow, foto en `COMMIT` y `COMMIT` pendiente | Hecho | `scene_compositor.v` |
| T08 | Compositor: fondo, texto y sprites (prioridad, recorte y transparencia) | Hecho | `scene_compositor.v` |
| T09 | Doble buffer con cambio en `frame_start` | Hecho | `scene_compositor.v`, `top.v` |
| T10 | Memorias en EBR y cabida en la FPGA (31 % de LUTs, 29 de 56 EBR) | Hecho | [`05`](05%20-%20Planes%20de%20prueba.md), sección 3 |
| T11 | Pruebas de simulación (7) y modelo de referencia en Python | Hecho | [`05`](05%20-%20Planes%20de%20prueba.md), sección 2 |
| T12 | Prueba en hardware con ESP32 | Hecho | [`05`](05%20-%20Planes%20de%20prueba.md), sección 4 |
| T13 | Firmware de prueba (escenas, Pong, Space Invaders, texto) | Hecho | `firmware/display_test/` |
| T14 | Fotos y video de la prueba en hardware | En curso | `evidencia/` |
| T15 | Reforzar la detección de fallos en las pruebas (P09) | Pendiente | [`05`](05%20-%20Planes%20de%20prueba.md), sección 6 |
| T16 | Prueba de SPI a 5 MHz (P08) | Pendiente | [`05`](05%20-%20Planes%20de%20prueba.md), sección 6 |
| T17 | Integración con el SoC femtoRV32 (`STATUS` y bus) (P10) | Pendiente (fuera de esta entrega) | [`03`](03%20-%20Especificaci%C3%B3n%20del%20Display%20Driver.md), sección 6.2 |

## Resumen del proceso

| Entrega | Qué se hizo |
|---|---|
| [Entrega 01](../entrega_01/README.md) | Investigación del protocolo HUB75, especificación inicial y primera versión del timing controller |
| [Entrega 02](../entrega_02/Readme.md) | Prototipo con memoria de video y envío de píxeles por SPI, probado en el panel |
| **Entrega 03 (final)** | Compositor con sprites, texto y fondos, doble buffer, PWM, memorias en EBR; verificado en simulación y en hardware |
