# Protocolo de comunicación del Display Driver — versión final

> La primera versión de estos protocolos, con las pruebas iniciales de color y el historial del proyecto base ([Panel-Led-Image-Changer](https://github.com/Fdiaz718/Panel-Led-Image-Changer)), está en el [documento 00 de la entrega 01](../entrega_01/00%20-%20Protocolos%20de%20Comunicaci%C3%B3n%20y%20Control%20de%20Pantalla%20%28Display%20Driver%29.md). Este documento describe cómo funcionan hoy las dos interfaces del módulo.

El Display Driver maneja dos protocolos distintos: un **protocolo de entrada** (SPI, para recibir las órdenes gráficas de la lógica del juego; en las pruebas, una ESP32) y un **protocolo de salida** (HUB75, para controlar el panel LED).

## 1. Restricciones y parámetros de diseño

- **Hardware:** FPGA Lattice ECP5-25K (Colorlight 5A-75E v8.2).
- **Panel LED:** HUB75E 64×64, escaneo 1/32.
- **Reloj base:** 25 MHz.
- **Color:** los gráficos se guardan en RGB565 (16 bits). Hacia el panel salen 5 bits por canal mediante PWM global de 32 niveles.
- **Recepción de información:** SPI esclavo, modo 0, solo entrada.
- **Sprites:** el color `#0F081F` (`0x0843` en RGB565) se trata como transparente.

## 2. Protocolo de entrada: SPI

La ESP32 no manda video: manda **órdenes cortas** (fondo, sprite, texto) y la FPGA se encarga de dibujar. Las imágenes y la fuente viven en memorias de la FPGA.

### 2.1 Capa física

| Señal | Dirección | Pin de la ESP32 | Nota |
|---|---|---|---|
| `CS` | ESP32 → FPGA | 5 | Baja para empezar una trama y sube al terminar |
| `SCK` | ESP32 → FPGA | 18 | Modo 0: reposo en 0; el dato se lee en el flanco de subida |
| `MOSI` | ESP32 → FPGA | 23 | Datos, bit más significativo primero |
| `MISO` | — | 19 (declarado, no se usa) | El enlace es solo de entrada |

La ESP32 es el maestro y la FPGA el esclavo. El firmware de prueba usa **1 MHz** de reloj SPI. Se deja una pausa de 20 µs entre tramas.

### 2.2 La trama de 40 bits

Cada orden son **5 bytes** enviados seguidos con `CS` en bajo:

| Byte | 0 | 1 | 2 | 3 | 4 |
|---|---|---|---|---|---|
| Contenido | Orden | Dato 1 | Dato 2 | Dato 3 | Dato 4 |

Los bytes que una orden no usa se envían en 0. La FPGA solo acepta tramas de **exactamente 40 bits**.

### 2.3 Las órdenes

| Orden | Nombre | Dato 1 | Dato 2 | Dato 3 | Dato 4 |
|---|---|---|---|---|---|
| `0x01` | `SET_SPRITE` | slot (0–15) | ID del sprite | X (con signo) | Y (con signo) |
| `0x02` | `SET_BG` | ID del fondo (0–3) | 0 | 0 | 0 |
| `0x03` | `COMMIT` | 0 | 0 | 0 | 0 |
| `0x04` | `HIDE_SPRITE` | slot (0–15) | 0 | 0 | 0 |
| `0x05` | `SET_TEXT_CELL` | celda (0–63) | carácter ASCII | color (byte alto) | color (byte bajo) |
| `0x06` | `HIDE_TEXT_CELL` | celda (0–63) | 0 | 0 | 0 |

La especificación completa (rangos, errores, reglas de dibujo) está en [`03 - Especificación del Display Driver.md`](03%20-%20Especificaci%C3%B3n%20del%20Display%20Driver.md), sección 5.

### 2.4 Ejemplos de tramas

| Qué se quiere | Trama (hexadecimal) | Cómo se lee |
|---|---|---|
| Elegir el fondo 0 | `02 00 00 00 00` | orden `SET_BG`, fondo 0 |
| Poner la pelota (sprite 2) en el slot 0, en (30, 30) | `01 00 02 1E 1E` | `SET_SPRITE`, slot 0, ID 2, X = 0x1E = 30, Y = 30 |
| Poner la pala (sprite 1) en el slot 1, en (4, 24) | `01 01 01 04 18` | `SET_SPRITE`, slot 1, ID 1, X = 4, Y = 0x18 = 24 |
| Sprite entrando por la izquierda en X = −2 | `01 02 01 FE 0A` | X = 0xFE = −2 (con signo de 8 bits); se ve solo la parte que cae dentro |
| Escribir una "P" blanca en la celda 0 | `05 00 50 FF FF` | `SET_TEXT_CELL`, celda 0, carácter 0x50 = "P", color 0xFFFF (blanco) |
| Ocultar el slot 8 | `04 08 00 00 00` | `HIDE_SPRITE`, slot 8 |
| Mostrar todo lo anterior | `03 00 00 00 00` | `COMMIT` |

### 2.5 Cómo se usa: una escena completa

1. Elegir el fondo (`SET_BG`).
2. Escribir el texto que haga falta (`SET_TEXT_CELL`).
3. Poner o mover los sprites (`SET_SPRITE`) y ocultar los que sobren (`HIDE_SPRITE`).
4. Mandar `COMMIT`. **Solo ahora cambia la pantalla**, y cambia entera: no se ve una escena a medias.

Así se ve en el firmware de la ESP32 ([`firmware/`](firmware)):

```cpp
void sendCommand(uint8_t opcode, uint8_t b1, uint8_t b2, uint8_t b3, uint8_t b4) {
    displaySPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
    digitalWrite(PIN_CS, LOW);
    displaySPI.transfer(opcode);
    displaySPI.transfer(b1);  displaySPI.transfer(b2);
    displaySPI.transfer(b3);  displaySPI.transfer(b4);
    digitalWrite(PIN_CS, HIGH);
    displaySPI.endTransaction();
    delayMicroseconds(20);
}
```

### 2.6 Qué debe tener en cuenta el software

- **Se manda solo lo que cambió.** Un sprite que no se mueve no necesita reenviarse.
- **Un solo `COMMIT` pendiente.** Si el juego manda cuadros más rápido de lo que el panel puede mostrar, solo se muestra el más reciente.
- **La FPGA no recuerda la escena si se reinicia o se reprograma.** Si eso puede ocurrir con el juego ya corriendo, hay que reenviar fondo, texto y sprites y hacer `COMMIT` de nuevo.
- **Un error no se corrige solo.** Si llega una trama inválida, se ignora y el indicador de error queda en 1 hasta el siguiente reset.

## 3. Protocolo de salida: HUB75 (matriz LED)

Una vez compuesta la imagen, la FPGA la envía al panel con el protocolo paralelo HUB75, con multiplexación constante. Señales que genera el módulo:

| Señal | Qué hace |
|---|---|
| `r0 g0 b0` / `r1 g1 b1` | Color del píxel de la mitad superior y de la inferior; se envían 2 píxeles a la vez |
| `clk_out` | 64 pulsos desplazan una fila completa a los registros del panel |
| `latch` | Pulso que fija la fila desplazada |
| `oe` | Output enable, activo en bajo. Se pone en alto (LEDs apagados) mientras se cambia de fila para evitar el fantasmeo |
| `addr[4:0]` | Selecciona cuál de las 32 filas físicas se enciende |

El detalle (cuántos ciclos dura cada fase, cómo se genera el color, cómo se cumplen las reglas de temporización) está en [`01 - Display Driver timing controller.md`](01%20-%20Display%20Driver%20timing%20controller.md).

## 4. Prueba con la ESP32 (firmware)

La ESP32 hace de lógica del juego y manda las tramas de la sección 2. Los programas están en [`firmware/display_test/`](firmware/display_test):

| Programa | Qué hace |
|---|---|
| `display_test.ino` | Escena de prueba fija: fondo, sprites y texto |
| `display_test_shoot.ino/` | Demostración con un botón en D4: cada pulsación dispara un sprite |
| `layer_priority_test/` | Comprueba la prioridad entre capas (sprites, texto y fondo) |
| `pong_playable/` | Pong jugable con un teclado Bluetooth |
| `2_games/` | Menú con Pong y Space Invaders |
| `text/` | Menú, juegos y un modo de escritura de texto en vivo |

Estos programas **son solo pruebas de que las órdenes llegan y se dibujan bien**; no forman parte del módulo.
