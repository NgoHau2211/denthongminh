#ifndef DATABASE_H
#define DATABASE_H

#include <QString>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QVariantList>
#include <QList>

struct User {
    int id;
    QString username;
    QString password;
};

struct Device {
    int id;
    QString name;
    QString type;
    QString description;
    QString topicPrefix;  // ví dụ: "sensor/fire_alarm"
    bool isActive;        // true = đang được theo dõi
};

struct AlarmRecord {
    int id;
    QString type;
    QString time;
};

class DatabaseManager
{
public:
    static DatabaseManager& instance();

    bool initializeDatabase();

    // User CRUD
    bool addUser(const QString& username, const QString& password);
    bool updateUser(int id, const QString& username, const QString& password);
    bool deleteUser(int id);
    QList<User> getAllUsers();
    int authenticate(const QString& username, const QString& password); // Trả về ID hoặc -1

    void setCurrentUserId(int id);
    int getCurrentUserId() const;

    // Device CRUD
    bool addDevice(const QString& name, const QString& type, const QString& description, const QString& topicPrefix = "sensor/fire_alarm", bool isActive = true);
    bool deleteDevice(int id);
    bool setDeviceActive(int id, bool active);
    QList<Device> getAllDevices();
    QList<Device> getActiveDevices();
    bool hasActiveDevices();
    
    // Alarm History
    bool addAlarm(const QString& type, const QString& time);
    QList<AlarmRecord> getAllAlarms();
    bool clearAlarms();

private:
    DatabaseManager();
    ~DatabaseManager();
    
    QSqlDatabase db;
    int currentUserId;
};

#endif // DATABASE_H
