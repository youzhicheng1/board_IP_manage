#ifndef MONITORSERVICE_H
#define MONITORSERVICE_H

#include <QObject>
#include <QTimer>
#include "connectors/adbconnector.h"
#include "models/deviceinfo.h"

// ======================================================================
//  MonitorService — 定时轮询设备在线状态和运行数据
// ======================================================================
class MonitorService : public QObject
{
    Q_OBJECT

public:
    explicit MonitorService(QObject *parent = nullptr);

    void start(int intervalMs = 10000);  // 默认 10 秒轮询
    void stop();
    bool isRunning() const;

    // 单次全量扫描
    void scanOnce(std::function<void(int found, int updated)> callback = nullptr);

signals:
    void scanStarted();
    void scanProgress(const QString &message);
    void scanFinished(int found, int updated);
    void deviceOnlineChanged(const QString &deviceId, bool online);

private:
    void pollAll();
    void updateLocalUptime();
    void adbSync();
    void scheduleCollect(int index);

    QTimer        *m_timer;
    ADBConnector  *m_adb;
    bool           m_scanning = false;
    bool           m_polling  = false;  // 当前轮询到的设备索引
};

#endif // MONITORSERVICE_H
