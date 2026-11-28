#pragma once

#include <stdint.h>

/* Small helpers shared by the mod's hooks.
 *
 * A call or jmp rel32 in the exe reaches only +-2 GB, and this DLL may load
 * further away. So each hook points the game's code at a page allocated near
 * the exe, which holds absolute jumps on to the DLL. */

/* A fresh read-write-execute page within rel32 reach of target, or NULL. */
uint8_t *hook_alloc_near(uint8_t *target);

/* Writes "jmp [rip+0]; dq dest" (14 bytes) at at. */
void hook_write_jmp_abs(uint8_t *at, const void *dest);

/* The target of the call or jmp rel32 instruction at insn (opcode E8/E9). */
uint8_t *hook_rel32_target(uint8_t *insn);

/* The address a RIP-relative operand points at: disp32 at insn + disp_at,
 * instruction length len. */
uint8_t *hook_rip_target(uint8_t *insn, int disp_at, int len);

/* Writes bytes into the exe's code, unprotecting it for the write. Returns 0
 * on failure (GetLastError tells why). */
int hook_patch(uint8_t *at, const void *bytes, int n);

/* Hooks a function's entry: a jmp rel32 at entry to a page near the exe,
 * which jumps on to hook. The page also holds the gateway: the first stolen
 * bytes of the function (whole instructions, with no RIP-relative operand),
 * then a jump back after them. Returns the gateway, which calls the original
 * function, or NULL with *why set. */
void *hook_entry(uint8_t *entry, int stolen, const void *hook, const char **why);

/* The exe's import table slot for dll!func (by name, case-insensitive DLL),
 * or NULL. */
void **hook_import_slot(uint8_t *base, const char *dll, const char *func);

/* Points an import slot at value; *old gets what was there. Returns 0 on
 * failure. */
int hook_write_slot(void **slot, void *value, void **old);
