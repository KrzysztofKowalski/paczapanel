// rtk_ctrl_full.c — comprehensive control-transfer test for RealTek HID (0bda:1100)
//
// Tries the full DDC_CMD_x64.dll sequence:
//   1. init:  usb_control_msg(0x40, 0xB2, 0, 0, "92 10 06", 3, 1000)
//   2. init:  usb_control_msg(0x40, 0xB2, 0, 0, "92 12", 2, 1000)
//   3. write: usb_control_msg(0x40, 0xB2, 0, 0, msg, len, 1000)
//
// Also tries detaching the kernel driver and claiming the interface.
//
// Usage: rtk_ctrl_full <prop_hex> <value> [--no-init] [--no-detach] [--no-claim]
//   e.g. rtk_ctrl_full E002 3

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <libusb-1.0/libusb.h>

#define RTK_VID 0x0BDA
#define RTK_PID 0x1100

static int do_ctrl(libusb_device_handle* h, const char* label,
                   const unsigned char* data, int len) {
    int r = libusb_control_transfer(h, 0x40, 0xB2, 0, 0,
                                    (unsigned char*)data, len, 1000);
    if (r < 0) {
        printf("  %-20s FAILED: %s\n", label, libusb_error_name(r));
        return r;
    }
    printf("  %-20s OK (%d bytes)\n", label, r);
    return 0;
}

int main(int argc, char** argv) {
    int do_init = 1, do_detach = 1, do_claim = 1;
    int argi = 3;
    for (int i = 3; i < argc; i++) {
        if (!strcmp(argv[i], "--no-init")) do_init = 0;
        else if (!strcmp(argv[i], "--no-detach")) do_detach = 0;
        else if (!strcmp(argv[i], "--no-claim")) do_claim = 0;
        else argi = i;
    }
    if (argc < 3) {
        fprintf(stderr, "Usage: %s <prop_hex> <value> [--no-init] [--no-detach] [--no-claim]\n", argv[0]);
        return 1;
    }
    unsigned prop = (unsigned)strtoul(argv[1], NULL, 16);
    unsigned value = (unsigned)strtoul(argv[2], NULL, 0);

    libusb_context* ctx = NULL;
    if (libusb_init(&ctx) < 0) {
        fprintf(stderr, "libusb_init failed\n");
        return 1;
    }

    libusb_device** list = NULL;
    ssize_t cnt = libusb_get_device_list(ctx, &list);
    libusb_device_handle* h = NULL;
    libusb_device* dev = NULL;
    for (ssize_t i = 0; i < cnt && !h; i++) {
        struct libusb_device_descriptor d;
        if (libusb_get_device_descriptor(list[i], &d) == 0 &&
            d.idVendor == RTK_VID && d.idProduct == RTK_PID) {
            dev = list[i];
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
    printf("Device opened\n");

    // Check kernel driver
    int has_kernel = libusb_kernel_driver_active(h, 0);
    printf("kernel_driver_active(0): %d\n", has_kernel);
    if (has_kernel == 1 && do_detach) {
        int r = libusb_detach_kernel_driver(h, 0);
        printf("detach_kernel_driver(0): %s\n", r < 0 ? libusb_error_name(r) : "OK");
    }

    if (do_claim) {
        int r = libusb_claim_interface(h, 0);
        printf("claim_interface(0): %s\n", r < 0 ? libusb_error_name(r) : "OK");
    }

    if (do_init) {
        unsigned char init1[] = {0x92, 0x10, 0x06};
        unsigned char init2[] = {0x92, 0x12};
        do_ctrl(h, "init 92 10 06", init1, 3);
        do_ctrl(h, "init 92 12", init2, 2);
    }

    // Build write message: 6E 51 85 03 <hi> <lo> 00 <val> <chk>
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

    printf("Sending write: ");
    for (int i = 0; i < 9; i++) printf("%02X ", msg[i]);
    printf("\n");
    do_ctrl(h, "write", msg, 9);

    // Try different lengths too
    printf("Trying length variants...\n");
    do_ctrl(h, "write len=8", msg, 8);
    do_ctrl(h, "write len=10", msg, 10);

    if (do_claim) libusb_release_interface(h, 0);
    libusb_close(h);
    libusb_exit(ctx);
    return 0;
}
