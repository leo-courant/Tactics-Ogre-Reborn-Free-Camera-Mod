#pragma once

#include <stddef.h>
#include <stdint.h>

/* Finding the game's code in memory (ADR 0001: by byte pattern, never by fixed
 * address). Patterns are hex bytes separated by spaces, "??" for a wildcard byte,
 * e.g. "48 8B 05 ?? ?? ?? ?? 48 33 C4". */

typedef struct {
    uint8_t *start; /* the exe's code section (.text) in memory */
    size_t size;
} code_range;

/* The .text section of a loaded module, or {0} if it has none. */
code_range code_section(void *module);

/* Number of matches of pattern in range; *first gets the first match (or NULL).
 * Returns -1 if the pattern is malformed. */
int scan(code_range range, const char *pattern, uint8_t **first);
