#include "login.h"
#include "ui_logindialog.h"
#include "database.h"
#include <QMessageBox>
#include <QInputDialog>

LoginDialog::LoginDialog(QWidget *parent) : QDialog(parent), ui(new Ui::LoginDialog)
{
    ui->setupUi(this);
    
    // Initialize DB
    DatabaseManager::instance().initializeDatabase();

    // Default to login page
    ui->stackedWidget->setCurrentIndex(0);

    loadUsers();
}

LoginDialog::~LoginDialog()
{
    delete ui;
}

QString LoginDialog::username() const { return ui->usernameLineEdit->text(); }
QString LoginDialog::password() const { return ui->passwordLineEdit->text(); }

void LoginDialog::on_loginButton_clicked()
{
    const QString user = ui->usernameLineEdit->text();
    const QString pass = ui->passwordLineEdit->text();
    
    int userId = DatabaseManager::instance().authenticate(user, pass);
    if (userId != -1) {
        DatabaseManager::instance().setCurrentUserId(userId);
        if (user == "admin") {
            // Admin can manage users before entering app
            ui->stackedWidget->setCurrentIndex(2);
        } else {
            accept(); // Normal user enters app
        }
    } else {
        QMessageBox::warning(this, tr("Login failed"), tr("Sai tên đăng nhập hoặc mật khẩu"));
    }
}

void LoginDialog::on_registerSwitchButton_clicked()
{
    ui->stackedWidget->setCurrentIndex(1);
}

void LoginDialog::on_backToLoginButton_clicked()
{
    ui->stackedWidget->setCurrentIndex(0);
}

// removed adminLoginButton

void LoginDialog::on_registerButton_clicked()
{
    const QString user = ui->regUsernameLineEdit->text();
    const QString pass = ui->regPasswordLineEdit->text();
    
    if (user.isEmpty() || pass.isEmpty()) {
        QMessageBox::warning(this, tr("Lỗi"), tr("Vui lòng nhập tên đăng nhập và mật khẩu để đăng ký."));
        return;
    }
    
    if (DatabaseManager::instance().addUser(user, pass)) {
        QMessageBox::information(this, tr("Đăng ký thành công"), tr("Tạo tài khoản thành công! Bây giờ bạn có thể đăng nhập."));
        ui->stackedWidget->setCurrentIndex(0); // go back to login
        ui->usernameLineEdit->setText(user);
        ui->passwordLineEdit->clear();
        loadUsers();
    } else {
        QMessageBox::warning(this, tr("Đăng ký thất bại"), tr("Tên đăng nhập đã tồn tại, vui lòng chọn tên khác."));
    }
}

void LoginDialog::on_cancelButton_clicked()
{
    // Đây giờ là nút "Đăng xuất" của admin
    DatabaseManager::instance().setCurrentUserId(-1);
    ui->passwordLineEdit->clear();
    ui->usernameLineEdit->clear();
    ui->stackedWidget->setCurrentIndex(0); // quay về trang đăng nhập
}

void LoginDialog::loadUsers()
{
    ui->userTableWidget->setRowCount(0);
    QList<User> users = DatabaseManager::instance().getAllUsers();
    
    for (int i = 0; i < users.size(); ++i) {
        ui->userTableWidget->insertRow(i);
        ui->userTableWidget->setItem(i, 0, new QTableWidgetItem(QString::number(users[i].id)));
        ui->userTableWidget->setItem(i, 1, new QTableWidgetItem(users[i].username));
        ui->userTableWidget->setItem(i, 2, new QTableWidgetItem("********")); // hide real password in list
    }
}

void LoginDialog::on_addUserButton_clicked()
{
    bool ok;
    QString username = QInputDialog::getText(this, tr("Thêm người dùng"), tr("Tên đăng nhập:"), QLineEdit::Normal, "", &ok);
    if (ok && !username.isEmpty()) {
        QString password = QInputDialog::getText(this, tr("Thêm người dùng"), tr("Mật khẩu:"), QLineEdit::Password, "", &ok);
        if (ok && !password.isEmpty()) {
            if (DatabaseManager::instance().addUser(username, password)) {
                QMessageBox::information(this, tr("Thành công"), tr("Thêm người dùng thành công!"));
                loadUsers();
            } else {
                QMessageBox::warning(this, tr("Lỗi"), tr("Không thể thêm người dùng (có thể trùng tên)."));
            }
        }
    }
}

void LoginDialog::on_editUserButton_clicked()
{
    int currentRow = ui->userTableWidget->currentRow();
    if (currentRow < 0) {
        QMessageBox::warning(this, tr("Lỗi"), tr("Vui lòng chọn một người dùng để sửa."));
        return;
    }
    
    int id = ui->userTableWidget->item(currentRow, 0)->text().toInt();
    QString oldUsername = ui->userTableWidget->item(currentRow, 1)->text();
    
    bool ok;
    QString newUsername = QInputDialog::getText(this, tr("Sửa người dùng"), tr("Tên đăng nhập mới:"), QLineEdit::Normal, oldUsername, &ok);
    if (ok && !newUsername.isEmpty()) {
        QString newPassword = QInputDialog::getText(this, tr("Sửa người dùng"), tr("Mật khẩu mới:"), QLineEdit::Password, "", &ok);
        if (ok && !newPassword.isEmpty()) {
            if (DatabaseManager::instance().updateUser(id, newUsername, newPassword)) {
                QMessageBox::information(this, tr("Thành công"), tr("Cập nhật thành công!"));
                loadUsers();
            } else {
                QMessageBox::warning(this, tr("Lỗi"), tr("Không thể cập nhật người dùng."));
            }
        }
    }
}

void LoginDialog::on_deleteUserButton_clicked()
{
    int currentRow = ui->userTableWidget->currentRow();
    if (currentRow < 0) {
        QMessageBox::warning(this, tr("Lỗi"), tr("Vui lòng chọn một người dùng để xóa."));
        return;
    }
    
    int id = ui->userTableWidget->item(currentRow, 0)->text().toInt();
    QString username = ui->userTableWidget->item(currentRow, 1)->text();
    
    if (username == "admin") {
        QMessageBox::warning(this, tr("Lỗi"), tr("Không thể xóa tài khoản admin mặc định!"));
        return;
    }
    
    QMessageBox::StandardButton reply = QMessageBox::question(this, tr("Xác nhận xóa"), tr("Bạn có chắc muốn xóa người dùng '%1'?").arg(username), QMessageBox::Yes|QMessageBox::No);
    if (reply == QMessageBox::Yes) {
        if (DatabaseManager::instance().deleteUser(id)) {
            QMessageBox::information(this, tr("Thành công"), tr("Đã xóa người dùng."));
            loadUsers();
        } else {
            QMessageBox::warning(this, tr("Lỗi"), tr("Không thể xóa người dùng."));
        }
    }
}
