#include <linux/module.h>
#include <linux/kernel.h>

int init_module(void) {
    printk(KERN_INFO "Драйвер загружен\n");
    return 0;
}

void cleanup_module(void) {
    printk(KERN_INFO "Драйвер выгружен\n");
}

MODULE_LICENSE("GPL");
