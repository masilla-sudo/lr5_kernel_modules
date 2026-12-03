#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <signal.h>

void signal_handler(int sig) {
    printf("Сигнал получен: Драйвер сообщил о событии!\n");
}

int main() {
    int fd = open("/dev/my_sig_dev", O_RDONLY);
    
    // Регистрируем обработчик
    signal(SIGIO, signal_handler);
    
    // Говорим ядру, что этот процесс (PID) — владелец устройства
    fcntl(fd, F_SETOWN, getpid());
    // Включаем флаг асинхронного режима
    int flags = fcntl(fd, F_GETFL);
    fcntl(fd, F_SETFL, flags | FASYNC);

    printf("Жду сигнала от драйвера (каждые 5 сек)...\n");
    while(1) {
        pause(); // Экономим CPU до прихода сигнала
    }
    return 0;
}

