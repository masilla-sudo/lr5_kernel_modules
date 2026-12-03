#ifndef MY_IOCTL_H
#define MY_IOCTL_H
#include <linux/ioctl.h>

struct my_device_data {
    int id;
    char name[32];
    long status;
};


// 'k' —тип устройства, 1 и 2 — порядковые номера команд
#define MY_IOCTL_RESET    _IO('k', 1)          // Команда без данных
#define MY_IOCTL_SET_VAL  _IOW('k', 2, int)    // Запись целого числа в драйвер
#define MY_IOCTL_GET_VAL  _IOR('k', 3, int)    // Чтение целого числа из драйвера
// Используем макросы _IOWR для чтения и записи одновременно
#define MY_IOCTL_GET_STATUS _IOWR('k', 4, struct my_device_data)

#endif

