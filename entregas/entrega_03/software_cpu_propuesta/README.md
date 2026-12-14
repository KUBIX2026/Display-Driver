# Propuesta de driver C para el Display Driver (PPU) final

## 1. Propósito

Este directorio contiene una **propuesta de capa de software en C** para que, en una futura integración, el procesador del SoC pueda controlar la PPU final del proyecto Display Driver.

Los archivos incluidos son:

- `display_driver.h`: define la API pública, los códigos de operación, las dimensiones lógicas y el contrato del transporte.
- `display_driver.c`: valida los argumentos, construye las tramas del protocolo y ofrece funciones de alto nivel para enviar comandos.

**Estado: propuesta de software; todavía no está integrada ni probada desde el procesador del SoC contra la PPU final en FPGA.** El código separa la codificación del protocolo del transporte físico para no asumir una dirección MMIO o un periférico que actualmente no existe para esta PPU.

## 2. ¿A qué hardware y protocolo corresponde?

La propuesta sigue el protocolo de la PPU final de `entrega_03`:

- Una pantalla HUB75 de `64 × 64`.
- Interfaz de entrada SPI en modo esclavo, modo 0.
- Tramas de exactamente 5 bytes (40 bits), enviadas MSB primero.
- La señal CS debe permanecer activa durante la transmisión completa de cada trama.
- Seis comandos implementados: `SET_SPRITE`, `SET_BG`, `COMMIT`, `HIDE_SPRITE`, `SET_TEXT_CELL` y `HIDE_TEXT_CELL`.

Esta API **no corresponde** a la interfaz preliminar de HUB75 que actualmente utiliza el SoC KUBIX. Tampoco implementa la propuesta multipantalla de cuatro paneles.

## 3. Formato de las tramas

Todas las órdenes tienen el mismo formato:

| Byte | Contenido |
|---|---|
| `frame[0]` | Código de operación (opcode) |
| `frame[1]` | Primer parámetro del comando |
| `frame[2]` | Segundo parámetro del comando |
| `frame[3]` | Tercer parámetro del comando |
| `frame[4]` | Cuarto parámetro del comando |

Los comandos y sus parámetros son:

| Opcode | Comando | Byte 1 | Byte 2 | Byte 3 | Byte 4 |
|---|---|---|---|---|---|
| `0x01` | `SET_SPRITE` | Slot `0–15` | ID del sprite | X (int8) | Y (int8) |
| `0x02` | `SET_BG` | Fondo `0–3` | `0` | `0` | `0` |
| `0x03` | `COMMIT` | `0` | `0` | `0` | `0` |
| `0x04` | `HIDE_SPRITE` | Slot `0–15` | `0` | `0` | `0` |
| `0x05` | `SET_TEXT_CELL` | Celda `0–63` | Carácter | Color RGB565 alto | Color RGB565 bajo |
| `0x06` | `HIDE_TEXT_CELL` | Celda `0–63` | `0` | `0` | `0` |

Para `SET_TEXT_CELL`, las 64 celdas se organizan como una cuadrícula lógica de 8 columnas por 8 filas. La función `dd_set_text_xy()` convierte `(columna, fila)` en el índice lineal `fila * 8 + columna`.

Las coordenadas `x` e `y` de `SET_SPRITE` se codifican como enteros con signo de 8 bits. El color del texto se entrega como un valor RGB565 de 16 bits.

## 4. ¿Cómo está organizado el código?

### `display_driver.h`

Contiene:

- Constantes del protocolo: tamaño de trama, número de sprites, celdas de texto y fondos.
- Enumeración `dd_op_t` con los seis opcodes.
- Enumeración `dd_status_t` con los resultados de las operaciones.
- Tipo `dd_tx_fn`, que define la función de transporte que debe proporcionar la plataforma.
- Estructura `display_t`, que guarda el callback y su contexto.
- Declaraciones de las funciones de codificación y de la API de alto nivel.

### `display_driver.c`

Se divide en tres responsabilidades:

1. **Codificación pura:** las funciones `dd_encode_*()` reciben parámetros y producen los cinco bytes de una trama. No acceden al hardware.
2. **Transporte:** `dd_send_raw()` entrega una trama al callback `tx` registrado en `display_t`.
3. **API de alto nivel:** funciones como `dd_set_sprite()` y `dd_commit()` validan, codifican y envían el comando en una sola llamada.

Esta separación permite probar la codificación en un computador anfitrión sin tener conectada la FPGA y, posteriormente, implementar el transporte específico de la plataforma sin modificar el formato de los comandos.

## 5. ¿Cómo se utilizaría?

La plataforma debe implementar una función que transmita los cinco bytes por el camino físico adecuado. El callback debe devolver `0` si la transmisión fue exitosa y un valor distinto de cero si ocurrió un error.

Ejemplo ilustrativo de uso (la función `board_spi_tx` es un marcador de posición; **no está implementada en estos archivos**):

```c
#include "display_driver.h"

/* Debe implementarse para el hardware de la plataforma. */
int board_spi_tx(void *ctx, const uint8_t frame[DD_FRAME_BYTES]);

void ejemplo(void)
{
    display_t display;

    if (dd_init(&display, board_spi_tx, NULL) != DD_OK)
        return;

    (void)dd_set_background(&display, 0);
    (void)dd_set_sprite(&display, 0, 3, 20, 12);
    (void)dd_set_text_xy(&display, 0, 0, 'A', 0xFFFF);
    (void)dd_commit(&display);
}
```

En este ejemplo, las llamadas construyen y transmiten comandos individuales. `COMMIT` envía la orden para que la PPU aplique la escena de acuerdo con el comportamiento definido por su RTL.

La función de transporte real deberá configurar el SPI como maestro frente a la PPU esclava, usar modo 0, transmitir los cinco bytes en orden y mantener CS activo durante toda la trama. También deberá respetar los tiempos y la frecuencia admitidos por la implementación RTL.

## 6. ¿Por qué todavía no está implementado en KUBIX?

La razón principal es que **la interfaz de hardware que actualmente conecta el procesador con HUB75 en KUBIX no es la interfaz que espera la PPU final**.

### Integración preliminar que sí existe

En el SoC KUBIX existe una integración anterior del periférico HUB75 mediante MMIO:

- La base utilizada es `0x00470000`.
- El periférico se selecciona mediante `cs[8]`.
- El firmware escribe una palabra de 32 bits que contiene información de capa, coordenadas y color RGB444.
- El driver preliminar `hub75.h` ofrece funciones orientadas a dibujar píxeles.

Esa ruta corresponde al controlador HUB75 preliminar integrado en KUBIX; no es un transporte de comandos SPI hacia la PPU final.

### Interfaz de la PPU final

La PPU final expone una entrada SPI esclava que recibe tramas de cinco bytes con los comandos descritos en este README. Para controlarla desde el procesador, hace falta un bloque que convierta las escrituras o comandos del CPU en esas transmisiones SPI.

En la integración actual identificada no está implementado ese puente ni un maestro SPI dedicado para la PPU final. Además, no se debe reutilizar sin más `0x00460000` como dirección del Display Driver: en el SoC KUBIX esa dirección está asignada al periférico I2S.

Por tanto, estos archivos no definen una dirección MMIO ficticia ni afirman que el procesador ya pueda controlar la PPU final. El callback `dd_tx_fn` deja explícito el punto donde debe conectarse el transporte cuando se implemente el puente.

## 7. ¿Qué falta para completar la integración?

Se requiere una decisión e implementación de hardware. Hay dos alternativas generales:

1. **Agregar un maestro SPI controlado por MMIO:** el CPU escribe los datos o comandos en registros del nuevo periférico; este genera SPI modo 0 y transmite las tramas de cinco bytes hacia la entrada SPI esclava de la PPU.
2. **Agregar una interfaz de comandos paralela/MMIO a la PPU:** se modifica o amplía la lógica RTL para que el CPU entregue los comandos directamente, sin serializarlos por el puerto SPI externo.

Después de elegir una alternativa, todavía sería necesario:

- Definir e integrar los registros y la decodificación de direcciones del nuevo bloque, evitando conflictos con periféricos existentes.
- Implementar el callback de transporte de este driver para esos registros.
- Conectar y verificar la ruta completa CPU → interfaz de control → PPU → señales HUB75.
- Probar los seis comandos en FPGA y comprobar que el comportamiento coincide con el protocolo.

Hasta completar esos pasos, el driver debe considerarse una **base de software preparada para una futura integración**, no una funcionalidad disponible desde el firmware de KUBIX.

## 8. Compilación y validación local

Los archivos pueden compilarse como módulo C11 sin depender de cabeceras específicas del SoC:

```bash
gcc -std=c11 -Wall -Wextra -Werror -pedantic -c display_driver.c -o display_driver.o
```

Esta compilación verifica la sintaxis y las advertencias del módulo. Por sí sola no valida la comunicación SPI ni el funcionamiento en FPGA. Para probar el comportamiento completo del driver en un entorno anfitrión, se puede proporcionar un callback simulado que capture los cinco bytes y compruebe las tramas generadas.

## 9. Resumen del estado

| Elemento | Estado |
|---|---|
| API C (`display_driver.h`) | Propuesta creada |
| Codificación y validación (`display_driver.c`) | Implementadas en software |
| Protocolo de seis comandos | Basado en la PPU final de entrega 03 |
| Callback de transporte | Definido; depende de la plataforma |
| Maestro SPI/MMIO para la PPU final en KUBIX | Pendiente |
| Integración CPU → PPU final en FPGA | Pendiente |
| Integración preliminar CPU → HUB75 por MMIO | Existe en KUBIX, pero es otra interfaz |

**Conclusión:** estos archivos adelantan la capa de software y documentan cómo debería utilizarse el protocolo de la PPU final desde C. No se encuentran conectados al procesador porque el SoC todavía necesita implementar el puente de hardware entre su interfaz MMIO y la entrada SPI de la PPU final (o una interfaz de comandos equivalente).
