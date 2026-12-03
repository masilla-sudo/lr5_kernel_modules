#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <poll.h>
#include <errno.h>

#define DEVICE_PATH "/dev/myusb0"
#define BUFFER_SIZE 256

int main() {
    int fd;
    struct pollfd fds;
    char buffer[BUFFER_SIZE];
    int ret;

    // 1. Открываем файл устройства
    fd = open(DEVICE_PATH, O_RDONLY | O_NONBLOCK);
    if (fd < 0) {
        perror("Не удалось открыть устройство. Проверьте права (sudo chmod 666 " DEVICE_PATH ")");
        return EXIT_FAILURE;
    }

    printf("Ожидание данных от USB-устройства...\n");

    // 2. Настраиваем структуру poll
    fds.fd = fd;
    fds.events = POLLIN; // Нас интересует событие "готово для чтения"

    while (1) {
        // 3. Ждем события (таймаут -1 означает бесконечное ожидание)
        ret = poll(&fds, 1, -1);

        if (ret < 0) {
            perror("Ошибка poll");
            break;
        }

        // 4. Проверяем, что событие произошло именно на нашем файле
        if (fds.revents & POLLIN) {
            ssize_t bytes_read = read(fd, buffer, sizeof(buffer) - 1);
            if (bytes_read > 0) {
                buffer[bytes_read] = '\0'; // Добавляем конец строки для корректного вывода
                printf("Получено %zd байт: %s\n", bytes_read, buffer);
            } else if (bytes_read == 0) {
                printf("Устройство отключено.\n");
                break;
            }
        }

        if (fds.revents & (POLLERR | POLLHUP)) {
            printf("Ошибка или устройство извлечено.\n");
            break;
        }
    }

    close(fd);
    return EXIT_SUCCESS;
}