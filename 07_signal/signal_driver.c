#include <linux/module.h>
#include <linux/fs.h>
#include <linux/cdev.h>
#include <linux/timer.h>

static dev_t dev;
static struct cdev c_dev;
static struct class *cl;
static struct fasync_struct *fasync_queue;
static struct timer_list my_timer;

// 1. Метод регистрации асинхронного уведомления
static int my_fasync(int fd, struct file *filp, int mode) {
    return fasync_helper(fd, filp, mode, &fasync_queue);
}

// Таймер имитирует прерывание или событие раз в 5 секунд
void timer_callback(struct timer_list *t) {
    kill_fasync(&fasync_queue, SIGIO, POLL_IN);
    mod_timer(&my_timer, jiffies + msecs_to_jiffies(5000));
}

static int my_release(struct inode *inode, struct file *filp) {
    my_fasync(-1, filp, 0); // Удаляем файл из очереди при закрытии
    return 0;
}

static struct file_operations fops = {
    .owner = THIS_MODULE,
    .fasync = my_fasync,
    .release = my_release,
};

static int __init sig_init(void) {
    alloc_chrdev_region(&dev, 0, 1, "sig_event");
    cl = class_create("chardrv");
    device_create(cl, NULL, dev, NULL, "my_sig_dev");
    cdev_init(&c_dev, &fops);
    cdev_add(&c_dev, dev, 1);
    
    timer_setup(&my_timer, timer_callback, 0);
    mod_timer(&my_timer, jiffies + msecs_to_jiffies(5000));
    return 0;
}

static void __exit sig_exit(void) {
    del_timer(&my_timer);
    device_destroy(cl, dev);
    class_destroy(cl);
    cdev_del(&c_dev);
    unregister_chrdev_region(dev, 1);
}

module_init(sig_init);
module_exit(sig_exit);
MODULE_LICENSE("GPL");
