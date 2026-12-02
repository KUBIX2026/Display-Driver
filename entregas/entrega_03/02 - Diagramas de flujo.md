# Diagramas de flujo del Display Driver — versión final

Estos diagramas siguen **el flujo real del programa**: qué hace el módulo desde que se enciende hasta que un dato llega al panel. Cada uno corresponde a un bloque del código. La arquitectura (bloques y máquinas de estado) está en [`04 - Diagramas display driver.md`](04%20-%20Diagramas%20display%20driver.md). Los archivos fuente de los diagramas están en [`diagramas/`](diagramas).

> El diagrama de flujo de la primera versión está en la [entrega 01](../entrega_01/02%20-%20Diagrama%20de%20flujo.md). Aquel diseño decidía la capa de cada píxel durante el barrido; en la versión final la imagen se compone **antes**, en un buffer, y el barrido solo lo lee.

## 1. Flujo general: de la energía al panel

```mermaid
flowchart TD
    A(["Inicio / reset"]) --> B["Se compone el fondo 0<br/>en el buffer trasero"]
    B --> C["Primer intercambio de buffers:<br/>init_done = 1 y la imagen se enciende"]
    C --> D["Espera una trama SPI"]
    D --> E{"¿Trama válida<br/>(40 bits, orden y datos correctos)?"}
    E -->|no| F["Marca error (queda hasta el reset)<br/>y la ignora"]
    F --> D
    E -->|sí| G{"¿Qué orden es?"}
    G -->|"SET_BG, SET_SPRITE, HIDE_SPRITE,<br/>SET_TEXT_CELL, HIDE_TEXT_CELL"| H["Guarda el dato en los<br/>registros shadow"]
    H --> D
    G -->|COMMIT| I["Toma una foto de los registros<br/>(o queda pendiente si ya está componiendo)"]
    I --> J["Compone: fondo → texto → sprites 15…0<br/>en el buffer trasero"]
    J --> K["Espera el inicio del cuadro"]
    K --> L["Intercambia buffers:<br/>el panel muestra la escena nueva"]
    L --> D
    N["El barrido del panel nunca se detiene:<br/>siempre lee el buffer frontal ya terminado"]
```

- Al arrancar se compone solo el fondo 0 y recién después se enciende la imagen (`init_done` = 1).
- Cada orden SPI solo **guarda un dato**. La pantalla solo cambia con `COMMIT`.
- El barrido del panel no espera a nada: corre siempre, leyendo el buffer frontal ya terminado.

Código: [`scene_compositor.v`](codigos_verilog_sim/scene_compositor.v) (`state`, `pending_commit`, `init_done`).

## 2. Qué pasa cuando llega una trama

```mermaid
flowchart TD
    A(["cs baja"]) --> B["Se limpian el registro de desplazamiento<br/>y el contador de bits"]
    B --> C["En cada flanco de subida de sck<br/>entra un bit de mosi"]
    C --> D{"¿cs subió?"}
    D -->|no| C
    D -->|sí| E{"¿Llegaron<br/>exactamente 40 bits?"}
    E -->|no| X["frame_error: se marca error<br/>y la trama se ignora"]
    E -->|sí| F["El decodificador separa<br/>la orden y los 4 datos"]
    F --> G{"¿Orden 01 a 06<br/>y datos válidos?"}
    G -->|no| X
    G -->|sí| H{"¿Qué orden?"}
    H -->|"01 · 04"| J["Escribe u oculta el sprite del slot"]
    H -->|"02"| K["Guarda el fondo elegido"]
    H -->|"05 · 06"| L["Escribe u oculta la celda de texto"]
    H -->|"03"| M["COMMIT: toma una foto (snapshot)<br/>de los registros y empieza a componer"]
```

- La trama se valida **dos veces**: primero que tenga exactamente 40 bits y luego que la orden y sus datos sean válidos.
- Cualquier error ignora la trama completa (nada se escribe a medias) y deja el indicador de error en 1.

Código: [`spi_receiver.v`](codigos_verilog_sim/spi_receiver.v) (sincronización, conteo de bits) y [`spi_decoder.v`](codigos_verilog_sim/spi_decoder.v) (orden y datos).

## 3. Cómo se compone la imagen

```mermaid
flowchart TD
    A(["COMMIT recibido"]) --> B["1. Copiar el fondo<br/>al buffer trasero"]
    B --> C["2. Dibujar el texto: celdas 8×8<br/>si el bit de la fuente vale 1,<br/>escribir el color de la celda"]
    C --> D["3. Tomar el siguiente sprite visible<br/>(del slot 15 al 0)"]
    D --> E["4. Tomar el siguiente píxel del sprite<br/>posición en pantalla = X+i, Y+j"]
    E --> F{"¿Está dentro<br/>de la pantalla?"}
    F -->|no| K
    F -->|sí| G["Leer el color del sprite"]
    G --> H{"¿Es 0x0843<br/>(#0F081F)?"}
    H -->|"sí, transparente"| K
    H -->|no| I["Escribir el color<br/>en el buffer trasero"]
    I --> K{"¿Quedan píxeles<br/>en este sprite?"}
    K -->|sí| E
    K -->|no| L{"¿Quedan sprites?"}
    L -->|sí| D
    L -->|no| M(["Listo: pedir intercambio<br/>de buffers"])
```

- El compositor trabaja siempre sobre una foto de los registros tomada en `COMMIT`.
- Orden de dibujo: fondo → texto → sprites del 15 al 0. Lo que se dibuja después tapa a lo anterior.
- Un píxel fuera de pantalla o con el color `0x0843` no se escribe.

Código: [`scene_compositor.v`](codigos_verilog_sim/scene_compositor.v) (estados `ST_BG`, `ST_TEXT`, `ST_SLOT`, `ST_META`, `ST_SPR`).

## 4. Cómo se envía la imagen al panel

```mermaid
flowchart TD
    A(["Inicio del cuadro<br/>nivel PWM = 0 · fila = 0"]) --> B["Lee la fila del framebuffer frontal<br/>(mitad superior e inferior a la vez)"]
    B --> C["Columnas 0 a 63:<br/>cada canal se enciende si valor5 > nivel PWM<br/>y se emite 1 pulso de clk_out por columna"]
    C --> D["Última columna: latch = 1<br/>y oe = 1 (apagado)"]
    D --> E["addr pasa a la fila recién cargada<br/>y oe = 0 (enciende)"]
    E --> F{"¿Fila 31?"}
    F -->|no| G["Fila siguiente"]
    G --> B
    F -->|sí| H{"¿Nivel PWM 31?"}
    H -->|no| I["Fila 0 y nivel PWM + 1"]
    I --> B
    H -->|sí| J["frame_start: aquí se pueden<br/>intercambiar los buffers"]
    J --> A
```

- Cada fila se desplaza mientras se muestra la anterior; el `latch` y el cambio de `addr` ocurren con `oe` en alto.
- Por cada cuadro se recorren 32 filas × 32 niveles PWM.
- Al terminar el último nivel aparece `frame_start`, el único momento en que se puede cambiar de buffer.

Código: [`scan_counter.v`](codigos_verilog_sim/scan_counter.v), [`delay_unit.v`](codigos_verilog_sim/delay_unit.v), [`panel_pwm.v`](codigos_verilog_sim/panel_pwm.v).
