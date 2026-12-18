/* =========================================================================
 * memtype.c - Reports the memory type (UC / WC / WT / WP / WB) the CPU uses
 * for an address, by reading CR3 (page tables), the PAT MSR and the MTRRs.
 * Read-only. Valid while the firmware's identity mapping is active, i.e.
 * under UEFI boot services; the bare-metal layer can reuse it as is as long
 * as it keeps an identity map.
 * ========================================================================= */

#include <stddef.h>
#include "memtype.h"

#define MSR_MTRRCAP        0x0FEU
#define MSR_MTRR_PHYSBASE0 0x200U
#define MSR_MTRR_DEF_TYPE  0x2FFU
#define MSR_PAT            0x277U

#define T_UC   0U
#define T_WC   1U
#define T_WT   4U
#define T_WP   5U
#define T_WB   6U
#define T_UCM  7U   /* UC- (PAT only) */
#define T_NONE 0xFFU

static inline uint64_t rdmsr(uint32_t msr) {
    uint32_t lo, hi;
    __asm__ volatile("rdmsr" : "=a"(lo), "=d"(hi) : "c"(msr));
    return ((uint64_t)hi << 32) | lo;
}

static inline void cpuid(uint32_t leaf, uint32_t *a, uint32_t *b, uint32_t *c, uint32_t *d) {
    __asm__ volatile("cpuid" : "=a"(*a), "=b"(*b), "=c"(*c), "=d"(*d) : "a"(leaf), "c"(0));
}

static inline void wrmsr(uint32_t msr, uint64_t v) {
    __asm__ volatile("wrmsr" : : "c"(msr), "a"((uint32_t)v), "d"((uint32_t)(v >> 32)) : "memory");
}

static inline void wbinvd(void)  { __asm__ volatile("wbinvd" : : : "memory"); }
static inline void mfence(void)  { __asm__ volatile("mfence" : : : "memory"); }
static inline void invlpg(uint64_t a) { __asm__ volatile("invlpg (%0)" : : "r"(a) : "memory"); }

static inline uint64_t irq_save(void) {
    uint64_t f;
    __asm__ volatile("pushfq; popq %0; cli" : "=r"(f) : : "memory");
    return f;
}

static inline void irq_restore(uint64_t f) {
    if (f & 0x200U) __asm__ volatile("sti" : : : "memory");
}

static inline uint64_t read_cr3(void) {
    uint64_t v;
    __asm__ volatile("mov %%cr3, %0" : "=r"(v));
    return v;
}

static inline uint64_t read_cr4(void) {
    uint64_t v;
    __asm__ volatile("mov %%cr4, %0" : "=r"(v));
    return v;
}

static const char *type_name(uint32_t t) {
    switch (t) {
    case T_UC:  return "UC";
    case T_WC:  return "WC";
    case T_WT:  return "WT";
    case T_WP:  return "WP";
    case T_WB:  return "WB";
    case T_UCM: return "UC-";
    default:    return "?";
    }
}

/* ---- tiny string builder (no libc) ----------------------------------- */
static char   g_buf[640];
static size_t g_len;

static void put_str(const char *s) {
    while (*s && g_len < sizeof(g_buf) - 1U) g_buf[g_len++] = *s++;
    g_buf[g_len] = '\0';
}

static void put_dec(uint64_t v) {
    char tmp[21];
    int n = 0;
    if (v == 0) tmp[n++] = '0';
    while (v) { tmp[n++] = (char)('0' + (v % 10U)); v /= 10U; }
    while (n) {
        if (g_len < sizeof(g_buf) - 1U) g_buf[g_len++] = tmp[--n]; else n--;
    }
    g_buf[g_len] = '\0';
}

static void put_hex(uint64_t v) {
    static const char digits[] = "0123456789ABCDEF";
    int i;
    put_str("0x");
    for (i = 60; i >= 0; i -= 4) {
        if (g_len < sizeof(g_buf) - 1U) g_buf[g_len++] = digits[(v >> i) & 0xFU];
    }
    g_buf[g_len] = '\0';
}

/* ---- page walk ---------------------------------------------------------- */
/* Returns a pointer to the leaf entry that maps 'va' and fills *level
 * (1 = 4 KiB, 2 = 2 MiB, 3 = 1 GiB), or NULL if not mapped. *rw = 1 when
 * every level of the walk allows writes. */
static uint64_t *page_walk_ptr(uint64_t va, int *level, int *rw) {
    const uint64_t ADDR_MASK = 0x000FFFFFFFFFF000ULL;
    uint64_t *tbl = (uint64_t *)(uintptr_t)(read_cr3() & ADDR_MASK);
    uint64_t *ep;
    uint64_t e;
    int w = 1;

    ep = &tbl[(va >> 39) & 0x1FFU]; e = *ep;
    if (!(e & 1U)) return NULL;
    w &= (int)((e >> 1) & 1U);

    tbl = (uint64_t *)(uintptr_t)(e & ADDR_MASK);
    ep = &tbl[(va >> 30) & 0x1FFU]; e = *ep;
    if (!(e & 1U)) return NULL;
    w &= (int)((e >> 1) & 1U);
    if (e & 0x80U) { *level = 3; *rw = w; return ep; }

    tbl = (uint64_t *)(uintptr_t)(e & ADDR_MASK);
    ep = &tbl[(va >> 21) & 0x1FFU]; e = *ep;
    if (!(e & 1U)) return NULL;
    w &= (int)((e >> 1) & 1U);
    if (e & 0x80U) { *level = 2; *rw = w; return ep; }

    tbl = (uint64_t *)(uintptr_t)(e & ADDR_MASK);
    ep = &tbl[(va >> 12) & 0x1FFU]; e = *ep;
    if (!(e & 1U)) return NULL;
    w &= (int)((e >> 1) & 1U);
    *level = 1;
    *rw = w;
    return ep;
}

/* Returns 1 and fills *entry / *level when 'va' is mapped. */
static int page_walk(uint64_t va, uint64_t *entry, int *level) {
    int rw;
    uint64_t *ep = page_walk_ptr(va, level, &rw);
    if (!ep) return 0;
    *entry = *ep;
    return 1;
}

/* 1 if the memory holding page-table entry 'ep' can be written. A write to a
 * read-only table would raise a fault, which the firmware handles by
 * stopping, so this is checked before touching anything. */
static int entry_writable(uint64_t *ep) {
    int level = 0, rw = 0;
    return page_walk_ptr((uint64_t)(uintptr_t)ep, &level, &rw) != NULL && rw;
}

/* ---- MTRR lookup -------------------------------------------------------- */
/* Returns the MTRR type for addr, or T_NONE if MTRRs are unavailable.
 * *which = index of the variable MTRR that matched, or -1 for the default. */
static uint32_t mtrr_type(uint64_t addr, int *which, int *enabled) {
    uint64_t cap = rdmsr(MSR_MTRRCAP);
    uint64_t def = rdmsr(MSR_MTRR_DEF_TYPE);
    uint32_t vcnt = (uint32_t)(cap & 0xFFU);
    uint32_t i;
    int have_uc = 0, have_wt = 0, have_wb = 0;
    uint32_t first = T_NONE;
    int first_idx = -1;

    *which = -1;
    *enabled = (def & (1ULL << 11)) != 0;
    if (!*enabled) return T_UC;            /* MTRRs off: everything is UC */

    for (i = 0; i < vcnt; i++) {
        uint64_t base = rdmsr(MSR_MTRR_PHYSBASE0 + 2U * i);
        uint64_t mask = rdmsr(MSR_MTRR_PHYSBASE0 + 2U * i + 1U);
        uint32_t t = (uint32_t)(base & 0xFFU);
        uint64_t m;

        if (!(mask & (1ULL << 11))) continue;          /* range not valid */
        m = mask & ~0xFFFULL;
        if ((addr & m) != (base & ~0xFFFULL & m)) continue;

        if (t == T_UC) have_uc = 1;
        if (t == T_WT) have_wt = 1;
        if (t == T_WB) have_wb = 1;
        if (first == T_NONE) { first = t; first_idx = (int)i; }
    }

    if (first == T_NONE) return (uint32_t)(def & 0xFFU);   /* default type */

    *which = first_idx;
    if (have_uc) return T_UC;
    if (have_wt && have_wb) return T_WT;
    return first;
}

const char *memtype_report(uint64_t addr) {
    uint32_t a, b, c, d;
    uint64_t entry = 0;
    int level = 0;
    uint32_t pat_idx = 0;
    uint32_t pat_type = T_NONE;
    uint32_t mt = T_NONE;
    uint32_t eff;
    int mtrr_which = -1, mtrr_on = 0;
    int has_mtrr, has_pat;

    g_len = 0;
    g_buf[0] = '\0';

    cpuid(1, &a, &b, &c, &d);
    has_mtrr = (d >> 12) & 1U;
    has_pat  = (d >> 16) & 1U;

    put_str("Address            : "); put_hex(addr); put_str("\n");

    if (read_cr4() & (1ULL << 12)) {
        put_str("5-level paging is active: not supported by this tool\n");
        return g_buf;
    }

    if (!page_walk(addr, &entry, &level)) {
        put_str("Page mapping       : NOT MAPPED\n");
        return g_buf;
    }

    {
        uint32_t pwt = (uint32_t)((entry >> 3) & 1U);
        uint32_t pcd = (uint32_t)((entry >> 4) & 1U);
        uint32_t pat = (uint32_t)((level == 1) ? ((entry >> 7) & 1U) : ((entry >> 12) & 1U));
        uint64_t pat_msr;

        pat_idx = (pat << 2) | (pcd << 1) | pwt;
        if (has_pat) {
            pat_msr = rdmsr(MSR_PAT);
        } else {
            pat_msr = 0x0007040600070406ULL;       /* architectural default */
        }
        pat_type = (uint32_t)((pat_msr >> (8U * pat_idx)) & 0xFFU);

        put_str("Page mapping       : ");
        put_str(level == 1 ? "4 KiB" : (level == 2 ? "2 MiB" : "1 GiB"));
        put_str(" page, PAT index "); put_dec(pat_idx);
        put_str(" (PWT="); put_dec(pwt);
        put_str(" PCD="); put_dec(pcd);
        put_str(" PAT="); put_dec(pat);
        put_str(")\n");
    }
    put_str("PAT type           : "); put_str(type_name(pat_type)); put_str("\n");

    put_str("MTRR type          : ");
    if (has_mtrr) {
        mt = mtrr_type(addr, &mtrr_which, &mtrr_on);
        put_str(type_name(mt));
        if (!mtrr_on) {
            put_str(" (MTRRs disabled)");
        } else if (mtrr_which >= 0) {
            put_str(" (variable MTRR "); put_dec((uint64_t)mtrr_which); put_str(")");
        } else {
            put_str(" (default type)");
        }
    } else {
        put_str("n/a");
    }
    put_str("\n");

    /* Estimate of the combined type (Intel SDM vol. 3, "effective memory
     * type" table). The PAT and MTRR lines above are the facts; the real
     * proof is the measured speed. A PAT entry of WC applies even where the
     * MTRRs say UC: this is how device memory is normally made write-combining. */
    if (pat_type == T_UC) {
        eff = T_UC;
    } else if (pat_type == T_WC) {
        eff = T_WC;
    } else if (pat_type == T_UCM) {
        eff = (mt == T_WC) ? T_WC : T_UC;
    } else if (pat_type == T_WB && mt != T_NONE) {
        eff = mt;
    } else if ((pat_type == T_WT || pat_type == T_WP) && mt == T_UC) {
        eff = T_UC;
    } else {
        eff = pat_type;
    }
    put_str("Effective (estim.) : "); put_str(type_name(eff)); put_str("\n");
    return g_buf;
}


/* ========================================================================
 * Write-combining for the framebuffer
 *
 * Uncached (UC) memory turns every store into its own bus transaction
 * (~65 ns each): ~120 MB/s. Write-combining (WC) merges stores into 64-byte
 * bursts: several GB/s. The firmware leaves the framebuffer UC on many PCs.
 *
 * Method: PAT entry 4 (selected by the PAT bit of a page-table entry, which
 * firmware page tables do not use) is programmed as WC, then the entries
 * mapping the framebuffer get the PAT bit and PCD=PWT=0. Everything is
 * saved so that it can be undone.
 * ===================================================================== */

#define WC_MAX_ENTRIES 4096U
#define PTE_PWT   (1ULL << 3)
#define PTE_PCD   (1ULL << 4)
#define PAT_ENTRY4_SHIFT 32U

static uint64_t *g_wc_ptr[WC_MAX_ENTRIES];
static uint64_t  g_wc_old[WC_MAX_ENTRIES];
static uint64_t  g_wc_va[WC_MAX_ENTRIES];
static uint8_t   g_wc_level[WC_MAX_ENTRIES];
static uint32_t  g_wc_n = 0;
static uint64_t  g_wc_pat_old = 0;
static int       g_wc_on = 0;

static void tlb_flush_all(void) {
    uint32_t i;
    uint64_t cr3 = read_cr3();
    __asm__ volatile("mov %0, %%cr3" : : "r"(cr3) : "memory");
    for (i = 0; i < g_wc_n; i++) invlpg(g_wc_va[i]);
}

const char *memtype_set_wc(uint64_t base, uint64_t size, int enable) {
    uint32_t a, b, c, d;
    uint64_t va, end, flags;
    uint32_t i;
    int has_mtrr;

    if (!enable) {
        if (!g_wc_on) return "Write-combining is not active";
        flags = irq_save();
        wbinvd();
        for (i = 0; i < g_wc_n; i++) *g_wc_ptr[i] = g_wc_old[i];
        tlb_flush_all();
        wrmsr(MSR_PAT, g_wc_pat_old);
        wbinvd();
        mfence();
        irq_restore(flags);
        g_wc_on = 0;
        g_wc_n = 0;
        return "OK: framebuffer back to its original mapping";
    }

    if (g_wc_on) return "Write-combining is already active";
    if (size == 0) return "Refused: no framebuffer";

    cpuid(1, &a, &b, &c, &d);
    if (!((d >> 16) & 1U)) return "Refused: this CPU has no PAT";
    has_mtrr = (int)((d >> 12) & 1U);
    if (read_cr4() & (1ULL << 12)) return "Refused: 5-level paging";

    /* 1) Collect and check every page-table entry before changing anything */
    g_wc_n = 0;
    end = base + size;
    va = base & ~0xFFFULL;
    while (va < end) {
        int level = 0, rw = 0;
        uint64_t *ep = page_walk_ptr(va, &level, &rw);
        uint64_t span, start;

        if (!ep) { g_wc_n = 0; return "Refused: framebuffer not mapped"; }
        if (level == 3) { g_wc_n = 0; return "Refused: framebuffer inside a 1 GiB page"; }
        if (!rw || !entry_writable(ep)) { g_wc_n = 0; return "Refused: page tables are read-only"; }

        span  = (level == 2) ? (2ULL << 20) : 4096ULL;
        start = va & ~(span - 1U);

        /* The entry covers [start, start+span): it must not also cover RAM */
        if (has_mtrr) {
            int w1, e1;
            if (mtrr_type(start, &w1, &e1) == T_WB || mtrr_type(start + span - 1U, &w1, &e1) == T_WB) {
                g_wc_n = 0;
                return "Refused: mapping shares its page with normal memory";
            }
        }

        if (g_wc_n == WC_MAX_ENTRIES) { g_wc_n = 0; return "Refused: too many pages"; }
        g_wc_ptr[g_wc_n] = ep;
        g_wc_old[g_wc_n] = *ep;
        g_wc_va[g_wc_n]  = start;
        g_wc_level[g_wc_n] = (uint8_t)level;
        g_wc_n++;
        va = start + span;
    }

    /* 2) Apply: caches flushed, PAT entry 4 = WC, then the entries */
    flags = irq_save();
    wbinvd();
    g_wc_pat_old = rdmsr(MSR_PAT);
    wrmsr(MSR_PAT, (g_wc_pat_old & ~(0xFFULL << PAT_ENTRY4_SHIFT)) | ((uint64_t)T_WC << PAT_ENTRY4_SHIFT));

    for (i = 0; i < g_wc_n; i++) {
        uint64_t e = g_wc_old[i];
        /* The PAT bit is bit 7 in a 4 KiB entry and bit 12 in a 2 MiB entry
         * (where bit 7 is "page size" and must stay set). */
        uint64_t pat_bit = (g_wc_level[i] == 2) ? (1ULL << 12) : (1ULL << 7);

        e &= ~(PTE_PWT | PTE_PCD);
        e |= pat_bit;
        *g_wc_ptr[i] = e;
    }
    tlb_flush_all();
    wbinvd();
    mfence();
    irq_restore(flags);

    /* 3) Verify, undo everything if the CPU did not take it */
    if (((rdmsr(MSR_PAT) >> PAT_ENTRY4_SHIFT) & 0xFFU) != T_WC) {
        flags = irq_save();
        for (i = 0; i < g_wc_n; i++) *g_wc_ptr[i] = g_wc_old[i];
        tlb_flush_all();
        wrmsr(MSR_PAT, g_wc_pat_old);
        wbinvd();
        irq_restore(flags);
        g_wc_n = 0;
        return "Failed: PAT write not accepted, nothing changed";
    }

    g_wc_on = 1;
    g_len = 0; g_buf[0] = '\0';
    put_str("OK: "); put_dec(g_wc_n); put_str(" page entries now write-combining");
    return g_buf;
}
