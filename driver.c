/*
 * driver.c - NDIS 6.x miniport entry points for the GoyaWifi driver
 * (Marvell SD8777, Samsung SM-T110 "goyawifi", Windows RT 8.0 ARM32).
 *
 * STATUS: skeleton. This file is written to compile against the WDK 8.0/8.1
 * NDIS headers, but has NOT been built yet (no WDK available in this
 * session). Re-check every struct/field name against <ndis.h> once you
 * have the real headers open in Visual Studio - names below follow the
 * NDIS 6.30 miniport model used by other SDIO WLAN miniports of that era.
 *
 * Division of work vs. sdio.c:
 *   driver.c  - NDIS-facing entry points (DriverEntry, Initialize, Halt,
 *               OidRequest dispatch table)
 *   sdio.c    - SD bus plumbing + firmware download (mwifiex sdio.c port)
 */

#include <ndis.h>
#include "sd8777.h"
#include "sdio.h"

NDIS_HANDLE g_NdisMiniportDriverHandle = NULL;

// Forward declarations of the miniport handlers NDIS expects us to register
MINIPORT_INITIALIZE          GoyaMiniportInitialize;
MINIPORT_HALT                GoyaMiniportHalt;
MINIPORT_OID_REQUEST         GoyaMiniportOidRequest;
MINIPORT_RESET               GoyaMiniportReset;
MINIPORT_PAUSE               GoyaMiniportPause;
MINIPORT_RESTART             GoyaMiniportRestart;
MINIPORT_SHUTDOWN            GoyaMiniportShutdown;
MINIPORT_UNLOAD              GoyaMiniportDriverUnload;

typedef struct _GOYA_ADAPTER_CONTEXT
{
    NDIS_HANDLE          NdisAdapterHandle;
    GOYA_SDIO_CONTEXT     Sdio;          // see sdio.h - bus handle, port map, fw state
    BOOLEAN               FirmwareReady;
    // TODO: 802.11 state (association, scan cache, key material) goes here
    // once the command/event layer (sta_cmd.c / sta_event.c equivalent) exists.
} GOYA_ADAPTER_CONTEXT, *PGOYA_ADAPTER_CONTEXT;

_Use_decl_annotations_
NTSTATUS
DriverEntry(
    _In_ PDRIVER_OBJECT  DriverObject,
    _In_ PUNICODE_STRING RegistryPath
    )
{
    NDIS_MINIPORT_DRIVER_CHARACTERISTICS mc;
    NDIS_STATUS status;

    RtlZeroMemory(&mc, sizeof(mc));
    mc.Header.Type            = NDIS_OBJECT_TYPE_MINIPORT_DRIVER_CHARACTERISTICS;
    mc.Header.Size             = sizeof(mc);
    mc.Header.Revision         = NDIS_MINIPORT_DRIVER_CHARACTERISTICS_REVISION_2;

    mc.MajorNdisVersion        = 6;
    mc.MinorNdisVersion        = 30;

    mc.InitializeHandlerEx     = GoyaMiniportInitialize;
    mc.HaltHandlerEx            = GoyaMiniportHalt;
    mc.OidRequestHandler        = GoyaMiniportOidRequest;
    mc.ResetHandlerEx            = GoyaMiniportReset;
    mc.PauseHandler              = GoyaMiniportPause;
    mc.RestartHandler            = GoyaMiniportRestart;
    mc.ShutdownHandlerEx          = GoyaMiniportShutdown;
    mc.UnloadHandler               = GoyaMiniportDriverUnload;

    // TODO: SendNetBufferListsHandler / ReturnNetBufferListsHandler /
    // CancelSendHandler still need writing - that is the actual TX/RX
    // datapath and it depends on GOYA_SDIO_CONTEXT being functional first.

    status = NdisMRegisterMiniportDriver(
                 DriverObject,
                 RegistryPath,
                 NULL,
                 &mc,
                 &g_NdisMiniportDriverHandle);

    return (status == NDIS_STATUS_SUCCESS) ? STATUS_SUCCESS : STATUS_UNSUCCESSFUL;
}

NDIS_STATUS
GoyaMiniportInitialize(
    _In_ NDIS_HANDLE                       NdisMiniportHandle,
    _In_ NDIS_HANDLE                       MiniportDriverContext,
    _In_ PNDIS_MINIPORT_INIT_PARAMETERS    MiniportInitParameters
    )
{
    PGOYA_ADAPTER_CONTEXT adapter;
    NDIS_STATUS status;

    UNREFERENCED_PARAMETER(MiniportDriverContext);
    UNREFERENCED_PARAMETER(MiniportInitParameters);

    adapter = (PGOYA_ADAPTER_CONTEXT)
        ExAllocatePoolWithTag(NonPagedPoolNx, sizeof(*adapter), 'ayoG');
    if (adapter == NULL)
    {
        return NDIS_STATUS_RESOURCES;
    }
    RtlZeroMemory(adapter, sizeof(*adapter));
    adapter->NdisAdapterHandle = NdisMiniportHandle;

    NdisMSetMiniportAttributes(NdisMiniportHandle, /* ... general attrs ... */ NULL);
    // TODO: fill NDIS_MINIPORT_ADAPTER_GENERAL_ATTRIBUTES (MediaType,
    // PhysicalMediumType = NdisPhysicalMediumNative802_11, MtuSize, etc.)
    // and NDIS_MINIPORT_ADAPTER_NATIVE_802_11_ATTRIBUTES - required for
    // Windows to treat this as a WLAN adapter at all.

    // 1. Bind to the SD bus function this device enumerated on (see sdio.c)
    status = GoyaSdioOpen(NdisMiniportHandle, &adapter->Sdio);
    if (status != NDIS_STATUS_SUCCESS)
    {
        ExFreePoolWithTag(adapter, 'ayoG');
        return status;
    }

    // 2. Push sd8777_uapsta.bin into the chip (GoyaSdioDownloadFirmware,
    //    ported from mwifiex_prog_fw_w_helper / mwifiex_sdio_probe)
    status = GoyaSdioDownloadFirmware(&adapter->Sdio, SD8777_FW_NAME);
    if (status != NDIS_STATUS_SUCCESS)
    {
        GoyaSdioClose(&adapter->Sdio);
        ExFreePoolWithTag(adapter, 'ayoG');
        return status;
    }
    adapter->FirmwareReady = TRUE;

    // TODO: once firmware is running, bring up the command/event ring
    // (HostCmd_ messages per mwifiex cmdevt.c) before declaring the
    // adapter ready - without it, OID_DOT11_* requests have nothing to
    // answer them.

    return NDIS_STATUS_SUCCESS;
}

VOID
GoyaMiniportHalt(
    _In_ NDIS_HANDLE          MiniportAdapterContext,
    _In_ NDIS_HALT_ACTION     HaltAction
    )
{
    PGOYA_ADAPTER_CONTEXT adapter = (PGOYA_ADAPTER_CONTEXT)MiniportAdapterContext;
    UNREFERENCED_PARAMETER(HaltAction);

    if (adapter == NULL) return;

    if (adapter->FirmwareReady)
    {
        GoyaSdioShutdownFirmware(&adapter->Sdio);
    }
    GoyaSdioClose(&adapter->Sdio);
    ExFreePoolWithTag(adapter, 'ayoG');
}

NDIS_STATUS
GoyaMiniportOidRequest(
    _In_ NDIS_HANDLE        MiniportAdapterContext,
    _In_ PNDIS_OID_REQUEST  NdisRequest
    )
{
    UNREFERENCED_PARAMETER(MiniportAdapterContext);
    UNREFERENCED_PARAMETER(NdisRequest);

    // TODO: dispatch OID_GEN_*, OID_DOT11_* (scan, connect, disconnect,
    // get/set key, statistics) to the command layer. Until that layer
    // exists, every OID should return NDIS_STATUS_NOT_SUPPORTED rather
    // than silently succeeding, so failures are visible instead of
    // masked.
    return NDIS_STATUS_NOT_SUPPORTED;
}

NDIS_STATUS
GoyaMiniportReset(
    _In_  NDIS_HANDLE  MiniportAdapterContext,
    _Out_ PBOOLEAN     AddressingReset
    )
{
    UNREFERENCED_PARAMETER(MiniportAdapterContext);
    *AddressingReset = FALSE;
    return NDIS_STATUS_NOT_SUPPORTED; // TODO
}

NDIS_STATUS
GoyaMiniportPause(
    _In_ NDIS_HANDLE                         MiniportAdapterContext,
    _In_ PNDIS_MINIPORT_PAUSE_PARAMETERS     PauseParameters
    )
{
    UNREFERENCED_PARAMETER(MiniportAdapterContext);
    UNREFERENCED_PARAMETER(PauseParameters);
    return NDIS_STATUS_SUCCESS;
}

NDIS_STATUS
GoyaMiniportRestart(
    _In_ NDIS_HANDLE                           MiniportAdapterContext,
    _In_ PNDIS_MINIPORT_RESTART_PARAMETERS     RestartParameters
    )
{
    UNREFERENCED_PARAMETER(MiniportAdapterContext);
    UNREFERENCED_PARAMETER(RestartParameters);
    return NDIS_STATUS_SUCCESS;
}

VOID
GoyaMiniportShutdown(
    _In_ NDIS_HANDLE             MiniportAdapterContext,
    _In_ NDIS_SHUTDOWN_ACTION    ShutdownAction
    )
{
    UNREFERENCED_PARAMETER(MiniportAdapterContext);
    UNREFERENCED_PARAMETER(ShutdownAction);
}

VOID
GoyaMiniportDriverUnload(
    _In_ PDRIVER_OBJECT DriverObject
    )
{
    UNREFERENCED_PARAMETER(DriverObject);
    if (g_NdisMiniportDriverHandle != NULL)
    {
        NdisMDeregisterMiniportDriver(g_NdisMiniportDriverHandle);
    }
}
