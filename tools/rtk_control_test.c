// rtk_control_test.c — send a vendor control transfer to the RealTek HID
// device (0bda:1100) exactly like DDC_CMD_x64.dll does:
//   usb_control_msg(dev, 0x40, 0xB2, 0, 0, msg, len, 1000)
//
// ⚠️ VERIFIED 2026-08-10: this vendor control transfer is NOT supported by the
// FO32U2P — the device STALLs it (LIBUSB_ERROR_PIPE) for every wValue/wIndex/len
// combination, even after detaching the kernel driver and claiming the interface.
// The WORKING transport is the HID report path: write the 193-byte report
// (report ID 0x00 + 192-byte payload, message at offset 0x40) to /dev/hidraw11.
// See src/realtek_hid.py / src/realtek_hid.cpp.
//
// Usage: rtk_control_test <prop_hex> <value> [len]
//   e.g. rtk_control_test E002 3   → black EQ = 3
//
// The message is built like DDC_CMD SetBlackEQ:
//   6E 51 85 03 <prop_hi> <prop_lo> 00 <value> <checksum>
// where checksum = XOR of ALL preceding bytes INCLUDING the 0x6E prefix.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <libusb-1.0/libusb.h>

#define RTK_VID 0x0BDA
#define RTK_PID 0x1100

int main(int argc, char** argv) {
    if (argc < 3) {
        fprintf(stderr, "Usage: %s <prop_hex> <value> [len]\n", argv[0]);
        return 1;
    }
    unsigned prop = (unsigned)strtoul(argv[1], NULL, 16);
    unsigned value = (unsigned)strtoul(argv[2], NULL, 0);
    int len = argc > 3 ? atoi(argv[3]) : 9;

    libusb_context* ctx = NULL;
    if (libusb_init(&ctx) < 0) {
        fprintf(stderr, "libusb_init failed\n");
        return 1;
    }

    libusb_device** list = NULL;
    ssize_t cnt = libusb_get_device_list(ctx, &list);
    libusb_device_handle* h = NULL;
    for (ssize_t i = 0; i < cnt && !h; i++) {
        struct libusb_device_descriptor d;
        if (libusb_get_device_descriptor(list[i], &d) == 0 &&
            d.idVendor == RTK_VID && d.idProduct == RTK_PID) {
            if (libusb_open(list[i], &h) < 0) {
                fprintf(stderr, "libusb_open failed (need root?)\n");
            }
        }
    }
    libusb_free_device_list(list, 1);
    if (!h) {
        fprintf(stderr, "Device 0bda:1100 not found or not openable\n");
        libusb_exit(ctx);
        return 1;
    }

    // Build message: 6E 51 85 03 <hi> <lo> 00 <val> <chk>
    unsigned char msg[16] = {0};
    msg[0] = 0x6E;
    msg[1] = 0x51;
    msg[2] = 0x85;
    msg[3] = 0x03;
    msg[4] = (unsigned char)(prop >> 8);
    msg[5] = (unsigned char)(prop & 0xFF);
    msg[6] = 0x00;
    msg[7] = (unsigned char)value;
    unsigned char chk = 0;
    for (int i = 0; i < 8; i++) chk ^= msg[i];
    msg[8] = chk;

    printf("Sending control transfer: bmRequestType=0x40 bRequest=0xB2 wValue=0 wIndex=0\n");
    printf("  data (%d bytes): ", len);
    for (int i = 0; i < len; i++) printf("%02X ", msg[i]);
    printf("\n");

    int r = libusb_control_transfer(h, 0x40, 0xB2, 0, 0, msg, len, 1000);
    if (r < 0) {
        fprintf(stderr, "control_transfer failed: %s\n", libusb_error_name(r));
        libusb_close(h);
        libusb_exit(ctx);
        return 1;
    }
    printf("OK: %d bytes transferred\n", r);

    libusb_close(h);
    libusb_exit(ctx);
    return 0;
}
