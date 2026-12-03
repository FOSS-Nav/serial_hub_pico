#include "ringbuf.h"

#include "pico.h"

static inline uint16_t ringbuf_mask(const ringbuf_t *rb) {
    return (uint16_t)(rb->size - 1u);
}

void ringbuf_init(ringbuf_t *rb, uint8_t *storage, uint16_t size) {
    rb->buf = storage;
    rb->size = size;
    rb->head = 0;
    rb->tail = 0;
}

bool ringbuf_push(ringbuf_t *rb, uint8_t byte) {
    uint16_t head = rb->head;
    uint16_t next = (uint16_t)((head + 1u) & ringbuf_mask(rb));

    if (next == rb->tail) {
        return false; /* full */
    }

    rb->buf[head] = byte;
    __compiler_memory_barrier();
    rb->head = next;
    return true;
}

bool ringbuf_pop(ringbuf_t *rb, uint8_t *out) {
    uint16_t tail = rb->tail;

    if (tail == rb->head) {
        return false; /* empty */
    }

    *out = rb->buf[tail];
    __compiler_memory_barrier();
    rb->tail = (uint16_t)((tail + 1u) & ringbuf_mask(rb));
    return true;
}

uint16_t ringbuf_write(ringbuf_t *rb, const uint8_t *data, uint16_t len) {
    uint16_t written = 0;

    while (written < len && ringbuf_push(rb, data[written])) {
        written++;
    }

    return written;
}

uint16_t ringbuf_read(ringbuf_t *rb, uint8_t *data, uint16_t len) {
    uint16_t read = 0;

    while (read < len && ringbuf_pop(rb, &data[read])) {
        read++;
    }

    return read;
}

uint16_t ringbuf_used(const ringbuf_t *rb) {
    return (uint16_t)((rb->head - rb->tail) & ringbuf_mask(rb));
}

uint16_t ringbuf_free(const ringbuf_t *rb) {
    return (uint16_t)(ringbuf_mask(rb) - ringbuf_used(rb));
}

bool ringbuf_is_empty(const ringbuf_t *rb) {
    return rb->head == rb->tail;
}

bool ringbuf_is_full(const ringbuf_t *rb) {
    return (uint16_t)((rb->head + 1u) & ringbuf_mask(rb)) == rb->tail;
}
