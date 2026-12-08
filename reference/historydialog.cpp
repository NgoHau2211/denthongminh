#include "historydialog.h"
#include "ui_historydialog.h"
#include "database.h"
#include <QFileDialog>
#include <QMessageBox>
#include <QTextStream>
#include <QFile>

HistoryDialog::HistoryDialog(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::HistoryDialog)
{
    ui->setupUi(this);
    
    // Stretch columns
    ui->historyTable->horizontalHeader()->setStretchLastSection(true);
    
    loadHistory();
}

HistoryDialog::~HistoryDialog()
{
    delete ui;
}

void HistoryDialog::loadHistory()
{
    ui->historyTable->setRowCount(0);
    QList<AlarmRecord> alarms = DatabaseManager::instance().getAllAlarms();
    
    for (const AlarmRecord &alarm : alarms) {
        int row = ui->historyTable->rowCount();
        ui->historyTable->insertRow(row);
        
        QTableWidgetItem *idItem = new QTableWidgetItem(QString::number(alarm.id));
        QTableWidgetItem *typeItem = new QTableWidgetItem(alarm.type);
        QTableWidgetItem *timeItem = new QTableWidgetItem(alarm.time);
        
        ui->historyTable->setItem(row, 0, idItem);
        ui->historyTable->setItem(row, 1, typeItem);
        ui->historyTable->setItem(row, 2, timeItem);
    }
}

void HistoryDialog::on_closeButton_clicked()
{
    accept();
}

void HistoryDialog::on_exportButton_clicked()
{
    QString fileName = QFileDialog::getSaveFileName(this, tr("Lưu lịch sử cảnh báo"), "", tr("CSV Files (*.csv);;Text Files (*.txt);;All Files (*)"));
    
    if (fileName.isEmpty())
        return;
        
    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, tr("Lỗi"), tr("Không thể lưu file."));
        return;
    }
    
    QTextStream out(&file);
    out << "ID,Loai canh bao,Thoi gian\n";
    
    QList<AlarmRecord> alarms = DatabaseManager::instance().getAllAlarms();
    for (const AlarmRecord &alarm : alarms) {
        out << alarm.id << "," << alarm.type << "," << alarm.time << "\n";
    }
    
    file.close();
    QMessageBox::information(this, tr("Thành công"), tr("Xuất file thành công!"));
}

void HistoryDialog::on_clearButton_clicked()
{
    if (QMessageBox::question(this, tr("Xác nhận"), tr("Bạn có chắc chắn muốn xóa toàn bộ lịch sử cảnh báo không?")) == QMessageBox::Yes) {
        if (DatabaseManager::instance().clearAlarms()) {
            loadHistory();
            QMessageBox::information(this, tr("Thành công"), tr("Đã xóa lịch sử cảnh báo."));
        } else {
            QMessageBox::warning(this, tr("Lỗi"), tr("Lỗi khi xóa lịch sử."));
        }
    }
}
