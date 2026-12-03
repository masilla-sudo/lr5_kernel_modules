#include <linux/module.h>
#include <linux/usb.h>
#include <linux/slab.h>
#include <linux/uaccess.h>

#define MY_VENDOR_ID  0x046d 
#define MY_PRODUCT_ID 0xc077 

// Таблица идентификаторов, которые поддерживает этот драйвер
static struct usb_device_id usb_table[] = {
    { USB_DEVICE(MY_VENDOR_ID, MY_PRODUCT_ID) },
    {} /* Терминатор */
};
MODULE_DEVICE_TABLE(usb, usb_table);

static struct usb_driver my_driver; 

struct my_usb_data {
    struct usb_device *udev;
    u8 bulk_out_endpoint;
    size_t bulk_out_size;
};

// --- Реализация записи из User Space ---
static ssize_t my_usb_write(struct file *file, const char __user *user_buffer, size_t count, loff_t *ppos) {
    struct my_usb_data *dev;
    int retval = 0;
    int actual_length;
    unsigned char *buf;

    // Получаем структуру данных, которую мы сохранили в probe
    dev = file->private_data;

    // Создаем DMA-совместимый буфер
    buf = kmalloc(count, GFP_KERNEL);
    if (!buf) return -ENOMEM;

    // Копируем данные от пользователя в ядро
    if (copy_from_user(buf, user_buffer, count)) {
        retval = -EFAULT;
        goto exit;
    }

    // Отправляем данные в USB-устройство
    retval = usb_bulk_msg(dev->udev,
                         usb_sndbulkpipe(dev->udev, dev->bulk_out_endpoint),
                         buf, count, &actual_length, 5000);

    if (retval == 0) retval = actual_length;

exit:
    kfree(buf);
    return retval;
}

// Связываем системный вызов open с нашей структурой данных
static int my_usb_open(struct inode *inode, struct file *file) {
    struct usb_interface *interface;
    int subminor;

    subminor = iminor(inode);
    interface = usb_find_interface(&my_driver, subminor);
    if (!interface) return -ENODEV;

    file->private_data = usb_get_intfdata(interface);
    return 0;
}

static struct file_operations my_fops = {
    .owner = THIS_MODULE,
    .write = my_usb_write,
    .open  = my_usb_open,
};

// Описание символьного устройства для USB-подсистемы
static struct usb_class_driver my_class = {
    .name = "myusb%d", // В /dev появится /dev/myusb0, /dev/myusb1 и т.д.
    .fops = &my_fops,
};


// --- Probe и Disconnect ---
static int my_usb_probe(struct usb_interface *interface, const struct usb_device_id *id) {
    struct my_usb_data *dev;
    struct usb_host_interface *iface_desc;
    struct usb_endpoint_descriptor *endpoint;
    int i, retval;

    dev = kzalloc(sizeof(*dev), GFP_KERNEL);
    dev->udev = usb_get_dev(interface_to_usbdev(interface));

    // Поиск эндпоинта записи (OUT)
    iface_desc = interface->cur_altsetting;
    for (i = 0; i < iface_desc->desc.bNumEndpoints; i++) {
        endpoint = &iface_desc->endpoint[i].desc;
        if (usb_endpoint_xfer_bulk(endpoint) && !usb_endpoint_dir_in(endpoint)) {
            dev->bulk_out_endpoint = endpoint->bEndpointAddress;
            dev->bulk_out_size = usb_endpoint_maxp(endpoint);
            break;
        }
    }

    usb_set_intfdata(interface, dev);

    // РЕГИСТРАЦИЯ символьного устройства
    retval = usb_register_dev(interface, &my_class);
    if (retval) {
        pr_err("USB_DRV: Не удалось получить minor номер\n");
        usb_set_intfdata(interface, NULL);
        return retval;
    }

    pr_info("USB_DRV: Устройство готово! Используйте /dev/myusb0\n");
    return 0;
}

static void my_usb_disconnect(struct usb_interface *interface) {
    struct my_usb_data *dev = usb_get_intfdata(interface);
    usb_deregister_dev(interface, &my_class); // Удаляем /dev/myusb0
    usb_set_intfdata(interface, NULL);
    usb_put_dev(dev->udev);
    kfree(dev);
    pr_info("USB_DRV: Устройство удалено\n");
}

static struct usb_driver my_driver = {
    .name = "my_usb_driver",
    .id_table = usb_table,
    .probe = my_usb_probe,
    .disconnect = my_usb_disconnect,
};

module_usb_driver(my_driver); // Макрос вместо init/exit
MODULE_LICENSE("GPL");
