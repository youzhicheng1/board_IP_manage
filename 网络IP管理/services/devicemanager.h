#ifndef DEVICEMANAGER_H
#define DEVICEMANAGER_H

#include <QObject>
#include <QList>
#include <QJsonObject>
#include <QJsonArray>
#include "models/deviceinfo.h"

// ======================================================================
//  DeviceManager — 设备列表核心管理（单例）
// ======================================================================
class DeviceManager : public QObject
{
    Q_OBJECT

public:
    static DeviceManager *instance();

    // ---- 数据访问 ----
    const QList<DeviceInfo> &devices() const { return m_devices; }
    int count() const { return m_devices.size(); }
    const DeviceInfo *findById(const QString &deviceId) const;
    int indexById(const QString &deviceId) const;

    // ---- CRUD ----
    void addDevice(const DeviceInfo &device);
    void updateDevice(int index, const DeviceInfo &device);
    void updateDeviceById(const QString &deviceId, const DeviceInfo &device);
    void removeDevice(int index);
    void removeDeviceById(const QString &deviceId);

    // ---- 运行时状态更新（不触发完整刷新） ----
    void updateRuntimeStatus(int index, const RuntimeStatus &status);
    void updateRuntimeStatusById(const QString &deviceId, const RuntimeStatus &status);

    // ---- 持久化 ----
    void setDataFilePath(const QString &path);
    QString dataFilePath() const { return m_dataFilePath; }
    void loadFromFile();
    void saveToFile();

    // ---- JSON 序列化（公开，供导出等功能复用） ----
    static QJsonObject deviceToJson(const DeviceInfo &d);
    static DeviceInfo deviceFromJson(const QJsonObject &obj);

signals:
    void deviceAdded(int index);
    void deviceUpdated(int index);
    void deviceRemoved(int index, const QString &deviceId);
    void runtimeChanged(int index);
    void listReset();

private:
    explicit DeviceManager(QObject *parent = nullptr);
    QList<DeviceInfo> m_devices;
    QString m_dataFilePath;

    static DeviceManager *s_instance;
};

#endif // DEVICEMANAGER_H
