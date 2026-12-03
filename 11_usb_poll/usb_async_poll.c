#include <linux/module.h>
#include <linux/usb.h>
#include <linux/slab.h>
#include <linux/poll.h>

struct my_usb_data {
    struct usb_device *udev;
    struct urb *rx_urb;
    unsigned char *rx_buffer;
    u8 bulk_in_endpoint;
    size_t bulk_in_size;

    wait_queue_head_t wq; // Очередь ожидания
    int data_ready;       // Флаг готовности
};

static struct usb_driver my_usb_driver; // Предварительное объявление

// --- Callback: вызывается, когда USB-данные прилетели ---
static void my_usb_read_callback(struct urb *urb) {
    struct my_usb_data *dev = urb->context;

    if (urb->status == 0 && urb->actual_length > 0) {
        pr_info("USB_DRV: Данные получены асинхронно (%d байт)\n", urb->actual_length);
        
        dev->data_ready = 1;         // Ставим флаг
        wake_up_interruptible(&dev->wq); // БУДИМ приложение
    }

    // Перезапуск URB для приема следующей порции данных
    if (urb->status != -ESHUTDOWN && urb->status != -ECONNRESET) {
        usb_submit_urb(urb, GFP_ATOMIC); 
    }
}

// --- Poll: вызывается, когда приложение делает poll() или select() ---
static __poll_t my_usb_poll(struct file *file, poll_table *wait) {
    struct my_usb_data *dev = file->private_data;
    __poll_t mask = 0;

    poll_wait(file, &dev->wq, wait); // Регистрируем процесс в очереди

    if (dev->data_ready) {
        mask |= (EPOLLIN | EPOLLRDNORM);
        dev->data_ready = 0; // Сбрасываем флаг после уведомления
    }

    return mask;
}

static int my_usb_open(struct inode *inode, struct file *file) {
    struct usb_interface *interface = usb_find_interface(&my_usb_driver, iminor(inode));
    if (!interface) return -ENODEV;

    file->private_data = usb_get_intfdata(interface);
    return 0;
}

static struct file_operations my_fops = {
    .owner = THIS_MODULE,
    .open  = my_usb_open,
    .poll  = my_usb_poll,
};

static struct usb_class_driver my_class = {
    .name = "myusb%d",
    .fops = &my_fops,
};

// --- Probe: настройка при подключении ---
static int my_usb_probe(struct usb_interface *interface, const struct usb_device_id *id) {
    struct my_usb_data *dev;
    struct usb_host_interface *iface_desc = interface->cur_altsetting;
    struct usb_endpoint_descriptor *endpoint;
    int i;

    dev = kzalloc(sizeof(*dev), GFP_KERNEL);
    if (!dev) return -ENOMEM;

    init_waitqueue_head(&dev->wq); // Инициализация очереди
    dev->udev = usb_get_dev(interface_to_usbdev(interface));

    // Поиск эндпоинта IN
    for (i = 0; i < iface_desc->desc.bNumEndpoints; i++) {
        endpoint = &iface_desc->endpoint[i].desc;
        if (usb_endpoint_xfer_bulk(endpoint) && usb_endpoint_dir_in(endpoint)) {
            dev->bulk_in_endpoint = endpoint->bEndpointAddress;
            dev->bulk_in_size = usb_endpoint_maxp(endpoint);
            break;
        }
    }

    dev->rx_buffer = kmalloc(dev->bulk_in_size, GFP_KERNEL);
    dev->rx_urb = usb_alloc_urb(0, GFP_KERNEL);

    // Настраиваем URB
    usb_fill_bulk_urb(dev->rx_urb, dev->udev,
                      usb_rcvbulkpipe(dev->udev, dev->bulk_in_endpoint),
                      dev->rx_buffer, dev->bulk_in_size,
                      my_usb_read_callback, dev);

    usb_set_intfdata(interface, dev);
    usb_register_dev(interface, &my_class);

    // Запускаем асинхронное чтение
    usb_submit_urb(dev->rx_urb, GFP_KERNEL);

    pr_info("USB_DRV: Асинхронный драйвер готов.\n");
    return 0;
}

static void my_usb_disconnect(struct usb_interface *interface) {
    struct my_usb_data *dev = usb_get_intfdata(interface);
    usb_deregister_dev(interface, &my_class);
    usb_kill_urb(dev->rx_urb);
    usb_free_urb(dev->rx_urb);
    kfree(dev->rx_buffer);
    usb_put_dev(dev->udev);
    kfree(dev);
    pr_info("USB_DRV: Отключено.\n");
}

static struct usb_device_id usb_table[] = {
    { USB_DEVICE(0x046d, 0xc077) }, 
    {}
};
MODULE_DEVICE_TABLE(usb, usb_table);

static struct usb_driver my_usb_driver = {
    .name = "my_async_usb",
    .id_table = usb_table,
    .probe = my_usb_probe,
    .disconnect = my_usb_disconnect,
};

module_usb_driver(my_usb_driver);
MODULE_LICENSE("GPL");