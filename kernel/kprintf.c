#include <kernel/kprintf.h>
#include <kernel/log.h>
#include <limits.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

/* Longest line printf() sends, level tag included; longer output is cut */
#define PRINTF_BUFFER_SIZE 256

/*
 * %zd names the signed type of size_t; C has no name for it, so ptrdiff_t
 * stands in
 * */
static_assert(sizeof(ptrdiff_t) == sizeof(size_t));

/* Type of the integer argument, from the length modifier */
enum length {
    LENGTH_NONE, /* int */
    LENGTH_L,    /* l: long */
    LENGTH_LL,   /* ll: long long */
    LENGTH_Z,    /* z: size_t */
};

/* One conversion specification: %[flags][width][length]type */
struct spec {
    bool        left;      /* '-': pad on the right */
    bool        plus;      /* '+': signed numbers always get a sign */
    bool        space;     /* ' ': a space where a '+' would go */
    bool        alternate; /* '#': 0x for x, 0b for b */
    bool        zero;      /* '0': pad numbers with zeros */
    size_t      width;     /* minimum number of characters */
    enum length length;
};

/* Buffer that vsnprintf() writes into */
struct output {
    char  *buf;
    size_t size;
    size_t len; /* characters produced so far, including those cut off */
};

/*
 * Append `c` to `out`. Once the buffer is full, `c` is only counted: the
 * last byte stays free for the terminating null.
 */
static void output_putc(struct output *out, char c) {
    // less than not equal, since the last byte is reserved for '\0' in case
    // the buffer size reach to max size - 1.
    if (out->len + 1 < out->size) {
        out->buf[out->len] = c;
    }
    out->len++;
}

/*
 * Append `count` copies of `c` to `out`. Copies past the end of the buffer
 * are only counted, so a huge width costs no time.
 */
static void output_pad(struct output *out, char c, size_t count) {
    while (count > 0 && out->len + 1 < out->size) {
        output_putc(out, c);
        count--;
    }
    out->len += count;
}

/* Append the `length` bytes at `s` to `out` */
static void output_bytes(struct output *out, const char *s, size_t length) {
    for (size_t i = 0; i < length; i++) {
        output_putc(out, s[i]);
    }
}

/*
 * Append the `length` bytes at `s` to `out`, padded with spaces to the width
 * of `spec`
 */
static void output_padded(struct output     *out,
                          const struct spec *spec,
                          const char        *s,
                          size_t             length) {
    size_t padding = spec->width > length ? spec->width - length : 0;

    if (!spec->left) {
        output_pad(out, ' ', padding);
    }
    output_bytes(out, s, length);
    if (spec->left) {
        output_pad(out, ' ', padding);
    }
}

/*
 * Append `value` written in `base` to `out`.
 *
 * `prefix` is written before the digits. It is one of:
 *   - a sign: "-", "+" or " "
 *   - a base mark: "0x", "0X" or "0b"
 *   - an empty string, for none
 *
 * `upper` picks the digits A-F over a-f.
 *
 * The value 0 is written as the single digit 0.
 *
 * The prefix and the digits together are compared with the width of `spec`.
 * When the width is greater, the difference is filled with padding:
 *   - '-' flag: spaces after the digits; the '0' flag is ignored
 *   - '0' flag: zeros between the prefix and the digits
 *   - neither: spaces before the prefix
 * When it is not, nothing is added: a number is never cut.
 */
static void output_integer(struct output     *out,
                           const struct spec *spec,
                           uintmax_t          value,
                           unsigned int       base,
                           bool               upper,
                           const char        *prefix) {
    const char *symbols = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    // Base 2 needs the most digits: one per bit
    char   reversed[sizeof(uintmax_t) * CHAR_BIT];
    size_t count = 0;

    // Digits come out lowest first, so they are stored reversed
    do {
        reversed[count++] = symbols[value % base];
        value /= base;
    } while (value != 0);

    size_t prefix_length = 0;
    while (prefix[prefix_length] != '\0') {
        prefix_length++;
    }

    size_t length  = prefix_length + count;
    size_t padding = spec->width > length ? spec->width - length : 0;
    size_t zeros   = 0;

    if (spec->left) {
        // The '0' flag is ignored when '-' is set
    } else if (spec->zero) {
        // Zeros go between the prefix and the digits: -0042, not 00-42
        zeros   = padding;
        padding = 0;
    } else {
        output_pad(out, ' ', padding);
        padding = 0;
    }

    output_bytes(out, prefix, prefix_length);
    output_pad(out, '0', zeros);
    while (count > 0) {
        output_putc(out, reversed[--count]);
    }
    output_pad(out, ' ', padding);
}

/* Take the next signed integer argument of type `length` */
static intmax_t arg_signed(va_list *args, enum length length) {
    switch (length) {
    case LENGTH_L:
        return va_arg(*args, long);
    case LENGTH_LL:
        return va_arg(*args, long long);
    case LENGTH_Z:
        return va_arg(*args, ptrdiff_t);
    default:
        return va_arg(*args, int);
    }
}

/* Take the next unsigned integer argument of type `length` */
static uintmax_t arg_unsigned(va_list *args, enum length length) {
    switch (length) {
    case LENGTH_L:
        return va_arg(*args, unsigned long);
    case LENGTH_LL:
        return va_arg(*args, unsigned long long);
    case LENGTH_Z:
        return va_arg(*args, size_t);
    default:
        return va_arg(*args, unsigned int);
    }
}

/*
 * Read the decimal number at `*fmt` and move `*fmt` past it. Values above
 * INT_MAX are held at INT_MAX + 1: the output could not be counted in an
 * int anyway.
 */
static size_t parse_number(const char **fmt) {
    size_t value = 0;

    while (**fmt >= '0' && **fmt <= '9') {
        value = value * 10 + (size_t)(**fmt - '0');
        if (value > (size_t)INT_MAX) {
            value = (size_t)INT_MAX + 1;
        }
        (*fmt)++;
    }
    return value;
}

/*
 * Read the length modifier at `*fmt`, if any, and move `*fmt` past it
 */
static enum length parse_length(const char **fmt) {
    enum length length = LENGTH_NONE;

    if (**fmt == 'l') {
        (*fmt)++;
        length = LENGTH_L;
        if (**fmt == 'l') {
            (*fmt)++;
            length = LENGTH_LL;
        }
    } else if (**fmt == 'z') {
        (*fmt)++;
        length = LENGTH_Z;
    }
    return length;
}

/*
 * Write `fmt` into `buf` of `size` bytes, with each conversion replaced by
 * the next argument from `args`.
 *
 * The result is always null terminated when `size` is not 0. Output that does
 * not fit is cut off. `buf` may be null when `size` is 0.
 *
 * A conversion is %[flags][width][length]type. Only the type is required; the
 * parts that are there must come in this order.
 *
 * Flags, any number of them, in any order:
 *   '-'   pad on the right instead of the left
 *   '+'   write '+' on positive numbers (d and i only)
 *   ' '   write a space on positive numbers (d and i only); ignored with '+'
 *   '#'   write 0x, 0X or 0b before a number that is not 0
 *   '0'   pad with zeros instead of spaces; ignored with '-'
 *
 * Width: the minimum number of characters, as decimal digits. A longer value
 * is written whole, never cut.
 *
 * Length: the type of the argument.
 *   (none)  int / unsigned int
 *   l       long / unsigned long
 *   ll      long long / unsigned long long
 *   z       size_t
 *
 * Type:
 *   d i   signed decimal
 *   u     unsigned decimal
 *   x X   hexadecimal, with a-f or A-F
 *   b     binary
 *   c     one character
 *   s     string; a null pointer is written as "(null)"
 *   p     pointer: 0x and 16 hexadecimal digits; flags and width do not apply
 *   %     a literal '%'
 *
 * Any other conversion is not supported, for example a precision or o. It is
 * written as it is, from the '%' to the character that was not understood.
 *
 * Returns the length the whole result would have, without the null. A value
 * of `size` or more means the output was cut off. Returns a negative value if
 * the length does not fit in an int.
 */
int vsnprintf(char *buf, size_t size, const char *fmt, va_list args) {
    struct output out = {.buf = buf, .size = size, .len = 0};

    // Helpers take a pointer to a local copy: on x86_64 va_list is an
    // array, so &args of a va_list parameter would not be a va_list *
    va_list ap;
    va_copy(ap, args);

    for (; *fmt != '\0'; fmt++) {
        if (*fmt != '%') {
            output_putc(&out, *fmt);
            continue;
        }

        // Kept to write a conversion this function does not handle as it is
        const char *start = fmt;
        fmt++;

        // Every part not given keeps its zero value: no flag, width 0, no
        // length modifier
        struct spec spec = {};

        // 1. Flags: any of - + space # 0, in any order, repeats allowed.
        // fmt++ in the for header steps past each flag; break skips it, so
        // fmt is left on the first character that is not a flag.
        for (;; fmt++) {
            if (*fmt == '-') {
                spec.left = true;
            } else if (*fmt == '+') {
                spec.plus = true;
            } else if (*fmt == ' ') {
                spec.space = true;
            } else if (*fmt == '#') {
                spec.alternate = true;
            } else if (*fmt == '0') {
                spec.zero = true;
            } else {
                break;
            }
        }

        // 2. Width
        spec.width = parse_number(&fmt);

        // 3. Length modifier: the type of the argument, so va_arg reads the
        // right number of bytes
        spec.length = parse_length(&fmt);

        // The format ends inside the conversion: write what there is
        if (*fmt == '\0') {
            output_bytes(&out, start, (size_t)(fmt - start));
            break;
        }

        // 4. Type: the one part that must be there. It picks how the next
        // argument is read and how it is written. A type that does not
        // exist, or a length that does not go with it, clears `handled`.
        bool handled = true;

        switch (*fmt) {
        // Signed decimal
        case 'd':
        case 'i': {
            intmax_t value    = arg_signed(&ap, spec.length);
            bool     negative = value < 0;
            // Negate as unsigned: -value overflows for INTMAX_MIN
            uintmax_t magnitude =
                negative ? 0 - (uintmax_t)value : (uintmax_t)value;
            const char *sign = negative     ? "-"
                               : spec.plus  ? "+"
                               : spec.space ? " "
                                            : "";
            output_integer(&out, &spec, magnitude, 10, false, sign);
            break;
        }
        // Unsigned: decimal, hexadecimal, binary. '+' and space do not
        // apply: there is no sign to show.
        case 'u':
        case 'x':
        case 'X':
        case 'b': {
            uintmax_t value = arg_unsigned(&ap, spec.length);
            unsigned  base;
            switch (*fmt) {
            case 'u':
                base = 10;
                break;
            case 'b':
                base = 2;
                break;
            default:
                base = 16;
                break;
            }

            // '#' marks the base, except on 0: 0x0 would say nothing more
            const char *prefix = "";
            if (spec.alternate && value != 0) {
                switch (*fmt) {
                case 'x':
                    prefix = "0x";
                    break;
                case 'X':
                    prefix = "0X";
                    break;
                case 'b':
                    prefix = "0b";
                    break;
                }
            }

            output_integer(&out, &spec, value, base, *fmt == 'X', prefix);
            break;
        }
        // One character
        case 'c':
            if (spec.length == LENGTH_NONE) {
                // char arguments are promoted to int when passed through ...
                char c = (char)va_arg(ap, int);
                output_padded(&out, &spec, &c, 1);
            } else {
                handled = false;
            }
            break;
        // A string
        case 's':
            if (spec.length == LENGTH_NONE) {
                const char *s = va_arg(ap, const char *);
                if (s == nullptr) {
                    s = "(null)";
                }
                size_t length = 0;
                while (s[length] != '\0') {
                    length++;
                }
                output_padded(&out, &spec, s, length);
            } else {
                handled = false;
            }
            break;
        // A pointer, written as an address
        case 'p': {
            if (spec.length != LENGTH_NONE) {
                handled = false;
                break;
            }
            // Always 0x and all 16 digits, whatever flags and width were
            // given: the same as %#018lx
            struct spec pointer = {
                .zero  = true,
                .width = 2 + sizeof(uintptr_t) * 2,
            };
            output_integer(&out, &pointer, (uintptr_t)va_arg(ap, void *), 16,
                           false, "0x");
            break;
        }
        // %% is a literal '%'
        case '%':
            output_putc(&out, '%');
            break;
        default:
            handled = false;
            break;
        }

        // Write a conversion that was not handled as it is, from '%' to the
        // type character, so the mistake shows in the output
        if (!handled) {
            output_bytes(&out, start, (size_t)(fmt - start) + 1);
        }
    }

    va_end(ap);

    // Terminate the string: right after the output, or in the last byte
    // when the output was cut off
    if (size > 0) {
        buf[out.len < size ? out.len : size - 1] = '\0';
    }
    if (out.len > (size_t)INT_MAX) {
        return -1;
    }
    return (int)out.len;
}

/*
 * Format `fmt` and its arguments like vsnprintf() and log the result as one
 * message: a line, so `fmt` should end in a newline.
 *
 * `fmt` may start with a level prefix (LOG_ERROR, LOG_WARN, LOG_INFO or
 * LOG_DEBUG); without one the level is LOG_LEVEL_INFO. The prefix is not part
 * of the output. The message is written with a tag in front of it that names
 * the level, such as "[info ] ", and goes through log_write().
 *
 * A message longer than PRINTF_BUFFER_SIZE - 1 characters, tag included, is
 * cut off. Returns what vsnprintf() returns for the formatted text, without
 * the tag.
 */
int kprintf(const char *fmt, ...) {
    // The tag of each level, all of the same width so messages line up
    static const char *const tags[] = {
        [LOG_LEVEL_ERROR] = "[error] ",
        [LOG_LEVEL_WARN]  = "[warn ] ",
        [LOG_LEVEL_INFO]  = "[info ] ",
        [LOG_LEVEL_DEBUG] = "[debug] ",
    };

    // The prefix is read from `fmt` only, never from the formatted text
    enum log_level level = LOG_LEVEL_INFO;
    if (fmt[0] == LOG_MARKER[0] && fmt[1] >= '0' && fmt[1] <= '3') {
        level = (enum log_level)(fmt[1] - '0');
        fmt += 2;
    }

    char   buf[PRINTF_BUFFER_SIZE];
    size_t tag_length = 0;
    for (const char *tag = tags[level]; *tag != '\0'; tag++) {
        buf[tag_length++] = *tag;
    }

    // remain buffer size
    size_t buf_size = sizeof(buf) - tag_length;

    va_list args;
    va_start(args);
    int length = vsnprintf(buf + tag_length, buf_size, fmt, args);
    va_end(args);

    size_t log_len = tag_length;
    if (length < 0 || (size_t)length >= buf_size) {
        // In this case, kprintf buffer is full, output cut off.
        // So the last byte in kprintf buffer is '\0',
        // we don't take it to log buffer.
        log_len += buf_size - 1;
    } else {
        log_len += (size_t)length;
    }

    log_write(level, buf, log_len);
    return length;
}
