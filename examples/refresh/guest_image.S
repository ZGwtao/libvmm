/*
 * Copyright 2026, UNSW
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

.section .rodata.guest_image, "a"
.global guest_image
.global guest_image_end

guest_image:
    .incbin GUEST_IMAGE_PATH
guest_image_end:
