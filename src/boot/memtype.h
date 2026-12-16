#ifndef MEMTYPE_H
#define MEMTYPE_H

#include <stdint.h>

/* Describes how the CPU currently maps the physical/identity-mapped address
 * 'addr' (page tables + PAT + MTRR) and returns a multi-line report in a
 * static buffer. Meant for diagnostics: it only reads CPU state. */
const char *memtype_report(uint64_t addr);

#endif
