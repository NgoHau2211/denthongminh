#ifndef HISTORYDIALOG_H
#define HISTORYDIALOG_H

#include <QDialog>
#include <QTableWidgetItem>

namespace Ui {
class HistoryDialog;
}

class HistoryDialog : public QDialog
{
    Q_OBJECT

public:
    explicit HistoryDialog(QWidget *parent = nullptr);
    ~HistoryDialog();

private slots:
    void on_closeButton_clicked();
    void on_exportButton_clicked();
    void on_clearButton_clicked();

private:
    Ui::HistoryDialog *ui;
    void loadHistory();
};

#endif // HISTORYDIALOG_H
