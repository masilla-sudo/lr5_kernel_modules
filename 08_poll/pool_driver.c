#include <linux/module.h>
#include <linux/fs.h>
#include <linux/poll.h>
#include <linux/cdev.h>
#include <linux/timer.h>

static dev_t dev;
static struct cdev c_dev;
static struct class *cl;
static wait_queue_head_t wq; // Очередь ожидания
static int event_flag = 0;   // Флаг готовности данных
static struct timer_list my_timer;

void timer_callback(struct timer_list *t) {
    event_flag = 1;
    wake_up_interruptible(&wq); // Будим всех, кто спит в poll
    mod_timer(&my_timer, jiffies + msecs_to_jiffies(5000));
}

static __poll_t my_poll(struct file *filp, poll_table *wait) {
    __poll_t mask = 0;
    poll_wait(filp, &wq, wait); // Добавляем процесс в очередь

    if (event_flag) {
        mask |= (EPOLLIN | EPOLLRDNORM);
        event_flag = 0; // Сбрасываем флаг после уведомления
    }
    return mask;
}

static struct file_operations fops = {
    .owner = THIS_MODULE,
    .poll = my_poll,
};

static int __init poll_init(void) {
    alloc_chrdev_region(&dev, 0, 1, "poll_event");
    cl = class_create("chardrv2");
    device_create(cl, NULL, dev, NULL, "my_poll_dev");
    cdev_init(&c_dev, &fops);
    cdev_add(&c_dev, dev, 1);
    
    init_waitqueue_head(&wq);
    timer_setup(&my_timer, timer_callback, 0);
    mod_timer(&my_timer, jiffies + msecs_to_jiffies(5000));
    return 0;
}

static void __exit poll_exit(void) {
    del_timer(&my_timer);
    device_destroy(cl, dev);
    class_destroy(cl);
    cdev_del(&c_dev);
    unregister_chrdev_region(dev, 1);
}

module_init(poll_init);
module_exit(poll_exit);
MODULE_LICENSE("GPL");
