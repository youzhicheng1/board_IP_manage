#include "devicemanager.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QStandardPaths>

DeviceManager *DeviceManager::s_instance = nullptr;

DeviceManager *DeviceManager::instance()
{
    if (!s_instance)
        s_instance = new DeviceManager();
    return s_instance;
}

DeviceManager::DeviceManager(QObject *parent)
    : QObject(parent)
{
    m_dataFilePath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                     + "/board_configs.json";
}

// ---------- 查找 ----------
const DeviceInfo *DeviceManager::findById(const QString &deviceId) const
{
    for (const auto &d : m_devices) {
        if (d.deviceId == deviceId)
            return &d;
    }
    return nullptr;
}

int DeviceManager::indexById(const QString &deviceId) const
{
    for (int i = 0; i < m_devices.size(); ++i) {
        if (m_devices[i].deviceId == deviceId)
            return i;
    }
    return -1;
}

// ---------- CRUD ----------
void DeviceManager::addDevice(const DeviceInfo &device)
{
    DeviceInfo d = device;
    if (d.deviceId.isEmpty())
        d.deviceId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    d.updatedAt = QDateTime::currentDateTime();
    if (!d.createdAt.isValid())
        d.createdAt = d.updatedAt;

    m_devices.append(d);
    saveToFile();
    emit deviceAdded(m_devices.size() - 1);
}

void DeviceManager::updateDevice(int index, const DeviceInfo &device)
{
    if (index < 0 || index >= m_devices.size())
        return;

    DeviceInfo d = device;
    d.updatedAt = QDateTime::currentDateTime();
    if (!d.createdAt.isValid())
        d.createdAt = m_devices[index].createdAt;

    m_devices[index] = d;
    saveToFile();
    emit deviceUpdated(index);
}

void DeviceManager::updateDeviceById(const QString &deviceId, const DeviceInfo &device)
{
    int idx = indexById(deviceId);
    if (idx >= 0)
        updateDevice(idx, device);
}

void DeviceManager::removeDevice(int index)
{
    if (index < 0 || index >= m_devices.size())
        return;

    QString id = m_devices[index].deviceId;
    m_devices.removeAt(index);
    saveToFile();
    emit deviceRemoved(index, id);
}

void DeviceManager::removeDeviceById(const QString &deviceId)
{
    int idx = indexById(deviceId);
    if (idx >= 0)
        removeDevice(idx);
}

// ---------- 运行时状态更新 ----------
void DeviceManager::updateRuntimeStatus(int index, const RuntimeStatus &status)
{
    if (index < 0 || index >= m_devices.size())
        return;
    m_devices[index].runtime = status;
    m_devices[index].runtime.lastSeen = QDateTime::currentDateTime();
    emit runtimeChanged(index);
}

void DeviceManager::updateRuntimeStatusById(const QString &deviceId, const RuntimeStatus &status)
{
    int idx = indexById(deviceId);
    if (idx >= 0)
        updateRuntimeStatus(idx, status);
}

// ---------- 持久化 ----------
void DeviceManager::setDataFilePath(const QString &path)
{
    m_dataFilePath = path;
}

QJsonObject DeviceManager::deviceToJson(const DeviceInfo &d)
{
    QJsonObject obj;
    obj["deviceId"]       = d.deviceId;
    obj["name"]           = d.name;
    obj["deviceType"]     = d.deviceType;
    obj["connectionType"] = static_cast<int>(d.connectionType);
    obj["connectionTarget"] = d.connectionTarget;

    // 硬件
    QJsonObject hw;
    hw["model"]        = d.hardware.model;
    hw["chipArch"]     = d.hardware.chipArch;
    hw["compatible"]   = d.hardware.compatible;
    hw["macAddress"]   = d.hardware.macAddress;
    hw["serialNumber"] = d.hardware.serialNumber;
    hw["cpuCores"]     = d.hardware.cpuCores;
    hw["totalMemoryMB"] = d.hardware.totalMemoryMB;
    hw["totalStorageGB"] = d.hardware.totalStorageGB;
    obj["hardware"] = hw;

    // 网络（兼容旧字段名）
    QJsonObject net;
    net["ipAddress"]    = d.network.ipAddress;
    net["subnetMask"]   = d.network.subnetMask;
    net["gateway"]      = d.network.gateway;
    net["dns"]          = d.network.dns;
    net["macAddress"]   = d.network.macAddress;
    net["interfaceName"] = d.network.interfaceName;
    obj["network"] = net;

    // 运行时（不持久化，仅存 lastSeen）
    obj["lastSeen"] = d.runtime.lastSeen.toString(Qt::ISODate);

    // 备注和自定义字段
    obj["notes"] = d.notes;
    QJsonArray customArr;
    for (const auto &cf : d.customFields) {
        QJsonObject cfObj;
        cfObj["key"]   = cf.key;
        cfObj["value"] = cf.value;
        customArr.append(cfObj);
    }
    obj["customFields"] = customArr;

    // 时间戳
    obj["createdAt"] = d.createdAt.toString(Qt::ISODate);
    obj["updatedAt"] = d.updatedAt.toString(Qt::ISODate);

    return obj;
}

DeviceInfo DeviceManager::deviceFromJson(const QJsonObject &obj)
{
    DeviceInfo d;
    d.deviceId         = obj["deviceId"].toString();
    d.name             = obj["name"].toString();
    d.deviceType       = obj["deviceType"].toString();
    d.connectionType   = static_cast<ConnectionType>(obj["connectionType"].toInt());
    d.connectionTarget = obj["connectionTarget"].toString();

    // 硬件
    QJsonObject hw = obj["hardware"].toObject();
    d.hardware.model         = hw["model"].toString();
    d.hardware.chipArch      = hw["chipArch"].toString();
    d.hardware.compatible    = hw["compatible"].toString();
    d.hardware.macAddress    = hw["macAddress"].toString();
    d.hardware.serialNumber  = hw["serialNumber"].toString();
    d.hardware.cpuCores      = hw["cpuCores"].toInt();
    d.hardware.totalMemoryMB = hw["totalMemoryMB"].toInt();
    d.hardware.totalStorageGB = hw["totalStorageGB"].toInt();

    // 网络（兼容旧字段：ipAddress / subnetMask / gateway / dns）
    QJsonObject net = obj["network"].toObject();
    d.network.ipAddress     = net.value("ipAddress").toString();
    d.network.subnetMask    = net.value("subnetMask").toString();
    d.network.gateway       = net.value("gateway").toString();
    d.network.dns           = net.value("dns").toString();
    d.network.macAddress    = net.value("macAddress").toString();
    d.network.interfaceName = net.value("interfaceName").toString();

    // 兼容旧 JSON 格式（顶层也放 ipAddress/subnetMask/gateway/dns）
    if (d.network.ipAddress.isEmpty() && obj.contains("ipAddress"))
        d.network.ipAddress = obj["ipAddress"].toString();
    if (d.network.subnetMask.isEmpty() && obj.contains("subnetMask"))
        d.network.subnetMask = obj["subnetMask"].toString();
    if (d.network.gateway.isEmpty() && obj.contains("gateway"))
        d.network.gateway = obj["gateway"].toString();
    if (d.network.dns.isEmpty() && obj.contains("dns"))
        d.network.dns = obj["dns"].toString();

    // lastSeen
    d.runtime.lastSeen = QDateTime::fromString(obj["lastSeen"].toString(), Qt::ISODate);

    // 备注和自定义字段
    d.notes = obj.value("notes").toString();
    for (const auto &val : obj["customFields"].toArray()) {
        QJsonObject cfObj = val.toObject();
        d.customFields.append({ cfObj["key"].toString(), cfObj["value"].toString() });
    }

    // 时间戳
    d.createdAt = QDateTime::fromString(obj["createdAt"].toString(), Qt::ISODate);
    d.updatedAt = QDateTime::fromString(obj["updatedAt"].toString(), Qt::ISODate);

    return d;
}

void DeviceManager::loadFromFile()
{
    QFile file(m_dataFilePath);
    if (!file.exists() || !file.open(QIODevice::ReadOnly)) {
        // 首次运行：插入两条默认数据
        m_devices.clear();
        m_devices.append(DeviceInfo::fromLegacy(
            QStringLiteral("RK3568"), QStringLiteral("192.168.1.100"),
            QStringLiteral("255.255.255.0"), QStringLiteral("192.168.1.1"),
            QStringLiteral("8.8.8.8"), QStringLiteral("瑞芯微 RK3568 开发板")));
        m_devices.append(DeviceInfo::fromLegacy(
            QStringLiteral("RK3668"), QStringLiteral("192.168.1.200"),
            QStringLiteral("255.255.255.0"), QStringLiteral("192.168.1.1"),
            QStringLiteral("8.8.8.8"), QStringLiteral("瑞芯微 RK3668 开发板")));
        saveToFile();
        emit listReset();
        return;
    }

    QByteArray raw = file.readAll();
    file.close();

    QJsonDocument doc = QJsonDocument::fromJson(raw);
    if (!doc.isArray()) {
        m_devices.clear();
        emit listReset();
        return;
    }

    m_devices.clear();
    for (const auto &val : doc.array())
        m_devices.append(deviceFromJson(val.toObject()));

    if (m_devices.isEmpty()) {
        m_devices.append(DeviceInfo::fromLegacy(
            QStringLiteral("RK3568"), QStringLiteral("192.168.1.100"),
            QStringLiteral("255.255.255.0"), QStringLiteral("192.168.1.1"),
            QStringLiteral("8.8.8.8"), QStringLiteral("瑞芯微 RK3568 开发板")));
        m_devices.append(DeviceInfo::fromLegacy(
            QStringLiteral("RK3668"), QStringLiteral("192.168.1.200"),
            QStringLiteral("255.255.255.0"), QStringLiteral("192.168.1.1"),
            QStringLiteral("8.8.8.8"), QStringLiteral("瑞芯微 RK3668 开发板")));
    }

    emit listReset();
}

void DeviceManager::saveToFile()
{
    QDir().mkpath(QFileInfo(m_dataFilePath).absolutePath());

    QJsonArray arr;
    for (const auto &d : m_devices)
        arr.append(deviceToJson(d));

    QFile file(m_dataFilePath);
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        file.write(QJsonDocument(arr).toJson(QJsonDocument::Indented));
        file.close();
    }
}
