#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QFileDialog>
#include <QMessageBox>
#include <QSqlQuery>
#include <QSqlError>
#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QDateTime>
#include <QDirIterator>
#include <QFuture>
#include <QtConcurrent>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , fileWatcher(new QFileSystemWatcher(this))
    , progressDialog(nullptr)
{
    ui->setupUi(this);
    
    // Debug
    qDebug() << "=== PROGRAM INITIALIZATION ===";
    
    // Initialize database
    initializeDatabase();
    
    // Load data
    loadMonitoredDirectories();
    loadMonitoredFiles();
    
    // Setup file watcher
    setupFileWatcher();
    
    // Setup UI
    ui->statusBar->showMessage("Ready to work");
    
    qDebug() << "=== INITIALIZATION COMPLETED ===";
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::initializeDatabase()
{
    database = QSqlDatabase::addDatabase("QSQLITE");
    database.setDatabaseName("file_integrity.db");
    
    if (!database.open()) {
        QMessageBox::critical(this, "Error", "Failed to open database: " + database.lastError().text());
        return;
    }
    
    // Create tables
    QSqlQuery query;
    
    // Monitored directories table
    query.exec("CREATE TABLE IF NOT EXISTS monitored_directories ("
               "id INTEGER PRIMARY KEY AUTOINCREMENT, "
               "path TEXT UNIQUE NOT NULL, "
               "added_date TIMESTAMP DEFAULT CURRENT_TIMESTAMP)");
    
    // File info table
    query.exec("CREATE TABLE IF NOT EXISTS file_info ("
               "id INTEGER PRIMARY KEY AUTOINCREMENT, "
               "file_path TEXT UNIQUE NOT NULL, "
               "file_size INTEGER NOT NULL, "
               "file_hash TEXT NOT NULL, "
               "last_modified INTEGER NOT NULL, "
               "first_seen TIMESTAMP DEFAULT CURRENT_TIMESTAMP, "
               "last_checked TIMESTAMP DEFAULT CURRENT_TIMESTAMP)");
    
    // Change history table
    query.exec("CREATE TABLE IF NOT EXISTS change_history ("
               "id INTEGER PRIMARY KEY AUTOINCREMENT, "
               "file_path TEXT NOT NULL, "
               "change_type TEXT NOT NULL, "
               "old_hash TEXT, "
               "new_hash TEXT, "
               "change_time TIMESTAMP DEFAULT CURRENT_TIMESTAMP)");
    
    // Integrity checks table
    query.exec("CREATE TABLE IF NOT EXISTS integrity_checks ("
               "id INTEGER PRIMARY KEY AUTOINCREMENT, "
               "check_time TIMESTAMP DEFAULT CURRENT_TIMESTAMP, "
               "total_files INTEGER, "
               "changed_files INTEGER, "
               "new_files INTEGER, "
               "deleted_files INTEGER)");
}

void MainWindow::loadMonitoredDirectories()
{
    ui->monitoredDirectoriesList->clear();
    
    QSqlQuery query("SELECT path FROM monitored_directories ORDER BY added_date DESC");
    while (query.next()) {
        QString path = query.value(0).toString();
        ui->monitoredDirectoriesList->addItem(path);
    }
}

void MainWindow::checkDatabase()
{
    qDebug() << "=== DATABASE CHECK ===";
    qDebug() << "Database is open:" << database.isOpen();
    qDebug() << "Database name:" << database.databaseName();
    
    QSqlQuery query("SELECT name FROM sqlite_master WHERE type='table'");
    while (query.next()) {
        QString tableName = query.value(0).toString();
        qDebug() << "Table:" << tableName;
        
        QSqlQuery countQuery("SELECT COUNT(*) FROM " + tableName);
        if (countQuery.next()) {
            qDebug() << "  Records:" << countQuery.value(0).toInt();
        }
    }
    qDebug() << "=== CHECK COMPLETED ===";
}

void MainWindow::loadMonitoredFiles()
{
    // Clear table
    ui->monitoredFilesTree->clear();
    
    // Set headers (if not set)
    QStringList headers;
    headers << "File Path" << "Size" << "Last Modified" << "Status";
    ui->monitoredFilesTree->setHeaderLabels(headers);
    
    QSqlQuery query("SELECT file_path, file_size, last_modified FROM file_info ORDER BY file_path");
    int count = 0;
    
    while (query.next()) {
        QString filePath = query.value(0).toString();
        qint64 fileSize = query.value(1).toLongLong();
        qint64 lastModified = query.value(2).toLongLong();
        
        QTreeWidgetItem *item = new QTreeWidgetItem(ui->monitoredFilesTree);
        item->setText(0, filePath);
        item->setText(1, QString::number(fileSize) + " bytes");
        item->setText(2, QDateTime::fromSecsSinceEpoch(lastModified).toString("yyyy-MM-dd HH:mm:ss"));
        
        // Check if file exists
        if (!QFile::exists(filePath)) {
            item->setForeground(0, QBrush(Qt::red));
            item->setText(3, "DELETED");
        } else {
            item->setForeground(0, QBrush(Qt::green));
            item->setText(3, "OK");
        }
        
        count++;
    }
    
    // Update status
    if (count == 0) {
        QTreeWidgetItem *item = new QTreeWidgetItem(ui->monitoredFilesTree);
        item->setText(0, "No files found. Click 'Scan Files'");
        item->setForeground(0, QBrush(Qt::gray));
    }
}

void MainWindow::setupFileWatcher()
{
    // Add monitored directories to watcher
    QSqlQuery query("SELECT path FROM monitored_directories");
    while (query.next()) {
        QString path = query.value(0).toString();
        fileWatcher->addPath(path);
    }
    
    // Connect change signals
    connect(fileWatcher, &QFileSystemWatcher::fileChanged, this, [this](const QString &path) {
        showStatusMessage("File changed: " + path);
    });
    
    connect(fileWatcher, &QFileSystemWatcher::directoryChanged, this, [this](const QString &path) {
        showStatusMessage("Directory changed: " + path);
    });
}

void MainWindow::on_addDirectoryButton_clicked()
{
    QString directory = QFileDialog::getExistingDirectory(this, "Select directory to monitor");
    
    if (!directory.isEmpty()) {
        if (addDirectoryToMonitor(directory)) {
            loadMonitoredDirectories();
            setupFileWatcher();
            showStatusMessage("Directory added: " + directory);
        }
    }
}

void MainWindow::on_removeDirectoryButton_clicked()
{
    QListWidgetItem *item = ui->monitoredDirectoriesList->currentItem();
    if (!item) {
        QMessageBox::warning(this, "Warning", "Select directory to remove");
        return;
    }
    
    QString directory = item->text();
    
    if (QMessageBox::question(this, "Confirmation", 
        "Remove directory '" + directory + "' from monitoring?") == QMessageBox::Yes) {
        
        if (removeDirectoryFromMonitor(directory)) {
            loadMonitoredDirectories();
            loadMonitoredFiles();
            setupFileWatcher();
            showStatusMessage("Directory removed: " + directory);
        }
    }
}

bool MainWindow::addDirectoryToMonitor(const QString &directoryPath)
{
    QSqlQuery query;
    query.prepare("INSERT OR IGNORE INTO monitored_directories (path) VALUES (?)");
    query.addBindValue(directoryPath);
    
    return query.exec();
}

bool MainWindow::removeDirectoryFromMonitor(const QString &directoryPath)
{
    QSqlQuery query;
    
    // Remove directory from monitored list
    query.prepare("DELETE FROM monitored_directories WHERE path = ?");
    query.addBindValue(directoryPath);
    
    if (!query.exec()) {
        return false;
    }
    
    // Remove files of this directory from file_info
    query.prepare("DELETE FROM file_info WHERE file_path LIKE ?");
    query.addBindValue(directoryPath + "%");
    
    return query.exec();
}

void MainWindow::on_scanButton_clicked()
{
    qDebug() << "=== 'SCAN FILES' BUTTON CLICKED ===";
    
    progressDialog = new QProgressDialog("Scanning files...", "Cancel", 0, 100, this);
    progressDialog->setWindowModality(Qt::WindowModal);
    progressDialog->show();
    
    // Debug info
    qDebug() << "Progress bar created";
    
    // Without threads - just scan
    QSqlQuery query("SELECT path FROM monitored_directories");
    int totalDirs = 0;
    
    // First count directories
    QSqlQuery countQuery("SELECT COUNT(*) FROM monitored_directories");
    if (countQuery.next()) {
        totalDirs = countQuery.value(0).toInt();
        qDebug() << "Found monitored directories:" << totalDirs;
    } else {
        qDebug() << "Failed to count directories!";
    }
    
    query.exec("SELECT path FROM monitored_directories");
    int currentDir = 0;
    
    while (query.next()) {
        currentDir++;
        QString directory = query.value(0).toString();
        qDebug() << "Scanning directory" << currentDir << "of" << totalDirs << ":" << directory;
        
        // Update progress
        int progress = (currentDir * 100) / (totalDirs > 0 ? totalDirs : 1);
        updateProgress(progress, 100);
        
        scanDirectory(directory);
        
        if (progressDialog && progressDialog->wasCanceled()) {
            qDebug() << "Scan canceled by user";
            break;
        }
        
        // Process events to prevent UI freeze
        QApplication::processEvents();
    }
    
    qDebug() << "Scan completed. Processed directories:" << currentDir;
    
    scanFinished();
}

void MainWindow::scanDirectory(const QString &directoryPath)
{
    qDebug() << "  Starting directory scan:" << directoryPath;
    
    QDir directory(directoryPath);
    if (!directory.exists()) {
        qDebug() << "  ERROR: Directory does not exist:" << directoryPath;
        return;
    }
    
    // Convert path for Windows if needed
    QString actualPath = directoryPath;
    if (directoryPath.startsWith("C:/")) {
        // Path already in correct format
    } else if (directoryPath.startsWith("/c/")) {
        actualPath = "C:" + directoryPath.mid(2);
    }
    
    qDebug() << "  Using path:" << actualPath;
    
    QDir dir(actualPath);
    if (!dir.exists()) {
        qDebug() << "  ERROR: Directory does not exist after conversion:" << actualPath;
        return;
    }
    
    QDirIterator it(actualPath, QDir::Files, QDirIterator::Subdirectories);
    QList<QString> files;
    
    while (it.hasNext()) {
        files.append(it.next());
    }
    
    qDebug() << "  Files found in directory:" << files.size();
    
    if (files.isEmpty()) {
        qDebug() << "  WARNING: No files in directory";
        return;
    }
    
    int totalFiles = files.size();
    int currentFile = 0;
    int addedFiles = 0;
    
    for (const QString &filePath : files) {
        currentFile++;
        
        // Skip too long paths
        if (filePath.length() > 500) {
            qDebug() << "    Skipping too long path:" << filePath.left(50) << "...";
            continue;
        }
        
        qDebug() << "    Processing file" << currentFile << "of" << totalFiles << ":" << filePath;
        
        QString hash = calculateFileHash(filePath);
        if (!hash.isEmpty()) {
            qDebug() << "      Hash calculated:" << hash.left(20) << "...";
            
            QFileInfo fileInfo(filePath);
            if (fileInfo.exists()) {
                // Update database
                QSqlQuery query;
                query.prepare("INSERT OR REPLACE INTO file_info "
                              "(file_path, file_size, file_hash, last_modified) "
                              "VALUES (?, ?, ?, ?)");
                query.addBindValue(filePath);
                query.addBindValue(fileInfo.size());
                query.addBindValue(hash);
                query.addBindValue(fileInfo.lastModified().toSecsSinceEpoch());
                
                if (query.exec()) {
                    addedFiles++;
                    qDebug() << "      File added to database";
                } else {
                    qDebug() << "      ERROR adding to DB:" << query.lastError().text();
                }
            } else {
                qDebug() << "      ERROR: File does not exist:" << filePath;
            }
        } else {
            qDebug() << "      ERROR: Failed to calculate hash";
        }
        
        // Update progress every 10 files
        if (currentFile % 10 == 0) {
            int progress = (currentFile * 100) / totalFiles;
            QMetaObject::invokeMethod(this, "updateProgress", 
                                     Qt::QueuedConnection,
                                     Q_ARG(int, progress), 
                                     Q_ARG(int, 100));
            QApplication::processEvents();
        }
    }
    
    qDebug() << "  Directory scanned. Files added:" << addedFiles << "of" << totalFiles;
}

QString MainWindow::calculateFileHash(const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        qDebug() << "      Failed to open file for reading:" << file.errorString();
        return QString();
    }
    
    QCryptographicHash hash(QCryptographicHash::Sha256);
    
    // Read file in blocks
    const qint64 bufferSize = 8192;
    char buffer[bufferSize];
    qint64 bytesRead;
    
    while ((bytesRead = file.read(buffer, bufferSize)) > 0) {
        // Используем QByteArrayView для совместимости с Qt 6
        #if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
            hash.addData(QByteArrayView(buffer, static_cast<int>(bytesRead)));
        #else
            // Для Qt 5 используем старый метод
            hash.addData(buffer, static_cast<int>(bytesRead));
        #endif
    }
    
    file.close();
    
    if (file.error() != QFile::NoError) {
        qDebug() << "      File read error:" << file.errorString();
        return QString();
    }
    
    return hash.result().toHex();
}

void MainWindow::updateFileInfoInDatabase(const QString &filePath, const QString &hash)
{
    QFileInfo fileInfo(filePath);
    
    QSqlQuery query;
    query.prepare("INSERT OR REPLACE INTO file_info "
                  "(file_path, file_size, file_hash, last_modified) "
                  "VALUES (?, ?, ?, ?)");
    query.addBindValue(filePath);
    query.addBindValue(fileInfo.size());
    query.addBindValue(hash);
    query.addBindValue(fileInfo.lastModified().toSecsSinceEpoch());
    
    query.exec();
}

void MainWindow::updateProgress(int value, int maximum)
{
    if (progressDialog) {
        progressDialog->setMaximum(maximum);
        progressDialog->setValue(value);
    }
}

void MainWindow::scanFinished()
{
    if (progressDialog) {
        progressDialog->close();
        delete progressDialog;
        progressDialog = nullptr;
    }
    
    // Explicit file list update
    loadMonitoredFiles();
    
    // Update status
    ui->statusBar->showMessage("Scan completed. Files: " + 
                               QString::number(ui->monitoredFilesTree->topLevelItemCount()));
    
    // Force redraw
    ui->monitoredFilesTree->viewport()->update();
    
    // Console output for debug
    qDebug() << "Scan completed. Files loaded:" << ui->monitoredFilesTree->topLevelItemCount();
}

void MainWindow::on_checkButton_clicked()
{
    progressDialog = new QProgressDialog("Checking file integrity...", "Cancel", 0, 100, this);
    progressDialog->setWindowModality(Qt::WindowModal);
    progressDialog->show();
    
    // Without threads
    updateProgress(0, 100);
    checkIntegrity();
    updateProgress(100, 100);
    
    checkFinished();
}

void MainWindow::checkIntegrity()
{
    // Use main database connection
    if (!database.isOpen()) {
        qDebug() << "Database is not open!";
        return;
    }
    
    QSqlQuery query("SELECT file_path, file_hash FROM file_info", database);
    
    int totalFiles = 0;
    int changedFiles = 0;
    int deletedFiles = 0;
    
    QSqlQuery countQuery("SELECT COUNT(*) FROM file_info", database);
    if (countQuery.next()) {
        totalFiles = countQuery.value(0).toInt();
    }
    
    query.exec("SELECT file_path, file_hash FROM file_info");
    int currentFile = 0;
    
    while (query.next()) {
        currentFile++;
        QString filePath = query.value(0).toString();
        QString storedHash = query.value(1).toString();
        
        // Update progress
        int progress = (currentFile * 100) / (totalFiles > 0 ? totalFiles : 1);
        updateProgress(progress, 100);
        
        if (!QFile::exists(filePath)) {
            deletedFiles++;
            addToHistory(filePath, "DELETED", storedHash);
            
            QSqlQuery deleteQuery(database);
            deleteQuery.prepare("DELETE FROM file_info WHERE file_path = ?");
            deleteQuery.addBindValue(filePath);
            deleteQuery.exec();
            
            continue;
        }
        
        QString currentHash = calculateFileHash(filePath);
        if (currentHash.isEmpty()) {
            continue;
        }
        
        if (currentHash != storedHash) {
            changedFiles++;
            addToHistory(filePath, "MODIFIED", storedHash, currentHash);
            
            QFileInfo fileInfo(filePath);
            QSqlQuery updateQuery(database);
            updateQuery.prepare("UPDATE file_info SET file_hash = ?, file_size = ?, "
                               "last_modified = ?, last_checked = CURRENT_TIMESTAMP "
                               "WHERE file_path = ?");
            updateQuery.addBindValue(currentHash);
            updateQuery.addBindValue(fileInfo.size());
            updateQuery.addBindValue(fileInfo.lastModified().toSecsSinceEpoch());
            updateQuery.addBindValue(filePath);
            updateQuery.exec();
        }
        
        if (progressDialog && progressDialog->wasCanceled()) {
            break;
        }
        
        QApplication::processEvents();
    }
    
    // Save results
    QSqlQuery resultQuery(database);
    resultQuery.prepare("INSERT INTO integrity_checks "
                       "(total_files, changed_files, deleted_files) "
                       "VALUES (?, ?, ?)");
    resultQuery.addBindValue(totalFiles);
    resultQuery.addBindValue(changedFiles);
    resultQuery.addBindValue(deletedFiles);
    resultQuery.exec();
    
    // Update UI
    ui->resultsTextEdit->append(QString("Integrity check completed:\n"
                                      "Total files: %1\n"
                                      "Changed: %2\n"
                                      "Deleted: %3\n"
                                      "Time: %4\n")
                               .arg(totalFiles)
                               .arg(changedFiles)
                               .arg(deletedFiles)
                               .arg(QDateTime::currentDateTime().toString()));
}

void MainWindow::addToHistory(const QString &filePath, const QString &changeType, 
                            const QString &oldHash, const QString &newHash)
{
    QSqlQuery query;
    query.prepare("INSERT INTO change_history "
                  "(file_path, change_type, old_hash, new_hash) "
                  "VALUES (?, ?, ?, ?)");
    query.addBindValue(filePath);
    query.addBindValue(changeType);
    query.addBindValue(oldHash);
    query.addBindValue(newHash);
    query.exec();
    
    // Update UI
    QMetaObject::invokeMethod(this, [this, filePath, changeType]() {
        ui->resultsTextEdit->append(QString("[%1] %2: %3")
                                   .arg(QDateTime::currentDateTime().toString("hh:mm:ss"))
                                   .arg(changeType)
                                   .arg(filePath));
    });
}

void MainWindow::checkFinished()
{
    if (progressDialog) {
        progressDialog->close();
        delete progressDialog;
        progressDialog = nullptr;
    }
    
    loadMonitoredFiles();
    showStatusMessage("Integrity check completed");
}

void MainWindow::on_historyButton_clicked()
{
    ui->resultsTextEdit->clear();
    
    QSqlQuery query("SELECT change_time, file_path, change_type, old_hash, new_hash "
                   "FROM change_history ORDER BY change_time DESC LIMIT 100");
    
    ui->resultsTextEdit->append("Recent changes:\n");
    
    while (query.next()) {
        QString time = query.value(0).toString();
        QString filePath = query.value(1).toString();
        QString changeType = query.value(2).toString();
        
        QString entry = QString("%1 [%2] %3")
                       .arg(time)
                       .arg(changeType)
                       .arg(filePath);
        
        ui->resultsTextEdit->append(entry);
    }
}

void MainWindow::on_clearHistoryButton_clicked()
{
    if (QMessageBox::question(this, "Confirmation", 
        "Clear all change history?") == QMessageBox::Yes) {
        
        QSqlQuery query("DELETE FROM change_history");
        ui->resultsTextEdit->clear();
        showStatusMessage("History cleared");
    }
}

void MainWindow::on_monitoredFilesTree_itemDoubleClicked(QTreeWidgetItem *item, int column)
{
    Q_UNUSED(column)
    
    QString filePath = item->text(0);
    if (QFile::exists(filePath)) {
        QFileInfo fileInfo(filePath);
        
        QSqlQuery query;
        query.prepare("SELECT file_hash, first_seen, last_checked FROM file_info WHERE file_path = ?");
        query.addBindValue(filePath);
        
        if (query.exec() && query.next()) {
            QString hash = query.value(0).toString();
            QString firstSeen = query.value(1).toString();
            QString lastChecked = query.value(2).toString();
            
            QString info = QString("File: %1\n"
                                 "Size: %2 bytes\n"
                                 "Hash (SHA-256): %3\n"
                                 "Created: %4\n"
                                 "Modified: %5\n"
                                 "Added: %6\n"
                                 "Last checked: %7")
                         .arg(filePath)
                         .arg(fileInfo.size())
                         .arg(hash)
                         .arg(fileInfo.birthTime().toString())
                         .arg(fileInfo.lastModified().toString())
                         .arg(firstSeen)
                         .arg(lastChecked);
            
            QMessageBox::information(this, "File Information", info);
        }
    }
}

void MainWindow::showStatusMessage(const QString &message, int timeout)
{
    ui->statusBar->showMessage(message, timeout);
}