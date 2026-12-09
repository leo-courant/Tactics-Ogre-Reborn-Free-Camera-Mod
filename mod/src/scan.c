#include <string.h>
#include <windows.h>

#include "scan.h"

code_range code_section(void *module)
{
    code_range r = {0};
    uint8_t *base = module;
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nt);
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; i++, s++) {
        if (memcmp(s->Name, ".text", 6) == 0) {
            r.start = base + s->VirtualAddress;
            r.size = s->Misc.VirtualSize;
            break;
        }
    }
    return r;
}

static int hex_digit(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

/* Parses pattern into bytes/mask (mask 0 = wildcard); returns length or -1. */
static int parse(const char *p, uint8_t *bytes, uint8_t *mask, int max)
{
    int n = 0;
    while (*p) {
        if (*p == ' ') {
            p++;
            continue;
        }
        if (n == max || !p[1])
            return -1;
        if (p[0] == '?' && p[1] == '?') {
            bytes[n] = 0;
            mask[n] = 0;
        } else {
            int hi = hex_digit(p[0]), lo = hex_digit(p[1]);
            if (hi < 0 || lo < 0)
                return -1;
            bytes[n] = (uint8_t)(hi << 4 | lo);
            mask[n] = 1;
        }
        n++;
        p += 2;
    }
    return n > 0 && mask[0] ? n : -1; /* a leading wildcard would defeat memchr */
}

int scan(code_range range, const char *pattern, uint8_t **first)
{
    uint8_t bytes[256], mask[256];
    int n = parse(pattern, bytes, mask, sizeof bytes);
    *first = NULL;
    if (n < 0)
        return -1;
#ifdef TORFC_BREAK
    /* Test builds only (ticket 84, tools/break-builds.sh): a pattern holding
     * this text finds nothing, as after a game update that moved its code. */
    if (strstr(pattern, TORFC_BREAK))
        return 0;
#endif
    if (range.size < (size_t)n)
        return 0;
    int count = 0;
    uint8_t *p = range.start, *last = range.start + range.size - n;
    while (p <= last && (p = memchr(p, bytes[0], (size_t)(last - p) + 1))) {
        int i = 1;
        while (i < n && (!mask[i] || p[i] == bytes[i]))
            i++;
        if (i == n) {
            if (!count++)
                *first = p;
        }
        p++;
    }
    return count;
}
