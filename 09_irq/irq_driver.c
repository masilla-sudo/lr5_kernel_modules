#include <linux/module.h>
#include <linux/interrupt.h>

static int irq_num = 1; // IRQ 1 — стандарт для клавиатуры PS/2
static int dev_id;      // Уникальный ID для нашего обработчика

// Обработчик прерывания
static irqreturn_t keyboard_irq_handler(int irq, void *dev_id) {
    // Внимание: этот код будет вызываться при каждом нажатии И отпускании клавиши
    pr_info("KBD_Driver: Прерывание клавиатуры поймано!\n");
    
    // Возвращаем IRQ_NONE, чтобы системный драйвер клавиатуры 
    // тоже получил это прерывание и клавиатура продолжила работать.
    return IRQ_NONE; 
}

static int __init kbd_irq_init(void) {
    // Регистрируем обработчик
    // IRQF_SHARED — обязательно, так как IRQ 1 уже занят
    int result = request_irq(irq_num, 
                             keyboard_irq_handler, 
                             IRQF_SHARED, 
                             "my_keyboard_sniff", 
                             &dev_id); // Передаем адрес переменной как уникальный ID

    if (result) {
        pr_err("KBD_Driver: Не удалось занять IRQ 1, ошибка %d\n", result);
        return result;
    }

    pr_info("KBD_Driver: Модуль загружен. Нажмите любую клавишу...\n");
    return 0;
}

static void __exit kbd_irq_exit(void) {
    free_irq(irq_num, &dev_id); // Освобождаем, используя тот же dev_id
    pr_info("KBD_Driver: Модуль выгружен\n");
}

module_init(kbd_irq_init);
module_exit(kbd_irq_exit);
MODULE_LICENSE("GPL");

