# Diagramas del Display Driver — versión final

Esta es la versión **final** y coincide con el código de [`codigos_verilog_sim/`](codigos_verilog_sim). Cada diagrama indica el módulo que lo implementa y la prueba que lo verifica. Los diagramas se escribieron en Mermaid (GitHub los dibuja directamente) y sus archivos fuente están en [`diagramas/`](diagramas).

> **Colores:** verde = bloque implementado y probado · amarillo = registros y memorias · azul = diagrama de estados.
>
> Los diagramas de la [entrega 01](../entrega_01/04%20-%20Diagramas%20display%20driver.md) son el diseño inicial; los que están aquí los reemplazan.

## 1. Contexto del sistema

El Display Driver recibe las órdenes por SPI y entrega la imagen al panel. En la consola final, quien manda las órdenes es un SoC femtoRV32 con firmware en C; hoy, en las pruebas, es una ESP32 con firmware Arduino. La interfaz SPI es la misma.

```mermaid
flowchart LR
    subgraph D["FPGA Display: ECP5-25K · clk 25 MHz"]
        ROM[("ROM .hex<br/>fondos, sprites y fuente")]
        DD["Display Driver (PPU)"]
        ROM -->|lee píxeles| DD
    end
    subgraph G["Lógica del juego"]
        L1["Implementado y probado:<br/>ESP32 con firmware Arduino"]
        L2["Objetivo final:<br/>SoC femtoRV32 + firmware C"]
    end
    L1 -->|"SPI modo 0 · CS, SCK, MOSI<br/>tramas de 40 bits (solo entrada)"| DD
    L2 -.->|"misma interfaz SPI"| DD
    DD -->|"R0 G0 B0 R1 G1 B1 · CLK, LAT, OE, A..E"| P["Panel HUB75E 64×64<br/>escaneo 1/32"]
```

## 2. Bloques internos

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

- Los **registros shadow** son los que escriben las órdenes SPI; el compositor trabaja sobre una copia activa tomada en `COMMIT`.
- `init_done` y `error_flag` son señales internas de estado, no registros de la escena.
- Las memorias fijas (fondos, sprites y fuente) están en bloques EBR. La tabla de tamaños de sprites es pequeña y la síntesis la deja en LUTs.

Presupuesto (síntesis, ECP5-25K): **29 de 56 EBR**, **7 558 LUTs (31 %)**. Módulos: [`top.v`](codigos_verilog_sim/top.v), [`spi_receiver.v`](codigos_verilog_sim/spi_receiver.v), [`spi_decoder.v`](codigos_verilog_sim/spi_decoder.v), [`scene_compositor.v`](codigos_verilog_sim/scene_compositor.v), [`scan_counter.v`](codigos_verilog_sim/scan_counter.v), [`panel_pwm.v`](codigos_verilog_sim/panel_pwm.v), [`delay_unit.v`](codigos_verilog_sim/delay_unit.v).

## 3. Máquina de estados del receptor SPI

```mermaid
flowchart TD
    R(["Inicio / reset"]) --> E1["ESPERA<br/>no hay trama en curso"]
    E1 -->|"cs baja"| RC["RECIBE<br/>cuenta los bits que llegan"]
    RC -->|"cs sube con 40 bits"| DC["DECODIFICA<br/>revisa la orden"]
    RC -->|"cs sube con menos o más de 40 bits"| ER
    DC -->|"orden válida: escribe el registro"| E1
    DC -->|"orden o dato inválido"| ER["ERROR<br/>error_flag = 1 (queda hasta el reset)"]
    ER -->|"se ignora la trama"| E1
```

El error también ocurre con **más** de 40 bits y cuando los bytes que una orden no usa no son 0. Código: `spi_receiver.v` y `spi_decoder.v`. Pruebas: `spi_receiver_TB.v`, `spi_invalid_TB.v` (15 comprobaciones).

## 4. Máquina de estados del compositor

```mermaid
flowchart LR
    R(["Inicio / reset"]) --> F
    L["LIBRE<br/>ST_IDLE<br/>espera un COMMIT"]
    F["FONDO<br/>ST_BG<br/>copia 4096 px"]
    T["TEXTO<br/>ST_TEXT<br/>recorre 4096 px"]
    S["SLOT<br/>ST_SLOT<br/>slot 15 → 0"]
    M["META<br/>ST_META<br/>lee tamaño y base"]
    P["SPRITE<br/>ST_SPR<br/>dibuja los píxeles"]
    W["ESPERA<br/>ST_WAIT<br/>espera inicio de cuadro"]
    L -->|COMMIT| F
    F -->|"fondo copiado"| T
    T -->|"texto dibujado"| S
    S -->|"slot visible"| M
    S -->|"slot oculto: siguiente slot"| S
    M -->|"tamaño leído"| P
    P -->|"sprite listo: siguiente slot"| S
    S -->|"último slot (0)"| W
    P -->|"último slot (0)"| W
    W -->|"inicio de cuadro: intercambia buffers"| L
    W -->|"inicio de cuadro y COMMIT pendiente"| F
```

- El **arranque** va directo a FONDO: se compone el fondo 0 antes de encender la imagen.
- **SPRITES** se descompone en tres estados: SLOT (elige el slot, del 15 al 0), META (lee el tamaño del sprite) y SPRITE (dibuja sus píxeles).
- Un `COMMIT` que llegó durante la composición queda **pendiente** y, al cambiar de buffer, la composición reinicia directamente en FONDO.

Código: `localparam ST_*` y `case (state)` en `scene_compositor.v`. Pruebas: `framebuffer_TB.v` (FONDO), `pending_commit_TB.v` (ESPERA → FONDO), `spec_rules_TB.v` (TEXTO, SLOT, META y SPRITE).

## 5. Datapath del compositor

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

Código: etapa de escritura del pipeline en `scene_compositor.v` (`bg_v`, `txt_v`, `spr_v`; recorte `spr_inside`; transparencia `spr_rd != TRANSPARENT`). Las memorias tienen lectura síncrona, así que el dato llega un ciclo después de pedir la dirección. Prueba: `spec_rules_TB.v` + `tools/ref_model.py` (4096 píxeles).

## 6. Secuencia de un cuadro

```mermaid
flowchart TD
    subgraph A["Mientras tanto, el panel sigue mostrando el cuadro anterior"]
        S1["1. El juego manda SET_BG, SET_TEXT y SET_SPRITE<br/>(solo se guardan en los registros shadow)"]
        S2["2. El juego manda COMMIT<br/>(la escena está lista)"]
        S3["3. El compositor arma la escena en el buffer trasero<br/>fondo → texto → sprites 15…0"]
        S1 --> S2 --> S3
    end
    S4["4. Llega el inicio del cuadro:<br/>se intercambian los buffers"]
    S5["5. El panel muestra la escena nueva<br/>(el buffer que era trasero)"]
    S3 --> S4 --> S5
```

Código: `spi_decoder.v` (órdenes `0x01` a `0x06`), registros shadow y `snapshot_scene` en `scene_compositor.v`; el cambio de buffer ocurre en `ST_WAIT` con `frame_start`. Pruebas: `pending_commit_TB.v` y `spec_rules_TB.v`.

## 7. Barrido HUB75 y PWM

El código **no** tiene una máquina de estados de control del panel ni decide la capa de cada píxel mientras barre: hay tres contadores libres y una lectura del framebuffer ya compuesto. La capa (sprite > texto > fondo) se decide al componer (diagrama 5).

```mermaid
flowchart LR
    CNT["scan_counters<br/>col 0..63 · scan_row 0..31 · pwm_level 0..31<br/>addr_out · frame_start"]:::ok
    FBR[("Framebuffer frontal<br/>lectura síncrona (EBR)<br/>mitad superior e inferior a la vez")]:::mem
    PIPE["Registros de 1 ciclo<br/>col_d · addr_d · pwm_d"]:::ok
    PWM["panel_pwm<br/>canal = 1 si valor5 > pwm_d"]:::ok
    DLY["delay_unit<br/>latch · oe · clk_out = ~clk"]:::ok
    PAN["Panel HUB75<br/>R0G0B0 R1G1B1 · A..E · CLK LAT OE"]:::pan
    CNT -->|"col, scan_row"| FBR
    CNT --> PIPE
    FBR -->|"pix_top, pix_bottom"| PWM
    PIPE --> PWM
    PIPE --> DLY
    PWM -->|"r0 g0 b0 r1 g1 b1"| PAN
    DLY --> PAN
    PIPE -->|"addr"| PAN
    classDef ok fill:#4CAF50,stroke:#2e7d32,color:#fff;
    classDef mem fill:#FFF3B0,stroke:#b59b00,color:#000;
    classDef pan fill:#ECECFF,stroke:#9370DB,color:#000;
```

Una línea tiene 64 ciclos de 25 MHz: el ciclo 0 tiene `oe` en alto y cambia `addr`; los ciclos 1 a 62 tienen `oe` en bajo; el ciclo 63 tiene `latch` en alto y `oe` en alto. 64 × 32 × 32 = 65 536 ciclos por cuadro, es decir, **2,62 ms ≈ 381 Hz**. La tabla completa, la nota sobre `col_d` y las reglas de temporización están en [`01 - Display Driver timing controller.md`](01%20-%20Display%20Driver%20timing%20controller.md).

Pruebas: `hw_check_TB.v` (columnas en los pines) y `spec_rules_TB.v`.

## 8. Decisiones de diseño

| Decisión | Alternativa | Por qué se eligió |
|---|---|---|
| Componer la imagen **antes** de mostrarla, en un buffer | Decidir la capa de cada píxel mientras se barre el panel | El barrido se queda simple y estable; el dibujo no compite por tiempo con el panel. Los sprites se mueven sin tearing |
| **Doble buffer** (A/B) | Un solo buffer | Mientras un buffer se muestra, el otro se prepara. Si hubiera uno solo, se vería el dibujo a medias |
| Registros shadow + foto en `COMMIT` | Escribir directamente | El juego envía varias órdenes y la escena aparece completa de una vez |
| El texto se dibuja **dentro del compositor**, con fuente en ROM | Un generador de texto separado en el barrido | Mismo razonamiento que el buffer: todo se resuelve antes de mostrarlo, y el barrido no cambia |
| Lectura **síncrona** de las memorias, con un registro de retardo para los controles | Lectura asíncrona | Las lecturas asíncronas fuerzan a usar LUTs: el diseño pedía 113 % de la FPGA. Con lectura síncrona las memorias van en EBR y el diseño ocupa 31 % |
| Framebuffer partido en mitad superior e inferior | Una sola memoria de 4096 | El panel pide 2 píxeles por ciclo. Cada mitad tiene una escritura y una lectura, y cada una cabe en 2 EBR (8 en total) |
| PWM global de 32 niveles por umbral (`valor > nivel`) | Modulación por código binario (BCM) | Muy simple; con 5 bits por canal da 381 Hz de refresco |
| Color RGB565 en memoria, 5 bits por canal hacia el panel | 24 bits por píxel | Una memoria de 16 bits ocupa un tercio menos y es suficiente con 32 niveles |
| Sprite = ID + posición (en lugar de enviar píxeles) | Enviar cada píxel | Una orden de 5 bytes mueve un sprite entero; la lógica del juego no se ocupa de los gráficos |
| Sincronizador de 3 etapas en el receptor SPI | Muestrear SCK directo | SCK llega desde otro reloj; sincronizarlo evita estados indefinidos |
| `(* keep_hierarchy *)` en el compositor | Dejar que la herramienta aplane todo | Con Yosys 0.33 el aplanado duplicaba lógica: 13 563 LUTs sin el atributo, 7 558 con él |

## 9. Trazabilidad: diagrama ↔ código ↔ prueba

| Diagrama | Código | Prueba |
|---|---|---|
| 3. FSM del receptor SPI | `spi_receiver.v`, `spi_decoder.v` | `spi_receiver_TB`, `spi_invalid_TB` |
| 4. FSM del compositor | `scene_compositor.v` (`ST_*`) | `framebuffer_TB`, `pending_commit_TB` |
| 5. Datapath del compositor | `scene_compositor.v` (pipeline, recorte, `0x0843`) | `spec_rules_TB` + `tools/ref_model.py` |
| 2. Bloques internos | `top.v` | `top_TB` |
| 6. Secuencia de un cuadro | `spi_decoder.v`, `scene_compositor.v` | `pending_commit_TB`, `spec_rules_TB` |
| 7. Barrido HUB75 | `scan_counter.v`, `panel_pwm.v`, `delay_unit.v`, `top.v` | `hw_check_TB`, `spec_rules_TB` |
| Flujos de [`02`](02%20-%20Diagramas%20de%20flujo.md) | los mismos módulos | las mismas pruebas |
