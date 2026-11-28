/*
 * sdio.c - SD bus plumbing + firmware download for GoyaWifi.
 *
 * Direct structural port of the relevant parts of Linux's
 * drivers/net/wireless/marvell/mwifiex/sdio.c, specifically:
 *   - mwifiex_sdio_probe()          -> GoyaSdioOpen()
 *   - mwifiex_prog_fw_w_helper()    -> GoyaSdioDownloadFirmware()
 *   - mwifiex_init_shutdown_fw()    -> GoyaSdioShutdownFirmware()
 *
 * Register offsets and timing come from sd8777.h, themselves taken from
 * mwifiex's reg_sd87xx table (SD8777 reuses the generic SD87xx register
 * map, confirmed by the upstream "add support for the SD8777 chipset"
 * patch we found).
 *
 * STATUS: skeleton / not yet compiled. The three bus-access primitives at
 * the bottom (GoyaSdioReadByte/WriteByte/WriteBlock) are the only part
 * that needs real WDK SD-bus-interface calls; everything above them
 * should not need to change once those three are correct.
 */

#include <ndis.h>
#include "sdio.h"

NDIS_STATUS
GoyaSdioOpen(
    _In_  NDIS_HANDLE          NdisMiniportHandle,
    _Out_ PGOYA_SDIO_CONTEXT   SdioContext
    )
{
    RtlZeroMemory(SdioContext, sizeof(*SdioContext));
    SdioContext->NdisMiniportHandle = NdisMiniportHandle;

    // TODO: NdisMQueryAdapterInstanceName / IRP_MN_QUERY_INTERFACE for
    // GUID_BUS_INTERFACE_SD to obtain SdBus.*, then confirm this function
    // enumerated as VEN_02DF&DEV_9131 (sd8777.h) before continuing -
    // mirrors mwifiex_sdio_probe()'s
    //   pr_debug("info: vendor=0x%4.04X device=0x%4.04X", func->vendor, func->device);
    // sanity check.

    // Enable the SDIO function and set a block size of
    // SD8777_FW_DNLD_BLOCK_SIZE, matching sdio_set_block_size() in Linux.
    // TODO: SdBus block-size negotiation call here.

    SdioContext->CardReady = TRUE;
    return NDIS_STATUS_SUCCESS;
}

VOID
GoyaSdioClose(
    _Inout_ PGOYA_SDIO_CONTEXT SdioContext
    )
{
    SdioContext->CardReady = FALSE;
    // TODO: release the SD bus interface reference obtained in GoyaSdioOpen.
}

static NDIS_STATUS
GoyaSdioWaitCardReady(
    _In_ PGOYA_SDIO_CONTEXT Ctx
    )
{
    UCHAR status = 0;
    ULONG tries;

    // mwifiex polls up to ~1000 times with a short sleep; mirror that
    // rather than inventing a different timeout.
    for (tries = 0; tries < 1000; tries++)
    {
        NDIS_STATUS s = GoyaSdioReadByte(Ctx, SD87XX_HOST_INT_STATUS_REG, &status);
        if (s != NDIS_STATUS_SUCCESS) return s;

        if (status & SD87XX_DN_LD_CARD_RDY)
        {
            // Acknowledge, like mwifiex's write-to-clear on this register.
            GoyaSdioWriteByte(Ctx, SD87XX_HOST_INT_STATUS_REG, status & SD87XX_DN_LD_CARD_RDY);
            return NDIS_STATUS_SUCCESS;
        }
        NdisMSleep(1000); // 1ms, matches mwifiex's usleep_range(1000, 2000)
    }
    return NDIS_STATUS_FAILURE; // card never signalled ready - check wiring/HAL timer before blaming this code
}

NDIS_STATUS
GoyaSdioDownloadFirmware(
    _Inout_ PGOYA_SDIO_CONTEXT SdioContext,
    _In_    PCWSTR              FirmwareFileName
    )
{
    NDIS_STATUS status;
    PUCHAR fwData = NULL;
    ULONG fwSize = 0;
    ULONG offset = 0;

    UNREFERENCED_PARAMETER(FirmwareFileName);

    // TODO: load sd8777_uapsta.bin. On Windows a kernel-mode driver cannot
    // just fopen() a file - use ZwOpenFile/ZwReadFile against the path the
    // INF copied it to (%SystemRoot%\System32\drivers\sd8777_uapsta.bin,
    // per goyawifi.inf), or better, switch to the WDK's documented
    // firmware-loading helper if one is available in this WDK version.
    // Leaving fwData == NULL deliberately so this fails loudly instead of
    // pretending to succeed.
    if (fwData == NULL)
    {
        return NDIS_STATUS_FILE_NOT_FOUND;
    }

    while (offset < fwSize)
    {
        ULONG chunk = fwSize - offset;
        if (chunk > SD8777_FW_DNLD_BLOCK_SIZE)
        {
            chunk = SD8777_FW_DNLD_BLOCK_SIZE;
        }

        status = GoyaSdioWaitCardReady(SdioContext);
        if (status != NDIS_STATUS_SUCCESS)
        {
            return status;
        }

        // mwifiex writes the chunk size into the two "base address"
        // registers before the data block itself - replicate that framing,
        // not just the raw bytes.
        GoyaSdioWriteByte(SdioContext, SD87XX_HOST_IO_PORT_0_REG, (UCHAR)(chunk & 0xFF));
        GoyaSdioWriteByte(SdioContext, SD87XX_HOST_IO_PORT_1_REG, (UCHAR)((chunk >> 8) & 0xFF));

        status = GoyaSdioWriteBlock(SdioContext, SD87XX_HOST_IO_PORT_0_REG,
                                     fwData + offset, chunk);
        if (status != NDIS_STATUS_SUCCESS)
        {
            return status;
        }

        offset += chunk;
    }

    // mwifiex then polls SD87XX_CARD_TO_HOST_EVENT_REG for the firmware's
    // "ready" signature before declaring success - do the same rather
    // than assuming the last block write means the chip is up.
    // TODO: poll SD87XX_CARD_TO_HOST_EVENT_REG here.

    return NDIS_STATUS_SUCCESS;
}

VOID
GoyaSdioShutdownFirmware(
    _Inout_ PGOYA_SDIO_CONTEXT SdioContext
    )
{
    // mwifiex_init_shutdown_fw(MWIFIEX_FUNC_SHUTDOWN) sends a HostCmd_
    // shutdown command through the (not yet written) command ring rather
    // than touching SDIO registers directly - stub until that ring exists.
    UNREFERENCED_PARAMETER(SdioContext);
}

// --- Bus primitives: replace bodies with real SdBus calls -----------------

NDIS_STATUS
GoyaSdioReadByte(PGOYA_SDIO_CONTEXT Ctx, ULONG Register, PUCHAR Value)
{
    UNREFERENCED_PARAMETER(Ctx);
    UNREFERENCED_PARAMETER(Register);
    *Value = 0;
    // TODO: CMD52 read via the SD bus interface obtained in GoyaSdioOpen.
    return NDIS_STATUS_NOT_SUPPORTED;
}

NDIS_STATUS
GoyaSdioWriteByte(PGOYA_SDIO_CONTEXT Ctx, ULONG Register, UCHAR Value)
{
    UNREFERENCED_PARAMETER(Ctx);
    UNREFERENCED_PARAMETER(Register);
    UNREFERENCED_PARAMETER(Value);
    // TODO: CMD52 write.
    return NDIS_STATUS_NOT_SUPPORTED;
}

NDIS_STATUS
GoyaSdioWriteBlock(PGOYA_SDIO_CONTEXT Ctx, ULONG Register, PUCHAR Buffer, ULONG Length)
{
    UNREFERENCED_PARAMETER(Ctx);
    UNREFERENCED_PARAMETER(Register);
    UNREFERENCED_PARAMETER(Buffer);
    UNREFERENCED_PARAMETER(Length);
    // TODO: CMD53 block write.
    return NDIS_STATUS_NOT_SUPPORTED;
}
