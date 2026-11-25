#include "gdt.h"

#include "instruction.h"

#include <arch/cpu.h>
#include <stdint.h>

/*
 * Segment descriptor (one 8-byte GDT entry):
 *
 *  63       56 55   52 51     48 47        40 39                16 15         0
 * +-----------+-------+---------+------------+--------------------+-----------+
 * |   base    | flags |  limit  |   access   |        base        |   limit   |
 * |   31:24   |       |  19:16  |    byte    |        23:0        |    15:0   |
 * +-----------+-------+---------+------------+--------------------+-----------+
 *
 * Base and limit are split for compatibility with the 286 descriptor, which
 * only had limit 15:0 and base 23:0. In 64-bit mode the CPU ignores base and
 * limit of code and data segments.
 */

/*
 * Access byte:
 *
 *   7   6   5   4   3   2    1    0
 * +---+-------+---+---+----+----+---+
 * | P |  DPL  | S | E | DC | RW | A |
 * +---+-------+---+---+----+----+---+
 *
 * CPL is the current privilege level (the ring the CPU runs in), RPL the
 * requested privilege level (bits 1:0 of the selector).
 *
 * P    Present
 *        0 = not present. Loading a selector to it into ds, es, fs, gs or
 *            cs raises a segment not present fault, into ss a stack
 *            segment fault. ltr on a TSS with P = 0 also raises segment
 *            not present.
 *        1 = segment exists.
 *
 * DPL  Descriptor Privilege Level, ring 0 (most privileged) .. 3.
 *        Data in ds, es, fs, gs: loadable when CPL <= DPL and RPL <= DPL.
 *        Data in ss: DPL must equal CPL and RPL.
 *        Non-conforming code: entered only from CPL == DPL; an interrupt
 *          from a less privileged ring sets CPL = DPL and takes the stack
 *          from the TSS.
 *        Conforming code: entered from CPL >= DPL; CPL does not change.
 *      Any other case raises a general protection fault.
 *
 * S    Descriptor type
 *        0 = system segment. Bits 3:0 are not E, DC, RW, A: together they
 *            give the kind of descriptor: 0x2 LDT, 0x9 64-bit TSS
 *            available, 0xB 64-bit TSS busy (set by ltr), 0xC 64-bit call
 *            gate. System descriptors take two GDT entries.
 *        1 = code or data segment; bits 3:0 are E, DC, RW, A below.
 *
 * E    Executable
 *        0 = data segment: loadable into ds, es, fs, gs, and into ss if
 *            writable. Loading it into cs raises a general protection
 *            fault.
 *        1 = code segment: loadable into cs, and into ds, es, fs, gs if
 *            readable. Loading it into ss raises a general protection
 *            fault.
 *
 * DC   Code: Conforming
 *        0 = runs only from CPL == DPL.
 *        1 = also callable from a less privileged ring (CPL >= DPL); the
 *            code then runs at the caller's CPL.
 *      Data: Direction
 *        0 = grows up: valid offsets are 0 .. limit.
 *        1 = grows down: valid offsets are limit + 1 .. 0xFFFFFFFF
 *            (0xFFFF when DB = 0). Used for stacks in 16/32-bit mode.
 *
 * RW   Code: Readable
 *        0 = execute only: reading memory through the segment raises a
 *            general protection fault.
 *        1 = reads allowed.
 *      Data: Writable
 *        0 = read only: writes raise a general protection fault, and so
 *            does loading it into ss.
 *        1 = writes allowed.
 *
 * A    Accessed
 *        0 = not loaded since software last cleared it. The CPU writes
 *            the descriptor to set A on the next load, so a GDT in
 *            read-only memory with A = 0 causes a page fault.
 *        1 = loaded at least once; the CPU never clears it.
 *
 * The cases above are the full protected mode rules. In 64-bit mode the
 * CPU skips base and limit checks, ignores RW of code segments and, for
 * data segments in ds, es, fs, gs, only checks P. Loading ss still checks
 * P, DPL and RW. The CPU still sets A when it loads a descriptor.
 */
#define ACCESS_A_NOT_ACCESSED        (0 << 0)   /* not loaded yet */
#define ACCESS_A_ACCESSED            (1 << 0)   /* set by the CPU when loaded */
#define ACCESS_RW_CODE_EXEC_ONLY     (0 << 1)   /* code: reads fault */
#define ACCESS_RW_CODE_READABLE      (1 << 1)   /* code: reads allowed */
#define ACCESS_RW_DATA_READ_ONLY     (0 << 1)   /* data: writes fault */
#define ACCESS_RW_DATA_WRITABLE      (1 << 1)   /* data: writes allowed */
#define ACCESS_DC_CODE_NONCONFORMING (0 << 2)   /* code: only from CPL == DPL */
#define ACCESS_DC_CODE_CONFORMING    (1 << 2)   /* code: from CPL >= DPL */
#define ACCESS_DC_DATA_GROWS_UP      (0 << 2)   /* data: offsets 0 .. limit */
#define ACCESS_DC_DATA_GROWS_DOWN    (1 << 2)   /* data: offsets above limit */
#define ACCESS_E_DATA                (0 << 3)   /* data segment */
#define ACCESS_E_CODE                (1 << 3)   /* code segment */
#define ACCESS_S_SYSTEM              (0 << 4)   /* system segment, e.g. TSS */
#define ACCESS_S_CODE_DATA           (1 << 4)   /* code or data segment */
#define ACCESS_DPL(n)                ((n) << 5) /* privilege level, ring 0..3 */
#define ACCESS_P_NOT_PRESENT (0 << 7) /* loading a selector to it faults */
#define ACCESS_P_PRESENT     (1 << 7) /* segment exists */

/* Access byte -> bits 47:40 */
#define ACCESS(access) ((uint64_t)(access) << 40)

/*
 * Flags (bits 55:52 of the descriptor):
 *
 *    3    2    1    0
 * +----+----+----+-----+
 * | G  | DB | L  | AVL |
 * +----+----+----+-----+
 *
 * G    Granularity
 *        0 = limit counts bytes: the segment spans 0 .. limit, at most
 *            1 MiB (limit 0xFFFFF).
 *        1 = limit counts 4 KiB pages: the segment spans
 *            0 .. limit * 4096 + 0xFFF, at most 4 GiB.
 *
 * DB   Code: Default operand size
 *        0 = 16-bit code: operands and addresses default to 16 bits.
 *            Must be 0 when L = 1.
 *        1 = 32-bit code: operands and addresses default to 32 bits.
 *      L = 1 with DB = 1 is reserved; loading such a segment into cs
 *      raises a general protection fault.
 *      Data: Big
 *        0 = 16-bit: a stack segment pushes and pops through sp, and a
 *            grows-down segment ends at 0xFFFF.
 *        1 = 32-bit: a stack segment uses esp, and a grows-down segment
 *            ends at 0xFFFFFFFF.
 *
 * L    Long mode code
 *        0 = with long mode active, the code runs in compatibility mode,
 *            as 16- or 32-bit code chosen by DB. Must be 0 for data
 *            segments.
 *        1 = 64-bit code. Only valid for code segments.
 *
 * AVL  Available: free for software use; the CPU ignores it.
 *
 * In 64-bit mode the CPU ignores G and the limit of every code and data
 * segment, and DB of data segments: stack operations always use rsp.
 * Compatibility mode code (L = 0) still follows all of the rules above.
 */
#define FLAG_L_NOT_64BIT (0 << 1) /* compatibility mode code, or data */
#define FLAG_L_64BIT     (1 << 1) /* 64-bit code */
#define FLAG_DB_16BIT    (0 << 2) /* 16-bit; required when L = 1 */
#define FLAG_DB_32BIT    (1 << 2) /* 32-bit */
#define FLAG_G_BYTE      (0 << 3) /* limit counts bytes */
#define FLAG_G_4K        (1 << 3) /* limit counts 4 KiB pages */

/* Flags -> bits 55:52 */
#define FLAGS(flags) ((uint64_t)(flags) << 52)

#define BASE_HIGH  (0x00ULL << 56)     /* base 31:24 -> bits 63:56 */
#define LIMIT_HIGH (0xFULL << 48)      /* limit 19:16 -> bits 51:48 */
#define BASE_LOW   (0x000000ULL << 16) /* base 23:0 -> bits 39:16 */
#define LIMIT_LOW  (0xFFFFULL << 0)    /* limit 15:0 -> bits 15:0 */

// clang-format off

#define GDT_KERNEL_CODE_DESC                                                   \
    (BASE_HIGH |                                                               \
     FLAGS(FLAG_G_4K | FLAG_DB_16BIT | FLAG_L_64BIT) |                         \
     LIMIT_HIGH |                                                              \
     ACCESS(ACCESS_P_PRESENT | ACCESS_DPL(0) | ACCESS_S_CODE_DATA |            \
            ACCESS_E_CODE | ACCESS_DC_CODE_NONCONFORMING |                     \
            ACCESS_RW_CODE_READABLE | ACCESS_A_NOT_ACCESSED) |                 \
     BASE_LOW |                                                                \
     LIMIT_LOW)

#define GDT_KERNEL_DATA_DESC                                                   \
    (BASE_HIGH |                                                               \
     FLAGS(FLAG_G_4K | FLAG_DB_32BIT | FLAG_L_NOT_64BIT) |                     \
     LIMIT_HIGH |                                                              \
     ACCESS(ACCESS_P_PRESENT | ACCESS_DPL(0) | ACCESS_S_CODE_DATA |            \
            ACCESS_E_DATA | ACCESS_DC_DATA_GROWS_UP |                          \
            ACCESS_RW_DATA_WRITABLE | ACCESS_A_NOT_ACCESSED) |                 \
     BASE_LOW |                                                                \
     LIMIT_LOW)

#define GDT_USER_CODE_DESC                                                     \
    (BASE_HIGH |                                                               \
     FLAGS(FLAG_G_4K | FLAG_DB_16BIT | FLAG_L_64BIT) |                         \
     LIMIT_HIGH |                                                              \
     ACCESS(ACCESS_P_PRESENT | ACCESS_DPL(3) | ACCESS_S_CODE_DATA |            \
            ACCESS_E_CODE | ACCESS_DC_CODE_NONCONFORMING |                     \
            ACCESS_RW_CODE_READABLE | ACCESS_A_NOT_ACCESSED) |                 \
     BASE_LOW |                                                                \
     LIMIT_LOW)

#define GDT_USER_DATA_DESC                                                     \
    (BASE_HIGH |                                                               \
     FLAGS(FLAG_G_4K | FLAG_DB_32BIT | FLAG_L_NOT_64BIT) |                     \
     LIMIT_HIGH |                                                              \
     ACCESS(ACCESS_P_PRESENT | ACCESS_DPL(3) | ACCESS_S_CODE_DATA |            \
            ACCESS_E_DATA | ACCESS_DC_DATA_GROWS_UP |                          \
            ACCESS_RW_DATA_WRITABLE | ACCESS_A_NOT_ACCESSED) |                 \
     BASE_LOW |                                                                \
     LIMIT_LOW)

// clang-format on

/* Low 4 bits of a system descriptor's access byte: 64-bit TSS, not busy */
#define TSS_TYPE_AVAILABLE 0x9

static uint8_t ist_stacks[MAX_CPUS][IST_COUNT][IST_STACK_SIZE]
    __attribute__((aligned(16)));

/*
 * A TSS descriptor is 16 bytes: the low half has the layout of a segment
 * descriptor, the high half holds bits 63:32 of the base.
 */
static inline void gdt_set_tss(struct gdt *gdt, struct tss *tss) {
    uint64_t base  = (uint64_t)tss;
    uint64_t limit = sizeof(*tss) - 1;

    uint64_t low = (((base >> 24) & 0xFF) << 56) | FLAGS(FLAG_G_BYTE) |
                   (((limit >> 16) & 0xF) << 48) |
                   ACCESS(ACCESS_P_PRESENT | TSS_TYPE_AVAILABLE) |
                   ((base & 0xFFFFFF) << 16) | (limit & 0xFFFF);

    gdt->entries[GDT_TSS / 8]     = low;
    gdt->entries[GDT_TSS / 8 + 1] = base >> 32;
}

static void gdt_load(struct gdt *gdt) {
    struct desc_ptr ptr = {
        .limit = sizeof(gdt->entries) - 1,
        .base  = (uint64_t)gdt->entries,
    };

    lgdt(&ptr);

    // CS can only be changed by a far jump/return: push the new CS and a
    // return address, then lretq. Data segments are loaded directly;
    // fs and gs get the null selector since nothing uses them yet.
    asm volatile("pushq %[cs]\n\t"
                 "leaq 1f(%%rip), %%rax\n\t"
                 "pushq %%rax\n\t"
                 "lretq\n\t"
                 "1:\n\t"
                 "movw %[ds], %%ax\n\t"
                 "movw %%ax, %%ds\n\t"
                 "movw %%ax, %%es\n\t"
                 "movw %%ax, %%ss\n\t"
                 "xorl %%eax, %%eax\n\t"
                 "movw %%ax, %%fs\n\t"
                 "movw %%ax, %%gs\n\t"
                 :
                 : [cs] "i"(GDT_KERNEL_CODE), [ds] "i"(GDT_KERNEL_DATA)
                 : "rax", "memory");

    ltr(GDT_TSS);
}

void gdt_init_load(struct gdt *gdt, struct tss *tss, unsigned int cpu_id) {
    for (int i = 0; i < IST_COUNT; i++) {
        // Stacks grow down: the TSS holds the address just past the top
        tss->ist[i] = (uint64_t)&ist_stacks[cpu_id][i][IST_STACK_SIZE];
    }
    tss->iopb = sizeof(*tss);

    gdt->entries[0]                   = 0;
    gdt->entries[GDT_KERNEL_CODE / 8] = GDT_KERNEL_CODE_DESC;
    gdt->entries[GDT_KERNEL_DATA / 8] = GDT_KERNEL_DATA_DESC;
    gdt->entries[GDT_USER_DATA / 8]   = GDT_USER_DATA_DESC;
    gdt->entries[GDT_USER_CODE / 8]   = GDT_USER_CODE_DESC;

    gdt_set_tss(gdt, tss);

    gdt_load(gdt);
}
