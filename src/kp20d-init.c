#include <fcntl.h>
#include <linux/usbdevice_fs.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <unistd.h>

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s /dev/bus/usb/BBB/DDD\n", argv[0]);
        return 2;
    }

    int fd = open(argv[1], O_RDWR | O_CLOEXEC);
    if (fd < 0) {
        perror("open");
        return 1;
    }

    unsigned char data[40] = {0};
    struct usbdevfs_ctrltransfer ctrl = {
        .bRequestType = 0xc0,
        .bRequest = 0xee,
        .wValue = 0,
        .wIndex = 4,
        .wLength = sizeof(data),
        .timeout = 500,
        .data = data,
    };

    int n = ioctl(fd, USBDEVFS_CONTROL, &ctrl);
    if (n < 0) {
        perror("XUSB10 descriptor");
    } else {
        printf("KP20D XUSB10 descriptor: %d bytes\n", n);
    }

    close(fd);
    return n < 0 ? 1 : 0;
}
