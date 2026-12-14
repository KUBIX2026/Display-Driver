/*
 * display_driver.c
 * Codificación de comandos y API de alto nivel de la PPU final.
 * No contiene dependencias de un SoC específico.
 */
#include "display_driver.h"

#include <stddef.h>

static int valid_slot(uint8_t slot)
{
    return slot < DD_SPRITES;
}

static int valid_cell(uint8_t cell)
{
    return cell < DD_TEXT_CELLS;
}

static void frame_fill(uint8_t frame[DD_FRAME_BYTES], uint8_t opcode,
                       uint8_t b1, uint8_t b2, uint8_t b3, uint8_t b4)
{
    frame[0] = opcode;
    frame[1] = b1;
    frame[2] = b2;
    frame[3] = b3;
    frame[4] = b4;
}

/* ---------------- Codificación pura ---------------- */

dd_status_t dd_encode_set_sprite(uint8_t frame[DD_FRAME_BYTES],
                                 uint8_t slot, uint8_t sprite_id,
                                 int8_t x, int8_t y)
{
    if (frame == NULL || !valid_slot(slot))
        return DD_ERR_ARG;

    /* La entrega 03 usa slot en b1, no codifica un número de pantalla. */
    frame_fill(frame, DD_OP_SET_SPRITE, slot, sprite_id,
               (uint8_t)x, (uint8_t)y);
    return DD_OK;
}

dd_status_t dd_encode_set_background(uint8_t frame[DD_FRAME_BYTES],
                                     uint8_t background_id)
{
    if (frame == NULL || background_id >= DD_BACKGROUNDS)
        return DD_ERR_ARG;

    frame_fill(frame, DD_OP_SET_BG, background_id, 0u, 0u, 0u);
    return DD_OK;
}

dd_status_t dd_encode_commit(uint8_t frame[DD_FRAME_BYTES])
{
    if (frame == NULL)
        return DD_ERR_ARG;

    frame_fill(frame, DD_OP_COMMIT, 0u, 0u, 0u, 0u);
    return DD_OK;
}

dd_status_t dd_encode_hide_sprite(uint8_t frame[DD_FRAME_BYTES],
                                  uint8_t slot)
{
    if (frame == NULL || !valid_slot(slot))
        return DD_ERR_ARG;

    frame_fill(frame, DD_OP_HIDE_SPRITE, slot, 0u, 0u, 0u);
    return DD_OK;
}

dd_status_t dd_encode_set_text(uint8_t frame[DD_FRAME_BYTES],
                               uint8_t cell, uint8_t character,
                               uint16_t color_rgb565)
{
    if (frame == NULL || !valid_cell(cell))
        return DD_ERR_ARG;

    frame_fill(frame, DD_OP_SET_TEXT_CELL, cell, character,
               (uint8_t)(color_rgb565 >> 8),
               (uint8_t)(color_rgb565 & 0x00FFu));
    return DD_OK;
}

dd_status_t dd_encode_hide_text(uint8_t frame[DD_FRAME_BYTES],
                                uint8_t cell)
{
    if (frame == NULL || !valid_cell(cell))
        return DD_ERR_ARG;

    frame_fill(frame, DD_OP_HIDE_TEXT_CELL, cell, 0u, 0u, 0u);
    return DD_OK;
}

/* ---------------- Manejador y transporte ---------------- */

dd_status_t dd_init(display_t *display, dd_tx_fn tx, void *ctx)
{
    if (display == NULL)
        return DD_ERR_ARG;

    display->tx = tx;
    display->ctx = ctx;
    return (tx != NULL) ? DD_OK : DD_ERR_TRANSPORT;
}

dd_status_t dd_send_raw(display_t *display,
                        const uint8_t frame[DD_FRAME_BYTES])
{
    if (display == NULL || display->tx == NULL || frame == NULL)
        return DD_ERR_TRANSPORT;

    return (display->tx(display->ctx, frame) == 0)
               ? DD_OK
               : DD_ERR_TRANSPORT;
}

static dd_status_t send_encoded(display_t *display, dd_status_t encode_status,
                                const uint8_t frame[DD_FRAME_BYTES])
{
    if (encode_status != DD_OK)
        return encode_status;

    return dd_send_raw(display, frame);
}

/* ---------------- API de alto nivel ---------------- */

dd_status_t dd_set_sprite(display_t *display, uint8_t slot,
                          uint8_t sprite_id, int8_t x, int8_t y)
{
    uint8_t frame[DD_FRAME_BYTES];
    dd_status_t status = dd_encode_set_sprite(frame, slot, sprite_id, x, y);
    return send_encoded(display, status, frame);
}

dd_status_t dd_set_background(display_t *display, uint8_t background_id)
{
    uint8_t frame[DD_FRAME_BYTES];
    dd_status_t status = dd_encode_set_background(frame, background_id);
    return send_encoded(display, status, frame);
}

dd_status_t dd_hide_sprite(display_t *display, uint8_t slot)
{
    uint8_t frame[DD_FRAME_BYTES];
    dd_status_t status = dd_encode_hide_sprite(frame, slot);
    return send_encoded(display, status, frame);
}

dd_status_t dd_set_text(display_t *display, uint8_t cell,
                         uint8_t character, uint16_t color_rgb565)
{
    uint8_t frame[DD_FRAME_BYTES];
    dd_status_t status = dd_encode_set_text(frame, cell, character,
                                            color_rgb565);
    return send_encoded(display, status, frame);
}

dd_status_t dd_set_text_xy(display_t *display, uint8_t column, uint8_t row,
                            uint8_t character, uint16_t color_rgb565)
{
    uint8_t cell;

    if (column >= DD_TEXT_COLS || row >= DD_TEXT_ROWS)
        return DD_ERR_ARG;

    cell = (uint8_t)(row * DD_TEXT_COLS + column);
    return dd_set_text(display, cell, character, color_rgb565);
}

dd_status_t dd_hide_text(display_t *display, uint8_t cell)
{
    uint8_t frame[DD_FRAME_BYTES];
    dd_status_t status = dd_encode_hide_text(frame, cell);
    return send_encoded(display, status, frame);
}

dd_status_t dd_commit(display_t *display)
{
    uint8_t frame[DD_FRAME_BYTES];
    dd_status_t status = dd_encode_commit(frame);
    return send_encoded(display, status, frame);
}
