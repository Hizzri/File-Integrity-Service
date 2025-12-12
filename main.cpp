#include "mainwindow.h"
#include <QApplication>
#include <QLocale>
#include <QStringConverter>

#ifdef Q_OS_WINDOWS
    #include <windows.h>
#endif

int main(int argc, char *argv[])
{
    // Настройка кодировки для Windows
    #ifdef Q_OS_WINDOWS
        // Установка UTF-8 кодировки для консоли
        SetConsoleOutputCP(CP_UTF8);
        SetConsoleCP(CP_UTF8);
        
        // Настройка шрифта консоли для поддержки UTF-8
        CONSOLE_FONT_INFOEX fontInfo;
        fontInfo.cbSize = sizeof(fontInfo);
        GetCurrentConsoleFontEx(GetStdHandle(STD_OUTPUT_HANDLE), FALSE, &fontInfo);
        wcscpy(fontInfo.FaceName, L"Consolas");
        SetCurrentConsoleFontEx(GetStdHandle(STD_OUTPUT_HANDLE), FALSE, &fontInfo);
    #endif
    
    QApplication app(argc, argv);
    
    // Установка локали для корректного отображения текста
    QLocale::setDefault(QLocale(QLocale::Russian, QLocale::Russia));
    
    app.setApplicationName("Система контроля целостности файлов");
    app.setApplicationVersion("1.0");
    app.setOrganizationName("FileIntegrityMonitor");
    
    MainWindow window;
    window.show();
    
    return app.exec();
}