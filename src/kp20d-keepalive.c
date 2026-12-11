#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <unistd.h>

static volatile sig_atomic_t stop_requested = 0;

static void handle_signal(int sig) {
    (void)sig;
    stop_requested = 1;
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s /dev/input/eventX\n", argv[0]);
        return 2;
    }

    struct sigaction sa = {0};
    sa.sa_handler = handle_signal;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGINT, &sa, NULL);

    int fd = open(argv[1], O_RDONLY | O_CLOEXEC | O_NONBLOCK);
    if (fd < 0) {
        if (errno == ENOENT || errno == ENODEV)
            return 0;
        perror("open");
        return 1;
    }

    struct input_id id = {0};
    if (ioctl(fd, EVIOCGID, &id) < 0) {
        perror("EVIOCGID");
        close(fd);
        return 1;
    }

    if (id.vendor != 0x20bc || (id.product != 0x5158 && id.product != 0x5159)) {
        fprintf(stderr, "Unexpected input device %04x:%04x on %s, exiting\n",
                id.vendor, id.product, argv[1]);
        close(fd);
        return 0;
    }

    struct input_event buf[64];
    struct pollfd pfd = {.fd = fd, .events = POLLIN};

    while (!stop_requested) {
        int r = poll(&pfd, 1, -1);
        if (r < 0) {
            if (errno == EINTR)
                continue;
            perror("poll");
            break;
        }
        if (pfd.revents & (POLLERR | POLLHUP | POLLNVAL))
            break;
        if (pfd.revents & POLLIN) {
            for (;;) {
                ssize_t n = read(fd, buf, sizeof(buf));
                if (n > 0)
                    continue;
                if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
                    break;
                if (n < 0 && errno == EINTR)
                    continue;
                goto done;
            }
        }
    }

done:
    close(fd);
    return 0;
}
