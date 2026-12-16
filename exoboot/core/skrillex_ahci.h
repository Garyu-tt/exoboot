/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_SKRILLEX_AHCI_H
#define EXO_SKRILLEX_AHCI_H

#include "skrillex/machine.h"
#include "ahci_dual_device.h"

/* Standalone CF8/CFC owner for a machine with one PCI function. Do not
 * install alongside a second PCI configuration dispatcher. */
static inline SkrMachineStatus exo_skr_ahci_port_io(
    void *context, uint16_t port, unsigned width, unsigned write, uint32_t *value)
{
    struct exo_ahci_dual_device *device = context;
    if (port != 0xcf8 && (port < 0xcfc || port > 0xcff))
        return SKR_MACHINE_UNMAPPED;
    if (!value || (width != 1 && width != 2 && width != 4) || write > 1)
        return SKR_MACHINE_INVALID_ARGUMENT;
    return exo_dual_device_io(device, port, width, (int)write, value) ?
        SKR_MACHINE_DEVICE_FAULT : SKR_MACHINE_OK;
}

/* Bind an initialized controller while all guest execution is stopped.
 * DMA can cover a subset of CPU RAM. Each allowed region must point to
 * exactly the same backing bytes with at least the requested permissions.
 * No MMIO mapping is published on failure. The caller owns the immutable
 * maps, stable device address, media and disjoint bounce buffer until the
 * CPU stops and the mapping table is discarded. */
static inline SkrMachineStatus exo_skr_ahci_map(
    SkrMachine *machine, struct exo_ahci_dual_device *device)
{
    if (!machine || !device || !device->active)
        return SKR_MACHINE_INVALID_ARGUMENT;
    const struct exo_gmem *memory = device->hba.disk.mem;
    if (!exo_gmem_valid(memory) || memory != device->hba.optical.mem)
        return SKR_MACHINE_INVALID_ARGUMENT;
    for (size_t i = 0; i < memory->count; ++i) {
        const struct exo_gmem_region *region = &memory->regions[i];
        const uint8_t *bytes;
        unsigned permissions = 0;
        if (region->permissions & EXO_GMEM_READ)
            permissions |= SKR_MACHINE_READ;
        if (region->permissions & EXO_GMEM_WRITE)
            permissions |= SKR_MACHINE_WRITE;
        SkrMachineStatus status = skr_machine_ram_span(
            machine, region->base, region->size, permissions, &bytes);
        if (status != SKR_MACHINE_OK)
            return status;
        if (bytes != region->ram)
            return SKR_MACHINE_INVALID_ARGUMENT;
    }
    return skr_machine_map_mmio(machine, device->aperture, EXO_PCI_BAR5_SIZE,
        SKR_MACHINE_READ | SKR_MACHINE_WRITE, device,
        exo_dual_device_read, exo_dual_device_write);
}

#endif
