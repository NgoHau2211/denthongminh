#include "mainwindow.h"
#include "login.h"

#include <QApplication>
#include <signal.h>
#include <execinfo.h>
#include <unistd.h>
#include <fcntl.h>

void crashHandler(int sig) {
    int fd = open("/home/hau/Ngocanh/crash.log", O_CREAT | O_WRONLY | O_TRUNC, 0644);
    if (fd >= 0) {
        dprintf(fd, "CRASHED with signal %d\n", sig);
        void *array[10];
        size_t size = backtrace(array, 10);
        backtrace_symbols_fd(array, size, fd);
        close(fd);
    }
    _exit(1);
}

void normalExit() {
    int fd = open("/home/hau/Ngocanh/exit.log", O_CREAT | O_WRONLY | O_TRUNC, 0644);
    if (fd >= 0) {
        dprintf(fd, "APP EXITED NORMALLY\n");
        close(fd);
    }
}

int main(int argc, char *argv[])
{
    atexit(normalExit);
    
    signal(SIGSEGV, crashHandler);
    signal(SIGABRT, crashHandler);
    
    QApplication a(argc, argv);
    
    // Ngăn chặn lỗi Qt tự động quit app khi dialog đầu tiên (Login) đóng
    a.setQuitOnLastWindowClosed(false);

    int ret = 0;
    do {
        LoginDialog login;
        if (login.exec() != QDialog::Accepted) {
            ret = 0;
            break;
        }

        MainWindow w;
        w.show();
        ret = a.exec();
    } while (ret == 1000);

    return ret;
}
