#include "database.h"
#include <QDebug>
#include <QDir>
#include <QStandardPaths>

DatabaseManager& DatabaseManager::instance()
{
    static DatabaseManager _instance;
    return _instance;
}

DatabaseManager::DatabaseManager()
    : currentUserId(-1)
{
}

void DatabaseManager::setCurrentUserId(int id) {
    currentUserId = id;
}

int DatabaseManager::getCurrentUserId() const {
    return currentUserId;
}

DatabaseManager::~DatabaseManager()
{
    if (db.isOpen()) {
        db.close();
    }
}

bool DatabaseManager::initializeDatabase()
{
    if (QSqlDatabase::contains("qt_sql_default_connection")) {
        db = QSqlDatabase::database("qt_sql_default_connection");
    } else {
        db = QSqlDatabase::addDatabase("QSQLITE");
    }

    // Luu db vao thu muc config cua he thong cho an toan va dung chung, hoac luu tai current dir
    QString dbPath = "app_data.db";
    db.setDatabaseName(dbPath);

    if (!db.open()) {
        qDebug() << "Error: Could not open database:" << db.lastError().text();
        return false;
    }

    QSqlQuery query;
    // Create Users table
    query.exec("CREATE TABLE IF NOT EXISTS users ("
               "id INTEGER PRIMARY KEY AUTOINCREMENT, "
               "username TEXT UNIQUE NOT NULL, "
               "password TEXT NOT NULL)");

    // Create Devices table
    query.exec("CREATE TABLE IF NOT EXISTS devices ("
               "id INTEGER PRIMARY KEY AUTOINCREMENT, "
               "name TEXT NOT NULL, "
               "type TEXT, "
               "description TEXT)");

    // Create Alarms Table
    query.exec("CREATE TABLE IF NOT EXISTS alarms ("
               "id INTEGER PRIMARY KEY AUTOINCREMENT, "
               "type TEXT, "
               "time TEXT)");

    // Migration: thêm cột topic_prefix và is_active nếu DB cũ chưa có
    // SQLite tự bỏ qua lỗi nếu cột đã tồn tại
    query.exec("ALTER TABLE devices ADD COLUMN topic_prefix TEXT DEFAULT 'sensor/fire_alarm'");
    query.exec("ALTER TABLE devices ADD COLUMN is_active INTEGER DEFAULT 1");
    query.exec("ALTER TABLE devices ADD COLUMN user_id INTEGER DEFAULT 1");

    // Add default admin if users table is empty
    query.exec("SELECT COUNT(*) FROM users");
    if (query.next() && query.value(0).toInt() == 0) {
        addUser("admin", "1234");
    }

    return true;
}

bool DatabaseManager::addUser(const QString& username, const QString& password)
{
    QSqlQuery query;
    query.prepare("INSERT INTO users (username, password) VALUES (:username, :password)");
    query.bindValue(":username", username);
    query.bindValue(":password", password);
    return query.exec();
}

bool DatabaseManager::updateUser(int id, const QString& username, const QString& password)
{
    QSqlQuery query;
    query.prepare("UPDATE users SET username = :username, password = :password WHERE id = :id");
    query.bindValue(":username", username);
    query.bindValue(":password", password);
    query.bindValue(":id", id);
    return query.exec();
}

bool DatabaseManager::deleteUser(int id)
{
    QSqlQuery query;
    query.prepare("DELETE FROM users WHERE id = :id");
    query.bindValue(":id", id);
    return query.exec();
}

QList<User> DatabaseManager::getAllUsers()
{
    QList<User> users;
    QSqlQuery query("SELECT id, username, password FROM users");
    while (query.next()) {
        User u;
        u.id = query.value(0).toInt();
        u.username = query.value(1).toString();
        u.password = query.value(2).toString();
        users.append(u);
    }
    return users;
}

int DatabaseManager::authenticate(const QString& username, const QString& password)
{
    QSqlQuery query;
    query.prepare("SELECT id FROM users WHERE username = :username AND password = :password");
    query.bindValue(":username", username);
    query.bindValue(":password", password);
    if (query.exec() && query.next()) {
        return query.value(0).toInt();
    }
    return -1;
}

bool DatabaseManager::addDevice(const QString& name, const QString& type, const QString& description, const QString& topicPrefix, bool isActive)
{
    QSqlQuery query;
    query.prepare("INSERT INTO devices (name, type, description, topic_prefix, is_active, user_id) "
                  "VALUES (:name, :type, :description, :topicPrefix, :isActive, :userId)");
    query.bindValue(":name", name);
    query.bindValue(":type", type);
    query.bindValue(":description", description);
    query.bindValue(":topicPrefix", topicPrefix);
    query.bindValue(":isActive", isActive ? 1 : 0);
    query.bindValue(":userId", currentUserId);
    return query.exec();
}

bool DatabaseManager::deleteDevice(int id)
{
    QSqlQuery query;
    query.prepare("DELETE FROM devices WHERE id = :id AND user_id = :userId");
    query.bindValue(":id", id);
    query.bindValue(":userId", currentUserId);
    return query.exec();
}

QList<Device> DatabaseManager::getAllDevices()
{
    QList<Device> devices;
    QSqlQuery query;
    query.prepare("SELECT id, name, type, description, topic_prefix, is_active FROM devices WHERE user_id = :userId");
    query.bindValue(":userId", currentUserId);
    if (query.exec()) {
        while (query.next()) {
            Device d;
            d.id          = query.value(0).toInt();
            d.name        = query.value(1).toString();
            d.type        = query.value(2).toString();
            d.description = query.value(3).toString();
            d.topicPrefix = query.value(4).toString();
            d.isActive    = query.value(5).toInt() == 1;
            devices.append(d);
        }
    }
    return devices;
}

QList<Device> DatabaseManager::getActiveDevices()
{
    QList<Device> devices;
    QSqlQuery query;
    query.prepare("SELECT id, name, type, description, topic_prefix, is_active FROM devices WHERE is_active = 1 AND user_id = :userId");
    query.bindValue(":userId", currentUserId);
    if (query.exec()) {
        while (query.next()) {
            Device d;
            d.id          = query.value(0).toInt();
            d.name        = query.value(1).toString();
            d.type        = query.value(2).toString();
            d.description = query.value(3).toString();
            d.topicPrefix = query.value(4).toString();
            d.isActive    = true;
            devices.append(d);
        }
    }
    return devices;
}

bool DatabaseManager::hasActiveDevices()
{
    QSqlQuery query;
    query.prepare("SELECT COUNT(*) FROM devices WHERE is_active = 1 AND user_id = :userId");
    query.bindValue(":userId", currentUserId);
    if (query.exec() && query.next()) {
        return query.value(0).toInt() > 0;
    }
    return false;
}

bool DatabaseManager::setDeviceActive(int id, bool active)
{
    QSqlQuery query;
    query.prepare("UPDATE devices SET is_active = :active WHERE id = :id AND user_id = :userId");
    query.bindValue(":active", active ? 1 : 0);
    query.bindValue(":id", id);
    query.bindValue(":userId", currentUserId);
    return query.exec();
}

bool DatabaseManager::addAlarm(const QString& type, const QString& time)
{
    QSqlQuery query;
    query.prepare("INSERT INTO alarms (type, time) VALUES (:type, :time)");
    query.bindValue(":type", type);
    query.bindValue(":time", time);
    return query.exec();
}

QList<AlarmRecord> DatabaseManager::getAllAlarms()
{
    QList<AlarmRecord> alarms;
    QSqlQuery query("SELECT id, type, time FROM alarms ORDER BY id DESC");
    while (query.next()) {
        AlarmRecord record;
        record.id = query.value(0).toInt();
        record.type = query.value(1).toString();
        record.time = query.value(2).toString();
        alarms.append(record);
    }
    return alarms;
}

bool DatabaseManager::clearAlarms()
{
    QSqlQuery query;
    return query.exec("DELETE FROM alarms");
}
