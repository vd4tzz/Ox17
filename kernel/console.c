#include <kernel/console.h>

/* Most consoles that can be registered at once */
#define CONSOLE_MAX 4

static const struct console *consoles[CONSOLE_MAX];
static size_t                console_count;

bool console_register(const struct console *console) {
    if (console_count == CONSOLE_MAX) {
        return false;
    }
    consoles[console_count++] = console;
    return true;
}

void console_write(const char *s, size_t length) {
    for (size_t i = 0; i < console_count; i++) {
        consoles[i]->write(s, length);
    }
}
