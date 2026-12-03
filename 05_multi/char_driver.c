#include <linux/module.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/device.h>
#include <linux/mutex.h>
#include <linux/moduleparam.h> // Заголовок для работы с параметрами

#define MAX_DEVICES 4
#define DEVICE_NAME "my_multi_dev"

static int buffer_size = 1024; // Значение по умолчанию
module_param(buffer_size, int, 0644); // имя, тип, права доступа в /sys
MODULE_PARM_DESC(buffer_size, "Размер внутреннего буфера драйвера (в байтах)");

static DEFINE_MUTEX(my_driver_mutex); // Статическая инициализация мьютекса


struct my_device_data {
    struct device* device;   // Указатель на объект устройства
    char *buffer;            // Свой буфер для каждого устройства
    int data_size;
    struct mutex lock;       // Свой мьютекс для каждого устройства
};

static struct my_device_data devs[MAX_DEVICES];

static struct class* char_class = NULL;
static int major;


// Чтение (теперь читаем то, что записали)
static ssize_t dev_read(struct file *filep, char __user *buffer, size_t len, loff_t *offset) {
    
	struct my_device_data *data = (struct my_device_data *)filep->private_data;
	
	mutex_lock(&data->lock); // Блокируем доступ

    if (*offset >= data->data_size) {
        mutex_unlock(&data->lock);
        return 0;
    }

    if (len > data->data_size - *offset) len = data->data_size - *offset;

    if (copy_to_user(buffer, data->buffer + *offset, len)) {
        mutex_unlock(&data->lock);
        return -EFAULT;
    }

    *offset += len;
    
    mutex_unlock(&data->lock); // Освобождаем доступ
    return len;
}


// Запись (принимаем данные от пользователя)
static ssize_t dev_write(struct file *filep, const char __user *buffer, size_t len, loff_t *offset) {

    struct my_device_data *data = (struct my_device_data *)filep->private_data;
	// Пытаемся захватить мьютекс. Если он занят, процесс «усыпает» до освобождения.
    if (!mutex_trylock(&data->lock)) {
        printk(KERN_ALERT "Устройство занято другим процессом\n");
        return -EBUSY;
    }
	
    if (len == 0) {
        mutex_unlock(&data->lock);
        return -EINVAL;
    }

    if (len > data->data_size - 1) len = data->data_size - 1;

    if (copy_from_user(data->buffer, buffer, len)) {
		data->data_size = len + 1;
        mutex_unlock(&data->lock); // Всегда освобождаем перед выходом!
        return -EFAULT;
    }

    data->buffer[len] = '\0';
    data->data_size = len;
    
    printk(KERN_INFO "Записано успешно: %s\n", data->buffer);

    mutex_unlock(&data->lock); // Освобождаем мьютекс
    return len;
}


// Вызывается при открытии файла /dev/my_char_dev
static int dev_open(struct inode *inodep, struct file *filep) {

    int minor = iminor(inodep); // Получаем Minor номер (0, 1, 2...)
    filep->private_data = &devs[minor]; // Сохраняем контекст устройства
    printk(KERN_INFO "Устройство открыто: dev%d\n", minor);
    return 0;
}

static struct file_operations fops = {
    .read = dev_read,
    .write = dev_write,
    .open = dev_open,
};


int init_module(void) {
    // Регистрация Major ID
    major = register_chrdev(0, DEVICE_NAME, &fops);
    if (major < 0) return major;

    // Создание класса устройства (появится в /sys/class/my_multi_class)
    char_class = class_create("my_multi_class");
    if (IS_ERR(char_class)) {
        unregister_chrdev(major, DEVICE_NAME);
        return PTR_ERR(char_class);
    }

    for (int i = 0; i < MAX_DEVICES; i++) {
       // Инициализируем данные для каждого устройства
        mutex_init(&devs[i].lock);
        devs[i].buffer = kmalloc(buffer_size, GFP_KERNEL);        
        // Создаем файлы /dev/mydev0, /dev/mydev1 и т.д.      
		  if (IS_ERR(device_create(char_class, NULL, MKDEV(major, i), NULL, "mydev%d", i))) {
        	  class_destroy(char_class);
		      unregister_chrdev(major, DEVICE_NAME);
		      return -1;
		  }	
    }
    printk(KERN_INFO "Драйвер и файлы в dev/%s созданы успешно\n", DEVICE_NAME);
    printk(KERN_INFO "Драйвер загружен с буфером %d байт\n", buffer_size);
    return 0;
}


void cleanup_module(void) {
    for (int i = 0; i < MAX_DEVICES; i++) {
     	 device_destroy(char_class, MKDEV(major, i));
     	 kfree(devs[i].buffer);
    }
    class_unregister(char_class);                // Удаляем класс из /sys
    class_destroy(char_class);
    unregister_chrdev(major, "my_multi_dev");

    printk(KERN_INFO "Драйвер полностью удален\n");
}


MODULE_LICENSE("GPL");

