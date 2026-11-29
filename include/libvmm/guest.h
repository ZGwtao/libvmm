/*
 * Copyright 2023, UNSW
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */
#pragma once

#pragma once

#include <microkit.h>
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <libvmm/guest_ram.h>

#define GUEST_BOOT_VCPU_ID 0UL

/*
 * This define controls the maximum possible amount of vCPUs libvmm
 * can manage. The number of vCPUs actually managed is configured at
 * run-time via the API.
 */
#ifndef GUEST_MAX_NUM_VCPUS
#define GUEST_MAX_NUM_VCPUS 4UL
#endif

struct guest_pci_init {
    uint64_t ecam_gpa;
    uint64_t ecam_size;
    uint64_t mmio_aperature_gpa;
    uint64_t mmio_aperature_size;
};

#if defined(CONFIG_ARCH_X86_64)
typedef struct guest {
    uint64_t tsc_hz;

    size_t guest_ram_regions_len;
    struct guest_ram_region guest_ram_regions[GUEST_MAX_RAM_REGIONS];
} guest_t;

typedef struct arch_guest_init {
    /* Is Boot Strap Processor? */
    bool bsp;
    /* Channel to a timer driver to measure the host CPU's TSC frequency
     * if it cannot be inferred from CPUID. */
    microkit_channel timer_ch;

    /* HVA to the "virtual APIC" page for Intel APICv operation. */
    uintptr_t apicv_hva;

    size_t num_guest_ram_regions;
    struct guest_ram_region guest_ram_regions[GUEST_MAX_RAM_REGIONS];

    struct guest_pci_init pci_init;
} arch_guest_init_t;
#elif defined(CONFIG_ARCH_ARM)
typedef struct guest {
    size_t num_vcpus;
    bool vcpu_on_state[GUEST_MAX_NUM_VCPUS];

    size_t guest_ram_regions_len;
    struct guest_ram_region guest_ram_regions[GUEST_MAX_RAM_REGIONS];
} guest_t;

typedef struct arch_guest_init {
    size_t num_vcpus;

    size_t num_guest_ram_regions;
    struct guest_ram_region guest_ram_regions[GUEST_MAX_RAM_REGIONS];

    struct guest_pci_init pci_init;
} arch_guest_init_t;

/* libvmm resets architectural and interrupt-controller state itself. This
 * callback lets the VMM return application-specific devices to boot state. */
typedef bool (*guest_refresh_devices_fn_t)(void *cookie);
typedef void (*guest_refresh_ram_sync_fn_t)(uintptr_t start, uintptr_t end);
typedef void (*guest_refresh_before_start_fn_t)(void *cookie);

typedef struct guest_refresh {
    /* Destination RAM mapping in the VMM and its immutable source snapshot. */
    uintptr_t ram_vaddr;
    const void *ram_snapshot;
    size_t ram_size;

    /* Initial program counter and x0 value for the boot vCPU. */
    uintptr_t entry;
    uintptr_t boot_arg;

    /* Optional platform-specific synchronisation after restoring RAM. The
     * default performs full cache maintenance for physical hardware. */
    guest_refresh_ram_sync_fn_t sync_ram;

    /* Optional reset for device state owned by the VMM application. */
    guest_refresh_devices_fn_t reset_devices;
    void *device_cookie;

    /* Optional notification after all refresh work is complete and directly
     * before the boot vCPU is restarted. */
    guest_refresh_before_start_fn_t before_start;
    void *start_cookie;
} guest_refresh_t;
#endif

/* Initialise the architecture specific subsystems of the VMM library such as the
 * interrupt controller(s), etc. Note that the VCPU architectural state itself won't be
 * initialised, as that is handled by `guest_start`. */
bool guest_init(arch_guest_init_t init_args);

#if defined(CONFIG_ARCH_AARCH64)
bool guest_start(uintptr_t kernel_pc, uintptr_t dtb, uintptr_t initrd);
void guest_stop();
/*
 * Synchronously return a quiescent single-vCPU guest to a known snapshot.
 * The caller must first stop sources that can inject new virtual interrupts;
 * refresh fails if an IRQ is still resident in a hardware list register.
 */
bool guest_refresh(const guest_refresh_t *refresh);

/*
 * Refresh a vCPU that is already unable to execute, for example because it
 * is blocked waiting for a VCPU-fault reply. Unlike guest_refresh(), this
 * function does not suspend the vCPU before restoring its state.
 */
bool guest_refresh_quiesced(const guest_refresh_t *refresh);

#elif defined(CONFIG_ARCH_X86_64)
bool guest_paging_on(void);
bool guest_in_64_bits(void);

/* Starts the guest in 64-bit mode with paging on. */
bool guest_start_long_mode(uint64_t kernel_rip, uint64_t cr3, uint64_t gdt_gpa, uint64_t gdt_limit,
                           seL4_VCPUContext *initial_regs);

/* Starts the guest in architecturally reset state, i.e. real mode, paging + caching off, IP = 0xFFF0. */
bool guest_start_reset_state(void);
#else
#error "Unsupported guest architecture"
#endif
