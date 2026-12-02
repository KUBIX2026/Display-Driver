# Display Driver (PPU) — Consola NoNIENTENDO

Repositorio de diseño, documentación y desarrollo del controlador de video de la consola **NoNIENTENDO**, para el curso **Diseño Digital 1**.

El Display Driver, también denominado PPU (*Picture Processing Unit*), es el módulo encargado de recibir las órdenes gráficas del sistema de juego, construir la imagen que se mostrará en pantalla y controlar una matriz LED mediante la interfaz HUB75E.

El proyecto utiliza una FPGA Lattice ECP5-25K, implementada en la plataforma Colorlight 5A-75E v8.2, y una ESP32 como plataforma de pruebas para la comunicación SPI.

> **La entrega final es la [entrega 03](entregas/entrega_03/README.md).** Sus documentos, diagramas y código coinciden entre sí. Las entregas 01 y 02 documentan el proceso de diseño que llevó hasta ella.


## Estructura del proyecto

    Display-Driver/
    ├── README.md
    ├── entregas/
    │   ├── entrega_01/
    │   │   ├── diagramas/
    │   │   ├── codigos_verilog_sim/
    │   │   ├── firmware/
    │   │   └── documentos de diseño
    │   ├── entrega_02/
    │   │   ├── codigos_verilog_sim/
    │   │   └── firmware/
    │   └── entrega_03/              ← entrega actual
    │       ├── documentos 00 a 06
    │       ├── diagramas/
    │       ├── codigos_verilog_sim/
    │       ├── firmware/
    │       └── legacy/
    └── imgs/

## Objetivo del proyecto

El diseño del Display Driver se divide en dos funciones principales:

1. **Recepción de comandos por SPI:** recibir las órdenes que indican qué fondo debe utilizarse, qué sprites deben mostrarse (con sus identificadores y posiciones) y qué texto debe escribirse.
2. **Composición y visualización de la imagen:** combinar el fondo, el texto y los sprites, gestionar la transparencia y generar las señales necesarias para controlar el panel LED.

Los píxeles de los gráficos se almacenan en memorias de la FPGA. De esta manera, el sistema de juego indica qué elementos deben aparecer y dónde ubicarlos, sin necesidad de transmitir todos los píxeles de cada imagen en cada actualización.

## Plataforma y parámetros principales

| Parámetro | Especificación |
|---|---|
| FPGA | Lattice ECP5-25K |
| Plataforma | Colorlight 5A-75E v8.2 |
| Reloj del sistema | 25 MHz |
| Pantalla | Matriz LED HUB75E de 64 × 64 píxeles |
| Escaneo del panel | 1/32 |
| Interfaz de entrada | SPI esclavo, modo 0 |
| Formato gráfico | RGB565 en memoria; 5 bits por canal hacia el panel (PWM de 32 niveles) |
| Color transparente | `#0F081F` (`0x0843` en RGB565) |
| Refresco del panel | ≈ 381 Hz |

## Documentación y entregas

La documentación se organiza en entregas incrementales. Las dos primeras reúnen el diseño y los avances; la tercera es la implementación final y la que se entrega.

### Entrega 01 — Diseño y especificación

**[Consultar README de la entrega 01](entregas/entrega_01/README.md)**

Esta entrega establece las bases del diseño del periférico. Incluye la definición de los protocolos, el funcionamiento de la interfaz HUB75, la arquitectura propuesta para el compositor de sprites y el plan de verificación. Es el diseño inicial: la versión final de la especificación y de los diagramas está en la entrega 03.

Documentos principales:

- [00 — Protocolos de comunicación y control de pantalla](entregas/entrega_01/00%20-%20Protocolos%20de%20Comunicaci%C3%B3n%20y%20Control%20de%20Pantalla%20%28Display%20Driver%29.md)
- [01 — Display Driver Timing Controller](entregas/entrega_01/01%20-%20Display%20Driver%20timing%20controller.md)
- [02 — Diagrama de flujo](entregas/entrega_01/02%20-%20Diagrama%20de%20flujo.md)
- [03 — Especificación del Display Driver](entregas/entrega_01/03%20-%20Especificaci%C3%B3n%20del%20Display%20Driver.md)
- [04 — Diagramas del Display Driver](entregas/entrega_01/04%20-%20Diagramas%20display%20driver.md)
- [05 — Plan de pruebas](entregas/entrega_01/05%20-%20Planes%20de%20prueba.md)
- [06 — Seguimiento del Display Driver](entregas/entrega_01/06%20-%20Seguimiento%20del%20Display%20Driver.md)

### Entrega 02 — Avances de implementación

**[Consultar carpeta de la entrega 02](entregas/entrega_02/Readme.md)**

Esta carpeta reúne avances posteriores del código RTL y del firmware de pruebas. Permitió dar continuidad a la arquitectura definida en la primera entrega y avanzar hacia su implementación y verificación.

### Entrega 03 — Implementación final 1 sola pantalla

**[Consultar README de la entrega 03](entregas/entrega_03/README.md)**

Es la entrega final: el Display Driver completo, con compositor de fondo, texto y sprites, doble buffer, PWM y verificación en simulación y en hardware. Los documentos describen lo que realmente está implementado y los diagramas corresponden al código.

Documentos principales:

- [00 — Protocolo de comunicación](entregas/entrega_03/00%20-%20Protocolo%20de%20comunicaci%C3%B3n%20del%20Display%20Driver.md)
- [01 — Display Driver Timing Controller](entregas/entrega_03/01%20-%20Display%20Driver%20timing%20controller.md)
- [02 — Diagramas de flujo](entregas/entrega_03/02%20-%20Diagramas%20de%20flujo.md)
- [03 — Especificación del Display Driver](entregas/entrega_03/03%20-%20Especificaci%C3%B3n%20del%20Display%20Driver.md)
- [04 — Diagramas del Display Driver](entregas/entrega_03/04%20-%20Diagramas%20display%20driver.md)
- [05 — Plan de pruebas](entregas/entrega_03/05%20-%20Planes%20de%20prueba.md)
- [06 — Seguimiento del Display Driver](entregas/entrega_03/06%20-%20Seguimiento%20del%20Display%20Driver.md)

Los diagramas y documentos anteriores de esta entrega se conservan en [`entregas/entrega_03/legacy/`](entregas/entrega_03/legacy) como historial; no describen la implementación final.

## Arquitectura

El diseño final tiene los siguientes bloques funcionales:

- **Receptor SPI:** recibe las tramas de 40 bits enviadas por la ESP32 o por el sistema de juego.
- **Decodificador de comandos:** interpreta las 6 órdenes recibidas y valida la trama.
- **Registros de escena:** almacenan el fondo seleccionado, los 16 sprites y las 64 celdas de texto.
- **Memorias de gráficos:** almacenan los píxeles de los fondos y sprites, y la fuente de texto.
- **Compositor:** genera la imagen final (fondo, texto y sprites), respetando la transparencia, la posición y la prioridad.
- **Framebuffer (doble buffer):** almacena la imagen compuesta y permite mostrar una mientras se prepara la siguiente.
- **Controlador HUB75:** genera las señales de barrido, sincronización y datos RGB para el panel, con color mediante PWM.

La arquitectura se documenta en los diagramas y en la especificación de la [entrega 03](entregas/entrega_03/README.md).

## Transparencia y composición de sprites

Para evitar que los sprites se visualicen como rectángulos opacos, se utiliza un color reservado como clave de transparencia: `#0F081F`, equivalente a `0x0843` en RGB565.

Cuando el compositor encuentra este valor en un píxel del sprite, no escribe ese píxel en la imagen final. De esta manera, se conserva el fondo, el texto o el sprite que se encuentre debajo.

El compositor soporta sprites de diferentes dimensiones, superposición por prioridad (el slot 0 queda encima y el orden de capas es sprites > texto > fondo) y recorte de los píxeles que queden fuera de los límites de la pantalla.

## Código fuente y pruebas

La carpeta `entregas/entrega_03/codigos_verilog_sim/` contiene la implementación final: los módulos RTL, las pruebas de simulación (`*_TB.v`), el archivo de restricciones, los gráficos en formato `.hex`, las herramientas para generarlos y el `Makefile` (`make sim`, `make report`, `make bit`).

La carpeta `entregas/entrega_03/firmware/` contiene los programas de prueba para la ESP32 que comprueban que las órdenes SPI llegan y se dibujan correctamente.

Las carpetas `entregas/entrega_01/` y `entregas/entrega_02/` conservan los prototipos y el firmware de las etapas anteriores.

## Estado del proyecto

El proyecto se desarrolló de forma incremental:

- **Diseño y especificación:** definición de interfaces, restricciones, arquitectura y comportamiento esperado (entrega 01; versión final en la entrega 03).
- **Implementación:** módulos RTL y firmware del Display Driver completos (entrega 03).
- **Verificación:** 7 pruebas de simulación, comparación con un modelo de referencia, síntesis (29 de 56 EBR, 31 % de LUTs, 25 MHz) y validación en la plataforma física con la ESP32.
- **Pendiente:** integración con el SoC femtoRV32 y pruebas adicionales indicadas en el [seguimiento](entregas/entrega_03/06%20-%20Seguimiento%20del%20Display%20Driver.md).

