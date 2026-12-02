# Timing controller del Display Driver — versión final

Este documento explica **cómo genera el módulo las señales del panel HUB75**: de dónde sale cada tiempo, cómo se obtiene el color y por qué cumple las reglas de temporización del protocolo. La explicación general del protocolo HUB75 (señales, ghosting, referencias) está en el [documento 01 de la entrega 01](../entrega_01/01%20-%20Display%20Driver%20timing%20controller.md); aquí se describe cómo quedó implementado.

Código: [`scan_counter.v`](codigos_verilog_sim/scan_counter.v), [`delay_unit.v`](codigos_verilog_sim/delay_unit.v), [`panel_pwm.v`](codigos_verilog_sim/panel_pwm.v) y la unión en [`top.v`](codigos_verilog_sim/top.v).

## 1. Idea general

El panel de 64×64 se escanea en **32 pares de filas**: en cada instante se enciende una fila de la mitad superior y la fila correspondiente de la mitad inferior (por eso hay dos juegos de señales de color, `r0 g0 b0` y `r1 g1 b1`). Para cada fila el módulo hace lo mismo:

1. Desplaza 64 columnas (un pulso de `clk_out` por columna).
2. Fija la fila con `latch`.
3. Cambia `addr` a la fila nueva mientras `oe` mantiene los LEDs apagados.
4. Enciende (`oe` = 0) y, mientras brilla, ya empieza a desplazar la fila siguiente.

Los LEDs del panel solo se encienden o se apagan. Para mostrar distintos niveles de color se repite todo el cuadro **32 veces** con un **nivel PWM** distinto (0 a 31): un canal se enciende en el nivel `n` solo si su valor es mayor que `n`. El ojo promedia las 32 repeticiones y percibe un color intermedio.

## 2. Los contadores (`scan_counters`)

| Contador | Rango | Qué cuenta |
|---|---|---|
| `col` | 0 a 63 | Columna dentro de la línea. Avanza en cada ciclo de reloj |
| `scan_row` | 0 a 31 | Fila del par que se está desplazando. Avanza al terminar cada línea |
| `pwm_level` | 0 a 31 | Nivel PWM. Avanza al terminar las 32 filas |
| `addr_out` | 0 a 31 | Fila que debe mostrarse. Se actualiza con la fila que se acaba de cargar |
| `frame_start` | pulso | Avisa que empieza un cuadro nuevo; es el punto seguro para cambiar de buffer |

`row_top` = `scan_row` y `row_bottom` = `scan_row` + 32. Con eso el compositor entrega, por una misma dirección, el píxel de la mitad superior y el de la inferior.

## 3. Estructura de una línea

Una línea dura **64 ciclos de 25 MHz** (2,56 µs). Los tiempos que se ven en el panel, según `delay_unit.v`:

| Ciclo (`col_d`) | Píxel que se desplaza | `latch` | `oe` | `addr` |
|---|---|---|---|---|
| 0 | columna 0 | 0 | 1 (apagado) | cambia a la fila ya fijada |
| 1 … 62 | columnas 1 … 62 | 0 | 0 (encendido) | estable |
| 63 | columna 63 | 1 | 1 (apagado) | estable |

> **Nota sobre `col_d`.** Las memorias del compositor se leen de forma síncrona, así que el píxel llega un ciclo después de la dirección. Por eso `top.v` pasa `col`, `addr` y `pwm_level` por registros de 1 ciclo (`col_d`, `addr_d`, `pwm_d`) y `delay_unit` trabaja con `col_d`. Las salidas de `delay_unit` también son registradas: cuando `delay_unit` ve `col_d` = 62, el pulso de `latch` aparece un ciclo después, es decir, durante el ciclo que la tabla etiqueta como `col_d` = 63. No hay ningún desfase: todas las columnas de la tabla están medidas sobre las señales que realmente ve el panel.

## 4. De dónde sale el color (`panel_pwm`)

Cada píxel llega en RGB565. El módulo usa 5 bits por canal:

| Canal | Bits usados | Valor |
|---|---|---|
| Rojo | `[15:11]` | 0 a 31 |
| Verde | `[10:6]` | 0 a 31 (se descarta el bit menos significativo del verde de RGB565) |
| Azul | `[4:0]` | 0 a 31 |

Para cada canal: `salida = (valor > nivel_pwm)`. Ejemplo: un rojo de valor 20 se enciende en los niveles 0 a 19 (20 de 32) y se apaga en los niveles 20 a 31. El brillo máximo es 31/32, porque ningún valor es mayor que 31.

Antes de que el primer fondo esté listo (`init_done` = 0), el módulo fuerza el color a 0 y la pantalla permanece apagada.

## 5. Reglas de temporización y cómo se cumplen

| Regla del protocolo | Cómo se cumple |
|---|---|
| `latch` y `addr` solo deben cambiar con `oe` deshabilitado (alto) | `latch` sube en el ciclo 63 con `oe` = 1; `addr` cambia en el ciclo 0 con `oe` = 1 |
| Algunos paneles exigen `oe` alto mientras `latch` está alto | En el ciclo 63 `latch` = 1 y `oe` = 1 a la vez |
| El tiempo de `oe` bajo debe ser igual en todas las filas | Todas las líneas son idénticas: 62 ciclos de 64 con `oe` = 0 |
| Se deben generar exactamente 64 pulsos de reloj antes del `latch` | `clk_out` = `~clk` y cada línea tiene 64 ciclos: 64 pulsos por línea. Lo verifica `hw_check_TB.v` |
| Las señales de datos dependen del reloj; las de control pueden variar de forma asíncrona | Aquí **todas** son síncronas con `clk`: no hay relojes condicionados (*gated clock*) |

En este diseño el apagado de `oe` dura 2 ciclos por línea (el ciclo 63 y el ciclo 0).

## 6. Cuentas de refresco

| Concepto | Cuenta | Resultado |
|---|---|---|
| Ciclos por línea | 64 columnas | 64 |
| Ciclos por nivel PWM | 64 × 32 filas | 2048 |
| Ciclos por cuadro | 2048 × 32 niveles | 65 536 |
| Tiempo por cuadro | 65 536 ÷ 25 MHz | 2,62 ms |
| Refresco | 25 000 000 ÷ 65 536 | ≈ 381,47 Hz |

## 7. Cambio de buffer sin parpadeo

El panel siempre lee el buffer frontal, que no cambia durante el cuadro. Cuando la nueva escena está lista, el compositor espera a `frame_start`, que ocurre en el ciclo 63 de la última línea del último nivel PWM, y cambia de buffer justo ahí. El primer píxel del cuadro siguiente ya viene del buffer nuevo, así que **ningún cuadro mezcla dos escenas**.

## 8. Verificación

- [`hw_check_TB.v`](codigos_verilog_sim/hw_check_TB.v) reconstruye lo que entra al panel por `clk_out` y comprueba que cada píxel quede en la columna correcta (con él se detectó y corrigió un corrimiento de 2 columnas en una versión anterior).
- [`spec_rules_TB.v`](codigos_verilog_sim/spec_rules_TB.v) compara los 4096 píxeles que salen por los pines contra un modelo independiente en Python.
- La validación en hardware (imagen estable y orientada correctamente) está en [`05 - Planes de prueba.md`](05%20-%20Planes%20de%20prueba.md).

Referencias del protocolo HUB75: [Moonbaseotago](http://www.moonbaseotago.com/hub75/) y [vanhunteradams](https://vanhunteradams.com/Protocols/SPI/SPI.html).
