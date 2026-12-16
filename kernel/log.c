#include <kernel/console.h>
#include <kernel/log.h>
#include <kernel/panic.h>
#include <kernel/spinlock.h>
#include <stdint.h>

/* Bytes of log kept in memory */
#define RING_SIZE 16384

/* Circular buffer: once it is full, each new byte replaces the oldest one */
struct ring {
    char   data[RING_SIZE];
    size_t end;    /* where the next byte goes */
    size_t length; /* bytes held, at most RING_SIZE */
};

enum log_level log_threshold = LOG_LEVEL_INFO;

static struct ring     log_ring;
static struct spinlock log_lock;

/* Append the `length` bytes at `s` to `ring` */
static void ring_write(struct ring *ring, const char *s, size_t length)
{
    for (size_t i = 0; i < length; i++) {
        ring->data[ring->end] = s[i];
        ring->end             = (ring->end + 1) % RING_SIZE;
        if (ring->length < RING_SIZE) {
            ring->length++;
        }
    }
}

/*
 * Copy what `ring` holds, oldest byte first, into `buf` of `size` bytes, and
 * return how many bytes were copied. When the ring has wrapped, its oldest
 * line may be cut at the start: it is left out.
 */
static inline size_t ring_read(const struct ring *ring, char *buf, size_t size)
{
    size_t start   = ring->length < RING_SIZE ? 0 : ring->end;
    size_t skipped = 0;

    if (ring->length == RING_SIZE) {
        // Skip up to the end of the first line
        while (skipped < ring->length) {
            char c = ring->data[(start + skipped) % RING_SIZE];
            skipped++;
            if (c == '\n') {
                break;
            }
        }
    }

    size_t copied = 0;
    for (size_t i = skipped; i < ring->length && copied < size; i++) {
        buf[copied++] = ring->data[(start + i) % RING_SIZE];
    }
    return copied;
}

/*
 * Record the `length` bytes at `s` as one message of `level`. It always goes
 * into the ring; it also goes to the consoles when `level` is at most
 * log_threshold. Messages from different CPUs do not mix.
 */
void log_write(enum log_level level, const char *s, size_t length)
{
    uint64_t flags;
    bool     panic = panicking();

    if (!panic)
        flags = spinlock_lock(&log_lock);

    ring_write(&log_ring, s, length);
    if (level <= log_threshold) {
        console_write(s, length);
    }

    if (!panic)
        spinlock_unlock(&log_lock, flags);
}

/*
 * Copy the log kept in memory, oldest message first, into `buf` of `size`
 * bytes. Returns the number of bytes copied; the result has no null at the
 * end. When the log does not fit, the newest messages are left out.
 */
size_t log_read(char *buf, size_t size)
{
    uint64_t flags = spinlock_lock(&log_lock);

    size_t copied = ring_read(&log_ring, buf, size);

    spinlock_unlock(&log_lock, flags);
    return copied;
}
