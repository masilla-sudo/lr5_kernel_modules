#include <linux/module.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/device.h>
#include <linux/mutex.h>
#include <linux/moduleparam.h> // Заголовок для работы с параметрами
#include "my_ioctl.h"

static int device_value = 0;

static int buffer_size = 1024; // Значение по умолчанию
module_param(buffer_size, int, 0644); // имя, тип, права доступа в /sys
MODULE_PARM_DESC(buffer_size, "Размер внутреннего буфера драйвера (в байтах)");

static DEFINE_MUTEX(my_driver_mutex); // Статическая инициализация мьютекса


#define DEVICE_NAME "my_test_dev"


static struct class*  char_class  = NULL;
static struct device* char_device = NULL;

static int major; // Старший номер устройства

static char *kernel_buffer = NULL;  // Буфер для хранения данных
static int data_size = 0;           // Текущий размер данных в буфере

static long dev_ioctl(struct file *file, unsigned int cmd, unsigned long arg) {
	struct my_device_data kernel_data;
    switch(cmd) {

    	case MY_IOCTL_GET_STATUS:
            // 1. Копируем структуру ИЗ пользователя (если нужно обновить ID)
            if (copy_from_user(&kernel_data, (struct my_device_data __user *)arg, sizeof(kernel_data))) {
                return -EFAULT;
            }

            // 2. Логика драйвера: заполняем поля
            pr_info("C_Driver: Request for ID %d\n", kernel_data.id);
            kernel_data.status = 1; // Условно "Active"
            snprintf(kernel_data.name, 32, "Device-Unit-%d", kernel_data.id);

            // 3. Копируем результат ОБРАТНО пользователю
            if (copy_to_user((struct my_device_data __user *)arg, &kernel_data, sizeof(kernel_data))) {
                return -EFAULT;
            }
            break;

	    case MY_IOCTL_RESET:
            device_value = 0;
            pr_info("C_Driver: Device reset\n");
            break;

        case MY_IOCTL_SET_VAL:
            // arg — это значение или указатель, переданный пользователем
            device_value = (int)arg;
            pr_info("C_Driver: Value set to %d\n", device_value);
            break;

        case MY_IOCTL_GET_VAL:
            // Копируем значение обратно в пространство пользователя
            if (copy_to_user((int __user *)arg, &device_value, sizeof(int))) {
                return -EFAULT;
            }
            break;

        default:
            return -ENOTTY; // Команда не поддерживается
    }
    return 0;
}


// Чтение (теперь читаем то, что записали)
static ssize_t dev_read(struct file *filep, char __user *buffer, size_t len, loff_t *offset) {
    mutex_lock(&my_driver_mutex); // Блокируем доступ

    if (*offset >= data_size) {
        mutex_unlock(&my_driver_mutex);
        return 0;
    }

    if (len > data_size - *offset) len = data_size - *offset;

    if (copy_to_user(buffer, kernel_buffer + *offset, len)) {
        mutex_unlock(&my_driver_mutex);
        return -EFAULT;
    }

    *offset += len;
    
    mutex_unlock(&my_driver_mutex); // Освобождаем доступ
    return len;
}


// Запись (принимаем данные от пользователя)
static ssize_t dev_write(struct file *filep, const char __user *buffer, size_t len, loff_t *offset) {
    // Пытаемся захватить мьютекс. Если он занят, процесс «усыпает» до освобождения.
    if (!mutex_trylock(&my_driver_mutex)) {
        printk(KERN_ALERT "Устройство занято другим процессом\n");
        return -EBUSY;
    }

    if (len > buffer_size - 1) len = buffer_size - 1;

    if (copy_from_user(kernel_buffer, buffer, len)) {
        mutex_unlock(&my_driver_mutex); // Всегда освобождаем перед выходом!
        return -EFAULT;
    }

    kernel_buffer[len] = '\0';
    data_size = len;
    
    printk(KERN_INFO "Записано успешно: %s\n", kernel_buffer);

    mutex_unlock(&my_driver_mutex); // Освобождаем мьютекс
    return len;
}


// Вызывается при открытии файла /dev/my_test_dev
static int dev_open(struct inode *inodep, struct file *filep) {
    printk(KERN_INFO "Устройство открыто\n");
    return 0;
}

static struct file_operations fops = {
    .owner = THIS_MODULE,
    .unlocked_ioctl = dev_ioctl, // Регистрация ioctl
    .read = dev_read,
    .write = dev_write,
    .open = dev_open,
};


int init_module(void) {
	// 1. Выделяем память в ядре (аналог malloc)
    kernel_buffer = kmalloc(buffer_size, GFP_KERNEL);
    if (!kernel_buffer) return -ENOMEM;

    // 2. Регистрация Major ID
    major = register_chrdev(0, DEVICE_NAME, &fops);
    if (major < 0) return major;

    // 3. Создание класса устройства (появится в /sys/class/my_test_class)
    char_class = class_create("my_test_class");
    if (IS_ERR(char_class)) {
        unregister_chrdev(major, DEVICE_NAME);
        return PTR_ERR(char_class);
    }

    // 4. Создание устройства (автоматически создаст /dev/my_test_dev)
    char_device = device_create(char_class, NULL, MKDEV(major, 0), NULL, DEVICE_NAME);
    if (IS_ERR(char_device)) {
        class_destroy(char_class);
        unregister_chrdev(major, DEVICE_NAME);
        return PTR_ERR(char_device);
    }

    printk(KERN_INFO "Драйвер и файл /dev/%s созданы успешно\n", DEVICE_NAME);
    printk(KERN_INFO "Драйвер загружен с буфером %d байт\n", buffer_size);
    return 0;
}


void cleanup_module(void) {
    device_destroy(char_class, MKDEV(major, 0)); // Удаляем узел из /dev
    class_unregister(char_class);                // Удаляем класс из /sys
    class_destroy(char_class);
    kfree(kernel_buffer); // ОБЯЗАТЕЛЬНО освобождаем память
    unregister_chrdev(major, DEVICE_NAME);       // Освобождаем Major ID
    printk(KERN_INFO "Драйвер полностью удален\n");
}


MODULE_LICENSE("GPL");