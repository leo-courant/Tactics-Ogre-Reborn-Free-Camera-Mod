#pragma once

#include <stdint.h>

#include "scan.h"

/* Finds the cursor move and the facing choice by pattern and hooks them so
 * the cursor directions follow the turned screen (cursor.c). Call once, after
 * decryption. */
void cursor_install(uint8_t *exe_base, code_range text);
