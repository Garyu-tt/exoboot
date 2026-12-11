/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEAPI_PCIE_H
#define EXO_MEAPI_PCIE_H
#include <stdint.h>
#include <stddef.h>

/* Offline qualification of an immutable PCI configuration snapshot.
 * The adapter supplies only captured bytes, never MMIO pointers.
 * This module does not read/write configuration space or enable DMA. */
#define MP_CFG_SIZE 256u
#define MP_CAP_PCIE 0x10u
#define MP_CAP_MSI 0x05u
#define MP_CAP_MSIX 0x11u
enum mp_result { MP_OK, MP_BAD_INPUT, MP_ABSENT, MP_NOT_NETWORK,
    MP_MALFORMED, MP_NOT_PCIE, MP_DMA_ACTIVE };
struct mp_endpoint {
    uint16_t vendor,device,subvendor,subdevice;
    uint8_t revision,subclass,pcie_cap,msi_cap,msix_cap;
};
enum mp_result mp_inspect(const uint8_t *cfg,size_t size,struct mp_endpoint *out);
#endif
