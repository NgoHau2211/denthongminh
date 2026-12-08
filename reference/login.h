#ifndef LOGINDIALOG_H
#define LOGINDIALOG_H

#include <QDialog>

QT_BEGIN_NAMESPACE
namespace Ui { class LoginDialog; }
QT_END_NAMESPACE

class LoginDialog : public QDialog
{
    Q_OBJECT

public:
    explicit LoginDialog(QWidget *parent = nullptr);
    ~LoginDialog();

    QString username() const;
    QString password() const;

private slots:
    void on_loginButton_clicked();
    void on_registerSwitchButton_clicked();
    void on_backToLoginButton_clicked();
    void on_registerButton_clicked();
    void on_cancelButton_clicked();
    void on_addUserButton_clicked();
    void on_editUserButton_clicked();
    void on_deleteUserButton_clicked();
    
    void loadUsers();

private:
    Ui::LoginDialog *ui;
};

#endif // LOGINDIALOG_H
