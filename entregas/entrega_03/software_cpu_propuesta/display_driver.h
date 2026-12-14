/*
 * display_driver.h
 * API C tentativa para el Display Driver final (entrega 03).
 *
 * Compatible con el protocolo real de entregas/entrega_03:
 *   - Una pantalla HUB75 de 64x64.
 *   - SPI esclavo, modo 0, MSB primero.
 *   - Tramas de exactamente 5 bytes (40 bits).
 *   - Seis comandos: SET_SPRITE, SET_BG, COMMIT, HIDE_SPRITE,
 *     SET_TEXT_CELL y HIDE_TEXT_CELL.
 *
 * IMPORTANTE:
 * Esta capa codifica y valida comandos. El transporte (dd_tx_fn) debe
 * entregar los cinco bytes al receptor SPI de la FPGA. El HUB75 de KUBIX
 * actualmente expone otra interfaz MMIO (escritura de píxeles de 32 bits);
 * no implementa por sí solo este transporte de tramas.
 */
#ifndef DISPLAY_DRIVER_H
#define DISPLAY_DRIVER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DD_FRAME_BYTES             5u
#define DD_SPRITES                 16u
#define DD_TEXT_CELLS              64u
#define DD_TEXT_COLS               8u
#define DD_TEXT_ROWS               8u
#define DD_BACKGROUNDS             4u

/* Códigos de operación definidos por spi_decoder.v de la entrega 03. */
typedef enum {
    DD_OP_SET_SPRITE     = 0x01,
    DD_OP_SET_BG         = 0x02,
    DD_OP_COMMIT         = 0x03,
    DD_OP_HIDE_SPRITE    = 0x04,
    DD_OP_SET_TEXT_CELL  = 0x05,
    DD_OP_HIDE_TEXT_CELL = 0x06
} dd_op_t;

typedef enum {
    DD_OK            =  0,
    DD_ERR_ARG       = -1, /* Argumento inválido; no se transmite ninguna trama. */
    DD_ERR_TRANSPORT = -2  /* El callback de transporte informó un error. */
} dd_status_t;

/*
 * Transporte de plataforma.
 *
 * Debe transmitir exactamente frame[0]..frame[4], MSB primero, bajo una
 * única aserción de CS. Para la PPU final esto corresponde a SPI modo 0.
 * Devuelve 0 si la trama se transmitió correctamente y distinto de 0 si falla.
 *
 * Esta función debe implementarse en la plataforma que integre la PPU final
 * con el SoC. No se presupone una dirección MMIO que no exista en el RTL.
 */
typedef int (*dd_tx_fn)(void *ctx, const uint8_t frame[DD_FRAME_BYTES]);

typedef struct {
    dd_tx_fn tx;
    void *ctx;
} display_t;

/* Inicializa el manejador. No transmite nada. */
dd_status_t dd_init(display_t *display, dd_tx_fn tx, void *ctx);

/* Codificación pura: construye tramas sin acceder al hardware. */
dd_status_t dd_encode_set_sprite(uint8_t frame[DD_FRAME_BYTES],
                                 uint8_t slot, uint8_t sprite_id,
                                 int8_t x, int8_t y);
dd_status_t dd_encode_set_background(uint8_t frame[DD_FRAME_BYTES],
                                     uint8_t background_id);
dd_status_t dd_encode_commit(uint8_t frame[DD_FRAME_BYTES]);
dd_status_t dd_encode_hide_sprite(uint8_t frame[DD_FRAME_BYTES],
                                  uint8_t slot);
dd_status_t dd_encode_set_text(uint8_t frame[DD_FRAME_BYTES],
                               uint8_t cell, uint8_t character,
                               uint16_t color_rgb565);
dd_status_t dd_encode_hide_text(uint8_t frame[DD_FRAME_BYTES],
                                uint8_t cell);

/* Envía una trama ya construida (útil para diagnóstico). */
dd_status_t dd_send_raw(display_t *display,
                        const uint8_t frame[DD_FRAME_BYTES]);

/* API de alto nivel: valida, codifica y transmite una orden. */
dd_status_t dd_set_sprite(display_t *display, uint8_t slot,
                          uint8_t sprite_id, int8_t x, int8_t y);
dd_status_t dd_set_background(display_t *display, uint8_t background_id);
dd_status_t dd_hide_sprite(display_t *display, uint8_t slot);
dd_status_t dd_set_text(display_t *display, uint8_t cell,
                         uint8_t character, uint16_t color_rgb565);
dd_status_t dd_set_text_xy(display_t *display, uint8_t column, uint8_t row,
                            uint8_t character, uint16_t color_rgb565);
dd_status_t dd_hide_text(display_t *display, uint8_t cell);
dd_status_t dd_commit(display_t *display);

#ifdef __cplusplus
}
#endif

#endif /* DISPLAY_DRIVER_H */
