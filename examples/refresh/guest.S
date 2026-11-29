/*
 * Copyright 2026, UNSW
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#define REFRESH_SMC_ID 0xc2000001
#define REFRESH_MAGIC  0x52454652

.section .text.boot, "ax"
.global _start
.type _start, %function
_start:
    ldr x0, =REFRESH_SMC_ID
    ldr x1, =REFRESH_MAGIC
    smc #0

1:
    wfe
    b 1b

.size _start, . - _start
