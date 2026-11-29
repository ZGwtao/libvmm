/*
 * Copyright 2026, UNSW
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <microkit.h>

#include <libvmm/libvmm.h>

#define REFRESH_SMC_FUNCTION 1
#define REFRESH_MAGIC        0x52454652

extern char guest_image[];
extern char guest_image_end[];

uintptr_t guest_ram_vaddr;
uintptr_t guest_snapshot_vaddr;

static size_t boot_count;
static size_t device_reset_count;

static guest_refresh_t refresh = {
    .ram_size = GUEST_RAM_SIZE,
    .entry = GUEST_ENTRY,
};

static bool reset_devices(void *cookie)
{
    size_t *reset_count = cookie;

    (*reset_count)++;
    return true;
}

static bool refresh_smc(size_t vcpu_id, seL4_UserContext *regs, size_t fn_number)
{
    if (fn_number != REFRESH_SMC_FUNCTION || smc_get_arg(regs, 1) != REFRESH_MAGIC) {
        LOG_VMM_ERR("unexpected refresh SMC\n");
        return false;
    }

    boot_count++;

    if (boot_count == REFRESH_COUNT) {
        LOG_VMM("guest completed %zu boots and %zu refreshes\n",
                boot_count,
                device_reset_count);
        LOG_VMM("REFRESH_EXAMPLE|PASS\n");

        smc_set_return_value(regs, 0);
        return fault_advance_vcpu(vcpu_id, regs, SEL4_USER_CONTEXT_SIZE);
    }

    return guest_refresh_quiesced(&refresh);
}

static bool prepare_snapshot(void)
{
    size_t image_size = guest_image_end - guest_image;

    if (image_size == 0 || image_size > GUEST_RAM_SIZE) {
        LOG_VMM_ERR("guest image does not fit in RAM\n");
        return false;
    }

    memset((void *)guest_snapshot_vaddr, 0, GUEST_RAM_SIZE);
    memcpy((void *)guest_snapshot_vaddr, guest_image, image_size);

    refresh.ram_vaddr = guest_ram_vaddr;
    refresh.ram_snapshot = (const void *)guest_snapshot_vaddr;
    refresh.reset_devices = reset_devices;
    refresh.device_cookie = &device_reset_count;

    return true;
}

void init(void)
{
    arch_guest_init_t guest_config = {
        .num_vcpus = 1,
        .num_guest_ram_regions = 1,
        .guest_ram_regions = {
            {
                .gpa_start = GUEST_ENTRY,
                .size = GUEST_RAM_SIZE,
                .vmm_vaddr = (void *)guest_ram_vaddr,
            },
        },
    };

    if (!prepare_snapshot()) {
        return;
    }

    if (!guest_init(guest_config)) {
        LOG_VMM_ERR("failed to initialise guest\n");
        return;
    }

    if (!smc_register_sip_handler(refresh_smc)) {
        LOG_VMM_ERR("failed to register refresh SMC handler\n");
        return;
    }

    if (!guest_refresh(&refresh)) {
        LOG_VMM_ERR("failed to start guest snapshot\n");
    }
}

void notified(microkit_channel ch)
{
    LOG_VMM_ERR("unexpected notification on channel %u\n", ch);
}

seL4_Bool fault(microkit_child child,
                microkit_msginfo msginfo,
                microkit_msginfo *reply_msginfo)
{
    if (!fault_handle(child, msginfo)) {
        return seL4_False;
    }

    *reply_msginfo = microkit_msginfo_new(0, 0);
    return seL4_True;
}
