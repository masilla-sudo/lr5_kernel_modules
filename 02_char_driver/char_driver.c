#include <linux/module.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/device.h>

static struct class *my_class;

#define DEVICE_NAME "my_char_dev"
#define BUF_SIZE 1024
static int major; // Старший номер устройства

static char kernel_buffer[BUF_SIZE]; // Буфер для хранения данных
static int data_size = 0;           // Текущий размер данных в буфере

// Чтение (теперь читаем то, что записали)
static ssize_t dev_read(struct file *filep, char __user *buffer, size_t len, loff_t *offset) {
    if (*offset >= data_size) return 0;
    if (len > data_size - *offset) len = data_size - *offset;

    if (copy_to_user(buffer, kernel_buffer + *offset, len)) return -EFAULT;

    *offset += len;
    return len;
}

// Запись (принимаем данные от пользователя)
static ssize_t dev_write(struct file *filep, const char __user *buffer, size_t len, loff_t *offset) {
    if (len > BUF_SIZE - 1) len = BUF_SIZE - 1;

    if (copy_from_user(kernel_buffer, buffer, len)) return -EFAULT;

    kernel_buffer[len] = '\0'; // Завершаем строку
    data_size = len;
    printk(KERN_INFO "Получено %zu байт: %s\n", len, kernel_buffer);
    
    return len;
}

// Вызывается при открытии файла /dev/my_char_dev
static int dev_open(struct inode *inodep, struct file *filep) {
    printk(KERN_INFO "Устройство открыто\n");
    return 0;
}

static struct file_operations fops = {
    .read = dev_read,
    .write = dev_write,
    .open = dev_open,
};


int init_module(void) {
    major = register_chrdev(0, DEVICE_NAME, &fops); // 0 — автовыбор номера
    if (major < 0) return major;
    printk(KERN_INFO "Драйвер зарегистрирован. Major ID: %d\n", major);	
	my_class = class_create("my_driver_class");
	device_create(my_class, NULL, MKDEV(major, 0), NULL, "my_char_dev");
    return 0;
}

void cleanup_module(void) {
    device_destroy(my_class, MKDEV(major, 0));
    class_destroy(my_class);
    unregister_chrdev(major, DEVICE_NAME);
    printk(KERN_INFO "Драйвер выгружен\n");
}

MODULE_LICENSE("GPL");

