#ifndef MEMTYPE_H
#define MEMTYPE_H

#include <stdint.h>

/* Describes how the CPU currently maps the physical/identity-mapped address
 * 'addr' (page tables + PAT + MTRR) and returns a multi-line report in a
 * static buffer. Meant for diagnostics: it only reads CPU state. */
const char *memtype_report(uint64_t addr);

/* Maps [base, base+size) write-combining (enable=1) or restores the original
 * mapping (enable=0). Changes nothing unless every safety check passes.
 * Returns a short status line starting with "OK" on success, or with
 * "Refused" / "Failed" otherwise. */
const char *memtype_set_wc(uint64_t base, uint64_t size, int enable);

#endif
