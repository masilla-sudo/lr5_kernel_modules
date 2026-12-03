#!/usr/bin/env bash
# setup_lr5_v2.sh — раскладка исходников ЛР5 из devcontainer-папок 1-15
# по структуре из приложения А отчёта.
# Запуск: cd ~/lr5 && bash setup_lr5_v2.sh
set -u
SRC="${1:-$HOME/lr5_src}"   # папка с префиксными копиями (N_файл)
DEV=/workspaces/dispatcher_trainer/.devcontainer
cd "$(dirname "$0")"
MISS=0

copy() { # dir dst src
    mkdir -p "$1"
    if [ -f "$3" ]; then cp -f "$3" "$1/$2"; echo "OK   $1/$2"
    else echo "!!   НЕ НАЙДЕН: $3"; MISS=1; fi
}

# --- 1. Прямая раскладка (номер папки -> блок отчёта) ---
copy 01_min_module  main.c              "$SRC/1_main.c"
copy 02_char_driver char_driver.c       "$SRC/2_char_driver.c"
copy 03_mutex       char_driver_mutex.c "$SRC/3_char_driver_mutex.c"
copy 04_param       char_driver.c       "$SRC/4_char_driver.c"
copy 05_multi       char_driver.c       "$SRC/5_char_driver.c"
copy 07_signal      signal_driver.c     "$SRC/8_signal_driver.c"
copy 07_signal      sig_app.c           "$SRC/8_sig_app.c"
copy 08_poll        pool_driver.c       "$SRC/9_pool_driver.c"
copy 08_poll        pool_app.c          "$SRC/9_pool_app.c"
copy 09_irq         irq_driver.c        "$SRC/10_irq_driver.c"
copy 11_usb_poll    usb_async_poll.c    "$SRC/14_usb_async_poll.c"

# --- 2. ioctl: выбираем между версиями 6 и 7 ---
V=7
if grep -q "GET_STATUS" "$SRC/7_ioctl_driver.c" 2>/dev/null; then V=7; fi
copy 06_ioctl ioctl_driver.c "$SRC/${V}_ioctl_driver.c"
copy 06_ioctl test_ioctl.c   "$SRC/${V}_test_ioctl.c"
copy 06_ioctl my_ioctl.h     "$SRC/${V}_my_ioctl.h"
echo "     (ioctl: взята версия из папки $V)"

# --- 3. usb_driver: ищем синхронную версию для блока 10 ---
CAND=""
for f in 11 12 13; do
    file="$SRC/${f}_usb_driver.c"
    if [ -f "$file" ] && grep -q "usb_register" "$file" \
       && ! grep -q "usb_fill_int_urb" "$file" \
       && ! grep -q "kfifo" "$file"; then
        CAND="$CAND $file"
    fi
done
N=$(echo $CAND | wc -w)
if [ "$N" -eq 1 ]; then
    copy 10_usb_sync usb_driver.c "$CAND"
elif [ "$N" -eq 0 ]; then
    echo "!!   Синхронный usb_driver не опознан — уточняем:"
    for f in 11 12 13; do
        file="$SRC/${f}_usb_driver.c"
        echo "     $file: urb=$(grep -c usb_fill_int_urb "$file" 2>/dev/null) kfifo=$(grep -c kfifo "$file" 2>/dev/null) строк=$(wc -l < "$file")"
    done
    copy 10_usb_sync usb_driver.c "$SRC/11_usb_driver.c"
    echo "     (взята папка 11 — проверьте вручную)"
else
    echo "!!   Несколько кандидатов на синхронный usb_driver:$CAND"
    copy 10_usb_sync usb_driver.c "$(echo $CAND | awk '{print $1}')"
fi

# --- 4. usb_app.c: одна копия на блоки 11 и 12 ---
copy 11_usb_poll usb_app.c "$SRC/15_usb_app.c"
copy 12_usb_async usb_app.c "$SRC/15_usb_app.c"

# --- 5. usb_info.h: нужен ли блоку 12? ---
if grep -q "usb_info.h" "$SRC/15_usb_async.c" 2>/dev/null; then
    if [ -f "$SRC/15_usb_info.h" ]; then
        copy 12_usb_async usb_info.h "$SRC/15_usb_info.h"
    else
        echo "!!   usb_async.c включает usb_info.h, а файла нет ни в lr5_src, ни на диске"
        echo "     Пришлите вывод: grep -n 'MY_USB\|struct usb_dev' $SRC/15_usb_async.c | head -20"
        MISS=1
    fi
else
    echo "     usb_async.c не включает usb_info.h — заголовок не нужен"
fi

# --- 6. Makefile с табуляциями в каждый каталог ---
gen_make() { # dir mod
    printf 'obj-m += %s.o\n\nall:\n\tmake -C /lib/modules/$(shell uname -r)/build M=$(PWD) modules\n\nclean:\n\tmake -C /lib/modules/$(shell uname -r)/build M=$(PWD) clean\n' "$2" > "$1/Makefile"
    echo "OK   $1/Makefile (obj-m += $2.o)"
}
for pair in "01_min_module main" "02_char_driver char_driver" "03_mutex char_driver_mutex" \
           "04_param char_driver" "05_multi char_driver" "06_ioctl ioctl_driver" \
           "07_signal signal_driver" "08_poll pool_driver" "09_irq irq_driver" \
           "10_usb_sync usb_driver" "11_usb_poll usb_async_poll" "12_usb_async usb_async"; do
    gen_make $pair
done

# --- 7. .gitignore ---
cat > .gitignore <<'EOF'
*.o
*.ko
*.mod
*.mod.c
*.cmd
modules.order
Module.symvers
.tmp_versions/
EOF
echo "OK   .gitignore"

# --- 8. Проверка известных багов ---
echo
echo "== Проверка известных проблем =="
if grep -q "device_destroy" 02_char_driver/char_driver.c; then
    echo "OK   блок 2: device_destroy в коде (полный cleanup)"
else
    echo "!!   блок 2: device_destroy НЕ найден — возможен баг очистки, покажите функцию module_exit"
fi
if grep -qE "len *== *0|EINVAL" 05_multi/char_driver.c; then
    echo "OK   блок 5: проверка на пустую запись присутствует"
else
    echo "!!   блок 5: проверка на пустую запись не найдена — пришлите: grep -n 'dev_write\|len' 05_multi/char_driver.c | head -20"
fi
if grep -q "MY_USB_GET_INFO" 12_usb_async/usb_app.c 2>/dev/null; then
    echo "OK   usb_app.c содержит ioctl MY_USB_GET_INFO (блок 12)"
    if ! grep -q "MY_USB_GET_INFO" 11_usb_poll/usb_async_poll.c 2>/dev/null; then
        echo "     внимание: тот же usb_app в блоке 11 может звать ioctl, которого у драйвера 11 нет"
    fi
fi

echo
if [ "$MISS" -eq 0 ]; then
    echo "Готово. Дальше: git add . && git commit -m 'ЛР5: исходники всех модулей по каталогам'"
else
    echo "Часть файлов не найдена — пришлите вывод скрипта целиком."
fi
