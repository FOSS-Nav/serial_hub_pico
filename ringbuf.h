/*
 * Single-producer / single-consumer ring buffer.
 *
 * The producer may run in an interrupt handler (UART RX) while the consumer
 * runs in the main loop, or vice versa.  One slot is kept free so that a full
 * buffer can be distinguished from an empty one without a separate counter.
 */

#ifndef SERIAL_HUB_RINGBUF_H
#define SERIAL_HUB_RINGBUF_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t *buf;
    uint16_t size;          /* must be a power of two */
    volatile uint16_t head; /* written by the producer */
    volatile uint16_t tail; /* written by the consumer */
} ringbuf_t;

void ringbuf_init(ringbuf_t *rb, uint8_t *storage, uint16_t size);

bool ringbuf_push(ringbuf_t *rb, uint8_t byte);
bool ringbuf_pop(ringbuf_t *rb, uint8_t *out);

uint16_t ringbuf_write(ringbuf_t *rb, const uint8_t *data, uint16_t len);
uint16_t ringbuf_read(ringbuf_t *rb, uint8_t *data, uint16_t len);

uint16_t ringbuf_used(const ringbuf_t *rb);
uint16_t ringbuf_free(const ringbuf_t *rb);
bool ringbuf_is_empty(const ringbuf_t *rb);
bool ringbuf_is_full(const ringbuf_t *rb);

#endif /* SERIAL_HUB_RINGBUF_H */
