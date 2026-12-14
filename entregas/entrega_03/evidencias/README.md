
## 4. Evidencia de las pruebas finales en hardware

Se realizaron pruebas funcionales del **Display Driver de la entrega 03** utilizando una pantalla LED HUB75 de 64 × 64 píxeles y una ESP32 como dispositivo maestro de comunicación SPI.

Las pruebas se ejecutaron con diferentes programas de demostración (`.ino`) cargados en la ESP32. Cada programa verifica una funcionalidad específica del controlador: visualización de fondos y sprites, interacción mediante un juego, representación de texto y prioridad entre capas.

A continuación se presentan los videos de las pruebas, organizados según el orden de ejecución:

### 4.1. Visualización básica: fondo y sprites en movimiento

Prueba inicial de funcionamiento del Display Driver. Demuestra la comunicación entre la ESP32 y la PPU, la selección de fondos y la visualización de sprites en el panel HUB75.

[Ver video de la prueba](https://github.com/user-attachments/assets/f72f7db0-e296-4636-b37c-c3d6dce96e2a)

### 4.2. Animación y movimiento de sprites controlado por el usuario

Demostración del movimiento de sprites en pantalla y de la actualización de la escena mediante comandos enviados desde la ESP32.

[Ver video de la prueba](https://github.com/user-attachments/assets/064b2da2-6d1b-4554-a86f-8dad08cbf2aa)

### 4.3. Juego Pong interactivo con teclado inalambrico

Prueba de una aplicación interactiva basada en Pong. Permite observar el uso del Display Driver en una aplicación que actualiza los elementos gráficos durante la ejecución del juego.

[Ver video de la prueba](https://github.com/user-attachments/assets/4be591c5-a56e-47e8-b692-7c1e8605b68f)

### 4.4. Testo completo de texto, sprites y fondos, controlado por el usario

Demostración de las funciones de representación de texto en el panel, incluyendo la escritura de caracteres y el uso de colores.

[Ver video de la prueba](https://github.com/user-attachments/assets/8d66ef41-1ed0-430c-9a26-d8018704880d)

### 4.5. Prueba de prioridad entre capas

Verificación del comportamiento de las capas gráficas y de la prioridad de visualización cuando diferentes elementos se superponen en pantalla.

[Ver video de la prueba](https://github.com/user-attachments/assets/03d8593e-a7fb-4755-be4f-566c9e2b8e4a)

---

**Nota:** Los videos corresponden a pruebas realizadas con la implementación RTL de la entrega 03 y los programas de prueba ejecutados desde la ESP32. Esta evidencia valida el funcionamiento del Display Driver en hardware mediante la interfaz SPI.
