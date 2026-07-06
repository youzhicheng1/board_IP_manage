#ifndef ADBCONNECTOR_H
#define ADBCONNECTOR_H

#include <QObject>
#include <QProcess>
#include <QStringList>
#include "models/deviceinfo.h"

// ======================================================================
//  ADBConnector — 封装 adb 命令，通过 QProcess 执行
// ======================================================================
class ADBConnector : public QObject
{
    Q_OBJECT

public:
    explicit ADBConnector(QObject *parent = nullptr);

    // ---- 发现 ----
    struct DiscoveredDevice {
        QString serial;
        QString usbPort;       // e.g. "usb:3-5"
        QString product;       // e.g. "occam"
        QString model;         // e.g. "Nexus_4"
        QString transportId;
        bool    authorized = true;
    };

    void listDevices(std::function<void(const QList<DiscoveredDevice> &)> callback);

    // ---- 网络扫描 ----
    void scanNetwork(std::function<void(const QList<DiscoveredDevice> &)> callback);

    // ---- 信息采集 ----
    void collectHardwareInfo(const QString &serial,
                              std::function<void(const HardwareInfo &)> callback);
    void collectNetworkInfo(const QString &serial,
                             std::function<void(const NetworkInfo &)> callback);
    void collectRuntimeStatus(const QString &serial,
                               std::function<void(const RuntimeStatus &)> callback);

    // ---- 板子用途文件 ----
    void readBoardInfo(const QString &serial,
                        std::function<void(const QList<CustomField> &)> callback);
    void writeBoardInfo(const QString &serial, const QList<CustomField> &fields,
                         std::function<void(bool)> callback = nullptr);

    // ---- 网络配置写入板子 ----
    void applyNetworkConfig(const QString &serial, const NetworkInfo &net,
                             std::function<void(bool ok, const QString &msg)> callback = nullptr);

    // ---- 快捷：一步采集全部信息 ----
    void collectAll(const QString &serial,
                     std::function<void(const HardwareInfo &, const NetworkInfo &, const RuntimeStatus &)> callback);

private:
    QString runSync(const QString &program, const QStringList &args, int timeoutMs = 5000);
    void runAsync(const QString &program, const QStringList &args,
                   std::function<void(int exitCode, const QString &stdout, const QString &stderr)> callback,
                   int timeoutMs = 10000);

    static NetworkInfo   parseIpInfo(const QString &output);
    static RuntimeStatus parseRuntime(const QString &uptimeRaw, const QString &memRaw,
                                       const QString &tempRaw, const QString &topRaw);
};

#endif // ADBCONNECTOR_H
