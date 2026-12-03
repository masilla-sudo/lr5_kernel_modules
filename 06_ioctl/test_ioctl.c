#include <stdio.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include "my_ioctl.h"

int main() {
    int fd = open("/dev/my_test_dev", O_RDWR);
    if (fd < 0) return 1;

    int val = 42;
    int res;

    // Отправляем команду записи
    ioctl(fd, MY_IOCTL_SET_VAL, val);
    
    // Отправляем команду чтения
    ioctl(fd, MY_IOCTL_GET_VAL, &res);
    printf("Значение из драйвера: %d\n", res);

    struct my_device_data my_info;
    my_info.id = 7; // Задаем ID, который хотим проверить

    // Вызываем ioctl, передавая адрес структуры
    if (ioctl(fd, MY_IOCTL_GET_STATUS, &my_info) < 0) {
        perror("ioctl failed");
        close(fd);
        return 1;
    }

    printf("ID: %d, Name: %s, Status: %ld\n", my_info.id, my_info.name, my_info.status);


    // Сброс
    ioctl(fd, MY_IOCTL_RESET);

    close(fd);
    return 0;
}
