#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QDebug>
#include <QTreeWidgetItem>
#include <QProgressDialog>
#include <QFileSystemWatcher>

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void on_addDirectoryButton_clicked();
    void on_removeDirectoryButton_clicked();
    void on_scanButton_clicked();
    void on_checkButton_clicked();
    void on_historyButton_clicked();
    void on_clearHistoryButton_clicked();
    void on_monitoredFilesTree_itemDoubleClicked(QTreeWidgetItem *item, int column);
    
    void updateProgress(int value, int maximum);
    void scanFinished();
    void checkFinished();

private:
    Ui::MainWindow *ui;
    QFileSystemWatcher *fileWatcher;
    QSqlDatabase database;
    QProgressDialog *progressDialog;
    
    void checkDatabase();
    void initializeDatabase();
    void loadMonitoredDirectories();
    void loadMonitoredFiles();
    void setupFileWatcher();
    
    bool addDirectoryToMonitor(const QString &directoryPath);
    bool removeDirectoryFromMonitor(const QString &directoryPath);
    void scanDirectory(const QString &directoryPath);
    void checkIntegrity();
    
    QString calculateFileHash(const QString &filePath);
    void updateFileInfoInDatabase(const QString &filePath, const QString &hash);
    void addToHistory(const QString &filePath, const QString &changeType, 
                     const QString &oldHash = "", const QString &newHash = "");
    
    void showStatusMessage(const QString &message, int timeout = 5000);
};

#endif // MAINWINDOW_H