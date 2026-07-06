#ifndef DEVICEINFO_H
#define DEVICEINFO_H

#include <QString>
#include <QStringList>
#include <QDateTime>
#include <QList>
#include <QUuid>

// ======================================================================
//  自定义拓展字段
// ======================================================================
struct CustomField {
    QString key;
    QString value;

    bool operator==(const CustomField &other) const {
        return key == other.key && value == other.value;
    }
};

// ======================================================================
//  硬件信息
// ======================================================================
struct HardwareInfo {
    QString model;           // 设备型号，如 "Luckfox Pico Plus" (来自 dt-model)
    QString chipArch;        // 芯片架构: ARMv7 / Cortex-A55 / ...
    QString compatible;      // 芯片兼容性，如 "rockchip,rv1103" (来自 dt-compatible)
    QString macAddress;      // MAC 地址
    QString serialNumber;    // 序列号
    int     cpuCores      = 0;
    int     totalMemoryMB = 0;
    int     totalStorageGB = 0;
};

// ======================================================================
//  网络信息
// ======================================================================
struct NetworkInfo {
    QString ipAddress;
    QString subnetMask;
    QString gateway;
    QString dns;
    QString macAddress;
    QString interfaceName;   // eth0 / wlan0 / usb0
};

// ======================================================================
//  运行状态
// ======================================================================
struct RuntimeStatus {
    bool    online      = false;
    QString uptime;          // 格式化后的运行时长，如 "12:05:30"
    double  cpuUsage    = 0; // CPU 占用率 0–100 %
    double  memoryUsage = 0; // 内存使用率 0–100 %
    double  temperature = 0; // 温度 ℃
    QDateTime lastSeen;
    // 本地时钟跟踪（用于每秒刷新运行时长）
    int      baseUptimeSecs = 0;  // 设备上报的原始运行秒数
    QDateTime firstSeenOnline;     // 首次检测到在线的时间
};

// ======================================================================
//  连接方式枚举
// ======================================================================
enum class ConnectionType {
    Manual,    // 手动录入
    ADB_USB,   // ADB over USB
    ADB_TCP,   // ADB over TCP/IP (port 5555)
    SSH,       // SSH (port 22)
};

inline QString connectionTypeName(ConnectionType t) {
    switch (t) {
    case ConnectionType::Manual:  return QStringLiteral("Manual");
    case ConnectionType::ADB_USB: return QStringLiteral("ADB/USB");
    case ConnectionType::ADB_TCP: return QStringLiteral("ADB/TCP");
    case ConnectionType::SSH:     return QStringLiteral("SSH");
    }
    return QStringLiteral("Unknown");
}

inline QString connectionTypeIcon(ConnectionType t) {
    switch (t) {
    case ConnectionType::Manual:  return QStringLiteral("📋");
    case ConnectionType::ADB_USB: return QStringLiteral("🔌");
    case ConnectionType::ADB_TCP: return QStringLiteral("📶");
    case ConnectionType::SSH:     return QStringLiteral("🔑");
    }
    return QStringLiteral("❓");
}

// ======================================================================
//  设备核心数据结构
// ======================================================================
struct DeviceInfo {
    // ---- 唯一标识 ----
    QString deviceId;        // UUID，用于去重和追踪
    QString name;
    QString deviceType;      // "RV1103" / "RK3568" / "RK3588" ...

    // ---- 连接 ----
    ConnectionType connectionType = ConnectionType::Manual;
    QString connectionTarget;     // ADB serial / SSH host:port

    // ---- 子结构 ----
    HardwareInfo  hardware;
    NetworkInfo   network;
    RuntimeStatus runtime;

    // ---- 元数据 ----
    QString notes;
    QList<CustomField> customFields;
    QDateTime createdAt;
    QDateTime updatedAt;

    // ---- 工厂方法 ----
    static DeviceInfo createDefault(const QString &name = QString(),
                                     const QString &type = QString())
    {
        DeviceInfo d;
        d.deviceId   = QUuid::createUuid().toString(QUuid::WithoutBraces);
        d.name       = name;
        d.deviceType = type;
        d.network.subnetMask = QStringLiteral("255.255.255.0");
        d.createdAt  = QDateTime::currentDateTime();
        d.updatedAt  = d.createdAt;
        return d;
    }

    // 兼容旧 BoardInfo: 把 name / ip / mask / gw / dns / notes 映射过来
    static DeviceInfo fromLegacy(const QString &name,
                                  const QString &ip,
                                  const QString &mask,
                                  const QString &gw,
                                  const QString &dns,
                                  const QString &notes)
    {
        DeviceInfo d = createDefault(name);
        d.network.ipAddress  = ip;
        d.network.subnetMask = mask;
        d.network.gateway    = gw;
        d.network.dns        = dns;
        d.notes = notes;
        return d;
    }
};

#endif // DEVICEINFO_H
