/*
 * sd8777.h - Hardware identifiers and constants for the Marvell SD8777
 * WiFi/BT SDIO chip, as fitted on the Samsung Galaxy Tab 3 Lite SM-T110
 * ("goyawifi").
 *
 * Values confirmed from:
 *  - T110-pmOS/marvell_firmware_sd8777 (firmware repo for this exact device)
 *  - Linux kernel mwifiex driver (drivers/net/wireless/marvell/mwifiex),
 *    patch "net: mwifiex: add support for the SD8777 chipset"
 *  - DSDT extracted from the device's own UEFI (GoyaWifiAcpiDxe.dll):
 *    confirms SDH1/MRVL0007 is the SD/SDIO host controller the chip hangs
 *    off, but the WiFi function itself is NOT a static ACPI device - it is
 *    enumerated dynamically over SDIO, hence the IDs below.
 */

#pragma once

// SDIO vendor ID: Marvell (constant across the whole SDxxxx/88Wxxxx family)
#define SDIO_VENDOR_ID_MARVELL          0x02DF

// SDIO device ID for the SD8777 WLAN function
// (Linux: include/linux/mmc/sdio_ids.h -> SDIO_DEVICE_ID_MARVELL_8777_WLAN)
#define SDIO_DEVICE_ID_MARVELL_8777_WLAN 0x9131

// Firmware image names (copy these two files from the SD card's firmware
// folder into the driver's install location - they are the same binaries
// used by T110-pmOS, not something this driver generates)
#define SD8777_FW_NAME                  L"sd8777_uapsta.bin"
#define SD8777_HELPER_NOT_REQUIRED      1   // SD87xx family loads fw directly, no separate helper blob

// --- SDIO register map (from mwifiex sdio.h, reg_sd87xx table) ---------
// These are offsets into the SDIO function's register space (function 1),
// used during firmware download and for the command/data doorbell.
#define SD87XX_HOST_INT_STATUS_REG      0x03
#define SD87XX_HOST_INT_MASK_REG        0x04
#define SD87XX_HOST_INT_RSR_REG         0x01
#define SD87XX_HOST_IO_PORT_0_REG       0x78
#define SD87XX_HOST_IO_PORT_1_REG       0x79
#define SD87XX_HOST_IO_PORT_2_REG       0x7A
#define SD87XX_CARD_TO_HOST_EVENT_REG   0x30
#define SD87XX_HOST_INT_STATUS_MASK     (0x3F)
#define SD87XX_DN_LD_CARD_RDY           0x08  // card ready to accept next fw block
#define SD87XX_CARD_IO_READY            0x08
#define SD87XX_FW_DOWNLOAD_ACK          0x01

// Max ports / aggregation limits for this chip (mwifiex_sdio_sd8777 struct)
#define SD8777_MAX_PORTS                16
#define SD8777_MP_AGGR_PKT_LIMIT        8
#define SD8777_MP_TX_AGGR_BUF_SIZE      (16 * 1024)
#define SD8777_MP_RX_AGGR_BUF_SIZE      (16 * 1024)

// Firmware block transfer size used during download (standard mwifiex value)
#define SD8777_FW_DNLD_BLOCK_SIZE       256
