# Especificación del Display Driver (PPU) — versión final

Consola NoNIENTENDO · Diseño Digital 1

Este documento define **qué hace** el Display Driver, **cómo se le habla** y **cómo se decide que algo está bien**. Es la versión final: describe lo que está implementado en [`codigos_verilog_sim/`](codigos_verilog_sim) y coincide con los diagramas de [`04 - Diagramas display driver.md`](04%20-%20Diagramas%20display%20driver.md). La especificación inicial (diseño previo a la implementación) está en la [entrega 01](../entrega_01/03%20-%20Especificaci%C3%B3n%20del%20Display%20Driver.md); los cambios entre una y otra están en la sección 9.

---

## 1. Función

El Display Driver es el controlador de video de la consola. Hace tres cosas:

1. **Recibe órdenes por SPI** de la lógica del juego: qué fondo mostrar, qué sprite va en qué posición y qué texto escribir.
2. **Compone la imagen**: dibuja el fondo, escribe el texto con una fuente de 8×8 y pone los sprites encima (sin rectángulos negros), guarda el resultado en un framebuffer y lo muestra de una vez.
3. **Envía la imagen al panel HUB75** de 64×64, con color mediante PWM.

La lógica del juego no envía imágenes completas: solo manda identificadores, posiciones y caracteres. Los píxeles de sprites y fondos y la fuente de texto están en memorias internas de la FPGA, cargadas desde archivos `.hex`.

## 2. Restricciones y parámetros

| Parámetro | Valor |
|---|---|
| FPGA | Lattice ECP5-25K (Colorlight 5A-75E v8.2) |
| Reloj del sistema | 25 MHz |
| Panel | HUB75E 64×64, escaneo 1/32 (32 pares de filas, 64 columnas) |
| Formato de píxel en memoria | **RGB565**, 16 bits (R[15:11], G[10:5], B[4:0]) |
| Formato hacia el panel | **5 bits por canal** (R = c[15:11], G = c[10:6], B = c[4:0]) con PWM global de 32 niveles. El bit menos significativo del verde se descarta |
| Enlace de entrada | SPI esclavo, modo 0 (CPOL=0, CPHA=0), MSB primero, solo MOSI (no hay MISO) |
| Frecuencia de SCK | Diseño: hasta 5 MHz (≤ clk/5). **Validada: 1 MHz** (simulación y hardware). El receptor usa sincronizadores de 3 etapas |
| Slots de sprites activos | 16 (`N_SLOTS`) |
| Sprites en la biblioteca | Hasta 256 IDs (`sprite_meta`), 8192 píxeles en total en `sprite_rom` |
| Tamaño de sprite | Variado; el ancho y el alto vienen de la tabla de tamaños |
| Fondos en la biblioteca | 4 (`N_BG`), cada uno de 64×64 |
| Texto | 64 celdas de 8×8 píxeles (8 columnas × 8 filas de celdas), una letra por celda |
| Fuente | 256 códigos × 8 filas. Hay 83 glifos definidos: dígitos, letras A–Z y a–z y signos comunes; los códigos sin glifo se ven en blanco |

> Los valores de `N_SLOTS` y `N_BG` son parámetros de Verilog. El presupuesto de memoria (sección 8) muestra el margen disponible.

## 3. Color transparente (chroma key)

- El color transparente es **#0F081F**, que en RGB565 es **`0x0843`**.
- Conversión de 8 bits por canal a RGB565 por **truncamiento**: `R5 = R>>3`, `G6 = G>>2`, `B5 = B>>3`. Con #0F081F: R=1, G=2, B=3 → `00001 000010 00011` = `0x0843`.
- Un píxel de sprite igual a `0x0843` **nunca se escribe**: queda visible lo que hay debajo (texto, fondo u otro sprite).
- Los fondos no tienen transparencia. El texto tampoco usa el color clave: solo se dibujan los píxeles donde la fuente vale 1.
- **Colores reservados:** cualquier color de arte cuyo RGB565 sea `0x0843` es transparente.
- La conversión PNG → `.hex` se hace antes de cargar los archivos ([`tools/generate_assets.py`](codigos_verilog_sim/tools/generate_assets.py)); la FPGA no convierte imágenes.

## 4. Entradas y salidas

| Señal | Dir. | Descripción |
|---|---|---|
| `clk` | in | 25 MHz |
| `rst` | in | Reinicio, **activo en bajo** (con `rst` = 0 el módulo se reinicia) |
| `spi_cs` | in | Chip select, activo en bajo |
| `spi_sck` | in | Reloj SPI |
| `spi_mosi` | in | Datos, MSB primero |
| `r0 g0 b0` | out | Color de la mitad superior (filas 0–31) |
| `r1 g1 b1` | out | Color de la mitad inferior (filas 32–63) |
| `clk_out` | out | Reloj de desplazamiento del panel (`~clk`) |
| `latch` | out | Pulso que fija la fila desplazada |
| `oe` | out | Output enable, activo en bajo |
| `addr[4:0]` | out | Fila seleccionada (A, B, C, D, E) |

- **No hay `spi_miso`**: el enlace es solo de entrada. La especificación inicial lo reservaba para una verificación al arrancar; no se implementó.
- **`init_done` y `error_flag` no son pines.** Son señales internas del `top` (ver sección 6).

## 5. Protocolo SPI: tramas de 5 bytes

Cada orden que el juego le manda al Display Driver es una trama de **5 bytes (40 bits)**, enviada con `spi_cs` en bajo y el bit más significativo primero. El **primer byte dice qué hacer** y los otros cuatro son los datos de esa orden. Los bytes que una orden no usa se envían en 0.

| Byte 0 (orden) | Nombre | Byte 1 | Byte 2 | Byte 3 | Byte 4 | Qué hace |
|---|---|---|---|---|---|---|
| `0x01` | `SET_SPRITE` | slot (0–15) | ID del sprite | X | Y | Pone el sprite en esa posición y lo hace visible |
| `0x02` | `SET_BG` | ID del fondo (0–3) | 0 | 0 | 0 | Elige el fondo |
| `0x03` | `COMMIT` | 0 | 0 | 0 | 0 | Muestra en pantalla todo lo que se configuró |
| `0x04` | `HIDE_SPRITE` | slot (0–15) | 0 | 0 | 0 | Oculta el sprite de ese slot |
| `0x05` | `SET_TEXT_CELL` | celda (0–63) | carácter (código ASCII) | color RGB565, byte alto | color RGB565, byte bajo | Escribe un carácter en una celda de texto y lo hace visible |
| `0x06` | `HIDE_TEXT_CELL` | celda (0–63) | 0 | 0 | 0 | Oculta la celda de texto |

- **Slot** (0 a 15): es la "casilla" donde vive un sprite. Sirve para poder moverlo u ocultarlo después sin tocar los demás. **El slot 0 se dibuja encima de los otros.**
- **X, Y:** posición de la esquina superior izquierda del sprite; la pantalla va de 0 a 63. Se envían como número **con signo de 8 bits** (por ejemplo, −2 se envía como `0xFE`), así un sprite puede entrar o salir de la pantalla poco a poco.
- **Celda de texto:** la celda `n` está en la columna `n mod 8` y la fila `n ÷ 8` de una cuadrícula de 8×8 celdas; su esquina superior izquierda es el píxel `(8·(n mod 8), 8·(n ÷ 8))`.
- **Nada cambia en pantalla hasta recibir `COMMIT`**, así una escena con varios sprites y textos aparece completa y no a medias.

**Qué se considera error.** Cualquiera de estos casos ignora la trama y marca el error (queda marcado hasta el siguiente reset):

| Caso | Ejemplo |
|---|---|
| La trama no tiene exactamente 40 bits | 39 bits o 41 bits |
| Orden desconocida | `0x09` |
| Bytes no usados distintos de 0 | `COMMIT` con un dato; `SET_BG` con el byte 2 distinto de 0 |
| Slot fuera de 0–15 | `SET_SPRITE` o `HIDE_SPRITE` con slot 16 |
| Fondo fuera de 0–3 | `SET_BG` con ID 4 |
| Celda fuera de 0–63 | `SET_TEXT_CELL` o `HIDE_TEXT_CELL` con celda 64 |

Un sprite totalmente fuera de la pantalla, o con un ID que no tiene gráfico, **no es un error**: simplemente no dibuja nada.

Temporización SPI y HUB75: explicación detallada en [`01 - Display Driver timing controller.md`](01%20-%20Display%20Driver%20timing%20controller.md). Formato de las tramas con ejemplos en [`00 - Protocolo de comunicación del Display Driver.md`](00%20-%20Protocolo%20de%20comunicaci%C3%B3n%20del%20Display%20Driver.md).

## 6. Registros y memorias

### 6.1 Registros de escena

Los registros son las "casillas" donde el Display Driver guarda lo que el juego le pidió. Hay dos copias:

- **Registros shadow:** los que escriben las órdenes SPI (`0x01`, `0x02`, `0x04`, `0x05`, `0x06`).
- **Registros activos:** una "foto" de los shadow que se toma en el momento del `COMMIT`. El compositor dibuja siempre a partir de la copia activa, así que un cambio que llega mientras se compone no estropea la escena en curso.

| Registro | Cantidad | Qué guarda |
|---|---|---|
| Fondo (`BG_SEL`) | 1 | ID del fondo (0–3) |
| Sprite `n` | 16 | ID (8 bits) · X (8 bits, con signo) · Y (8 bits, con signo) · visible (1 bit) |
| Celda de texto `n` | 64 | Carácter (8 bits) · color RGB565 (16 bits) · visible (1 bit) |

Cada orden SPI escribe en un registro shadow: `SET_SPRITE` → sprite `n` · `HIDE_SPRITE` → `visible` = 0 · `SET_BG` → fondo · `SET_TEXT_CELL` → celda `n` · `HIDE_TEXT_CELL` → `visible` = 0 · `COMMIT` → toma la foto y empieza a componer.

### 6.2 Estado del sistema

| Señal interna | Significado |
|---|---|
| `init_done` | En 1 cuando ya se mostró el primer fondo. Mientras vale 0 la pantalla permanece apagada |
| `error_flag` | En 1 cuando llegó una trama o un dato inválido. Queda en 1 hasta el siguiente reset |

Son señales internas del `top` y se observan en simulación como `dut.init_done` y `dut.error_flag`. **No hay un registro `STATUS` accesible por SPI ni por un bus de memoria.**

> **Previsto para la integración con el SoC (no implementado en esta entrega):** la especificación inicial reservaba la ventana `0x480000 – 0x4FFFFF` del SoC para acceder a los registros por bus (`COMMIT` en `0x000`, `BG_SEL` en `0x004`, `STATUS` en `0x008` y los sprites desde `0x100`). Ese mapa sigue siendo la referencia para cuando el procesador del juego escriba directamente por bus; hoy toda la comunicación es por SPI.

### 6.3 Memorias internas

Se cargan desde archivos `.hex` ([`assets/`](codigos_verilog_sim/assets)), con un color RGB565 de 16 bits por píxel. Todas se leen de forma **síncrona** (1 ciclo de latencia), lo que permite que la síntesis las ubique en bloques de memoria EBR.

| Memoria | Qué contiene | Tamaño | Dónde queda |
|---|---|---|---|
| Fondos (`bg_rom`) | 4 fondos de 64×64 píxeles. Los primeros ID se reservan para menús | 4 × 4096 × 16 bits | 13 EBR |
| Sprites (`sprite_rom`) | Los píxeles de todos los sprites, uno tras otro | 8192 × 16 bits | 7 EBR |
| Tamaños (`sprite_meta`) | Por ID de sprite: alto (bits 31:24), ancho (23:16) y dirección de inicio en `sprite_rom` (12:0) | 256 × 32 bits | LUTs (la síntesis no la pone en EBR) |
| Fuente (`font_rom`) | 8 filas por carácter; el bit 7 es el píxel de más a la izquierda | 2048 × 8 bits | 1 EBR |
| Framebuffer A / B | Dos imágenes completas de 64×64: una se muestra mientras la otra se prepara. Cada una se parte en mitad superior (filas 0–31) y mitad inferior (32–63) | 2 × 4096 × 16 bits | 8 EBR |

## 7. Comportamiento

### 7.1 Composición de la imagen

1. Al recibir `COMMIT` se toma la foto de los registros y comienza la composición en el **buffer trasero**. Si ya hay una composición en curso o esperando el cambio de buffer, el `COMMIT` queda **pendiente** (solo se recuerda uno; ver 7.5).
2. **Fondo:** se copia el fondo seleccionado al buffer trasero (4096 píxeles).
3. **Texto:** se recorren los 4096 píxeles; si el píxel pertenece a una celda visible y el bit correspondiente de la fuente vale 1, se escribe el color de esa celda. Donde la fuente vale 0 queda el fondo.
4. **Sprites:** se dibujan los slots del **15 al 0**. Para cada slot visible se lee su tamaño y se recorren sus píxeles de izquierda a derecha y de arriba abajo. Para cada píxel:
   - si cae fuera de 0..63 en X o en Y → se descarta (recorte);
   - si el color es `0x0843` → se descarta (transparente);
   - en caso contrario se escribe en el buffer trasero.
5. Al terminar, el buffer trasero queda listo y espera el siguiente `frame_start`; entonces **se intercambian** el buffer frontal y el trasero.

### 7.2 Reglas de superposición y recorte

- **Prioridad:** sprite > texto > fondo. Entre sprites, **el slot 0 queda siempre arriba**, y el slot 15 abajo. Como se dibuja del 15 al 0, lo que el slot 0 cubre con píxeles tapa a los demás.
- Donde un sprite de prioridad alta es transparente (`0x0843`), **se ve lo que hay debajo** (otro sprite, el texto o el fondo). Es el comportamiento correcto, no un corte.
- **Recorte (clipping):** los píxeles fuera de la pantalla no se dibujan; el sprite se ve cortado en el borde y **no da la vuelta** al otro lado. Un sprite totalmente fuera no dibuja nada y no es un error.

### 7.3 Inicio

Tras el reset los registros quedan vacíos (fondo 0, sin sprites, sin texto), se compone el fondo 0 (menú básico) y se activa `init_done` con el primer cambio de buffer. Mientras `init_done` = 0 la pantalla permanece apagada.

> **Importante para el software:** el Display Driver **no recuerda la escena** después de un reset o de reprogramar la FPGA. Si la FPGA se reinicia con la lógica del juego ya encendida, el juego debe reenviar el fondo, el texto y los sprites y volver a hacer `COMMIT`.

### 7.4 Salida al panel

El barrido lee **siempre el buffer frontal**, que no cambia durante un cuadro. Cada línea tiene 64 ciclos de reloj; el panel recibe un píxel de la mitad superior y otro de la inferior por ciclo.

| Ciclo de la línea | Qué ocurre |
|---|---|
| 0 | `oe` = 1 (apagado). `addr` cambia a la fila que se acaba de cargar |
| 1 … 62 | `oe` = 0 (encendido). Se desplazan las columnas de la fila siguiente |
| 63 | Última columna. `latch` = 1 y `oe` = 1 (apagado) |

`latch` y `addr` solo cambian con `oe` = 1 (evita el fantasmeo). El tiempo de `oe` bajo es igual en todas las filas, por lo que el brillo es uniforme. El color se logra con **PWM global de 32 niveles**: un canal con valor `v` (0–31) se enciende en el nivel PWM `n` si `v > n`. Explicación detallada en [`01 - Display Driver timing controller.md`](01%20-%20Display%20Driver%20timing%20controller.md).

Como las memorias tienen lectura síncrona, el píxel llega un ciclo después de la dirección; por eso las señales de control del panel (`addr`, `latch`, `oe`) pasan por registros de 1 ciclo y salen alineadas con los datos.

### 7.5 Un solo COMMIT pendiente

Si el juego manda `COMMIT` más rápido de lo que el display puede mostrar, solo se recuerda **uno**. Al hacer el cambio de buffer se toma una nueva foto con los registros más recientes y se compone de inmediato. Así solo importa la escena más reciente y no hay colas.

## 8. Presupuesto numérico

**Refresco del panel** (reloj 25 MHz, 32 pares de filas, 64 columnas, PWM global de 32 niveles, `clk_out` = `~clk`, 1 ciclo por píxel):

| Concepto | Valor |
|---|---|
| Ciclos por línea | 64 (2 de ellos con `oe` apagado) |
| Ciclos por nivel PWM (32 líneas) | 2048 |
| Ciclos por cuadro (32 niveles) | 65 536 |
| Tiempo de un cuadro | 2,62 ms |
| Refresco | ≈ 381 Hz |

Supera con holgura el mínimo de 60 Hz fijado como criterio.

**Recursos de la FPGA** (síntesis con Yosys + NextPNR, ECP5-25K, objetivo 25 MHz):

| Recurso | Uso |
|---|---|
| Bloques de memoria EBR | 29 de 56 (51 %) |
| Lógica (`TRELLIS_COMB`) | 7 558 de 24 288 (31 %) |
| Registros (`TRELLIS_FF`) | 4 362 de 24 288 (17 %) |
| Frecuencia máxima | 73,96 MHz (el objetivo es 25 MHz) |

**Tiempos de una escena:** una orden SPI a 1 MHz tarda 40 µs. Componer una escena sencilla toma unos 0,34 ms (8192 ciclos de fondo y texto, más los píxeles de los sprites) y la escena nueva se muestra en el siguiente inicio de cuadro, como máximo 2,62 ms después.

## 9. Cambios respecto a la especificación inicial (entrega 01)

| Tema | Especificación inicial | Versión final |
|---|---|---|
| Órdenes | `0x01` a `0x04` | Se agregan `0x05` `SET_TEXT_CELL` y `0x06` `HIDE_TEXT_CELL` |
| Texto | No estaba | 64 celdas de 8×8, fuente en `font_rom`, color por celda, dentro del compositor |
| Color hacia el panel | "6 bits por canal" | 5 bits por canal (se descarta el bit menos significativo del verde) |
| Refresco | 72 ciclos por línea, ≈ 339 Hz (supuesto) | 64 ciclos por línea, ≈ 381 Hz (medido en simulación) |
| `STATUS` y `MISO` | `STATUS` por bus en `0x480008` y `spi_miso` | Señales internas `init_done` y `error_flag`; sin `spi_miso`. El mapa del SoC queda para la integración |
| Receptor SPI | Sincronizador de 2 FF, SCK hasta 5 MHz | Sincronizador de 3 etapas; SCK de diseño 5 MHz, validado a 1 MHz |
| Compositor | Fondo → sprites | Fondo → texto → sprites, con registros shadow y foto en `COMMIT` |
| Memorias | Ubicación por definir | Lectura síncrona en EBR (29 de 56) y tabla de tamaños en LUTs |
| Reinicio | `rst` sin definir | `rst` activo en bajo |

## 10. Verificación

Cada comportamiento de esta especificación tiene una prueba asociada en [`05 - Planes de prueba.md`](05%20-%20Planes%20de%20prueba.md). El estado de cada tarea está en [`06 - Seguimiento del Display Driver.md`](06%20-%20Seguimiento%20del%20Display%20Driver.md).
