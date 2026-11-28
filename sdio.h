/*
 * sdio.h - SD bus plumbing for GoyaWifi (Marvell SD8777).
 *
 * This is the Windows-side equivalent of mwifiex's sdio.c probe/firmware-
 * download path. On Windows, an SDIO function driver talks to its parent
 * SD bus (the Pxa988SdhciDxe-backed SDH1 controller we found in the DSDT,
 * MRVL0007) through the SD Bus Driver Interface: you query for
 * GUID_BUS_INTERFACE_SD (or the WDK's SDBUS_INTERFACE on WDK 8.x) from the
 * PDO, then submit SDBUS_REQUEST / SDBUS_REQUEST_PACKET structures for
 * CMD52 (byte I/O) and CMD53 (block I/O) transfers.
 *
 * NOT YET VERIFIED against the real headers (sdbus.h / sdport.h) - do that
 * first thing once WDK 8.x is installed, the struct/field names here are
 * written from memory of that era's SD miniport sample drivers and WILL
 * need correcting.
 */

#pragma once

#include "sd8777.h"

typedef struct _GOYA_SDIO_CONTEXT
{
    NDIS_HANDLE          NdisMiniportHandle;
    PVOID                 SdBusInterfaceContext;  // from QUERY_INTERFACE
    // SDBUS_INTERFACE   SdBus;                   // TODO: real interface struct
    UCHAR                 FunctionNumber;          // SDIO function # this WLAN device is on
    BOOLEAN               CardReady;
} GOYA_SDIO_CONTEXT, *PGOYA_SDIO_CONTEXT;

NDIS_STATUS
GoyaSdioOpen(
    _In_  NDIS_HANDLE          NdisMiniportHandle,
    _Out_ PGOYA_SDIO_CONTEXT   SdioContext
    );

VOID
GoyaSdioClose(
    _Inout_ PGOYA_SDIO_CONTEXT SdioContext
    );

// Pushes FirmwareFileName (expected next to the .sys, see goyawifi.inf
// CopyFiles section) into the chip in SD8777_FW_DNLD_BLOCK_SIZE chunks,
// polling SD87XX_HOST_INT_STATUS_REG for SD87XX_DN_LD_CARD_RDY between
// blocks - this is the direct port target of mwifiex's
// mwifiex_prog_fw_w_helper() for the "no helper" SD87xx path.
NDIS_STATUS
GoyaSdioDownloadFirmware(
    _Inout_ PGOYA_SDIO_CONTEXT SdioContext,
    _In_    PCWSTR              FirmwareFileName
    );

VOID
GoyaSdioShutdownFirmware(
    _Inout_ PGOYA_SDIO_CONTEXT SdioContext
    );

// Raw CMD52/CMD53 helpers - everything else in the driver should go
// through these rather than touching the bus interface directly.
NDIS_STATUS GoyaSdioReadByte(PGOYA_SDIO_CONTEXT Ctx, ULONG Register, PUCHAR Value);
NDIS_STATUS GoyaSdioWriteByte(PGOYA_SDIO_CONTEXT Ctx, ULONG Register, UCHAR Value);
NDIS_STATUS GoyaSdioWriteBlock(PGOYA_SDIO_CONTEXT Ctx, ULONG Register, PUCHAR Buffer, ULONG Length);
