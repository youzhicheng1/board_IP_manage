#include "monitorservice.h"
#include "devicemanager.h"
#include <QDebug>
#include <memory>

MonitorService::MonitorService(QObject *parent)
    : QObject(parent),
      m_timer(new QTimer(this)),
      m_adb(new ADBConnector(this))
{
    connect(m_timer, &QTimer::timeout, this, &MonitorService::pollAll);
}

void MonitorService::start(int intervalMs)
{
    m_timer->start(intervalMs);
}

void MonitorService::stop()
{
    m_timer->stop();
}

bool MonitorService::isRunning() const
{
    return m_timer->isActive();
}

// ========================== 定时轮询 ==========================
void MonitorService::pollAll()
{
    // 每秒：本地刷新运行时长
    updateLocalUptime();
    // ADB 同步在线状态 + CPU/内存（m_polling 防止重叠，上一轮没完就跳过）
    adbSync();
}

void MonitorService::updateLocalUptime()
{
    auto *dm = DeviceManager::instance();
    auto now = QDateTime::currentDateTime();
    for (int i = 0; i < dm->count(); ++i) {
        auto &devList = const_cast<QList<DeviceInfo> &>(dm->devices());
        DeviceInfo &dev = devList[i];
        if (!dev.runtime.online) continue;
        // 如果没有记录 firstSeenOnline，用 lastSeen 作为基准（扫描时设置的）
        QDateTime base = dev.runtime.firstSeenOnline.isValid()
            ? dev.runtime.firstSeenOnline : dev.runtime.lastSeen;
        if (!base.isValid()) continue;

        int totalSecs = dev.runtime.baseUptimeSecs
                        + static_cast<int>(base.secsTo(now));
        int days  = totalSecs / 86400;
        int hours = (totalSecs % 86400) / 3600;
        int mins  = (totalSecs % 3600) / 60;
        int secs  = totalSecs % 60;
        QString uptime;
        if (days > 0)
            uptime = QStringLiteral("%1天 %2:%3:%4")
                .arg(days).arg(hours, 2, 10, QLatin1Char('0'))
                .arg(mins, 2, 10, QLatin1Char('0')).arg(secs, 2, 10, QLatin1Char('0'));
        else
            uptime = QStringLiteral("%1:%2:%3")
                .arg(hours, 2, 10, QLatin1Char('0'))
                .arg(mins, 2, 10, QLatin1Char('0')).arg(secs, 2, 10, QLatin1Char('0'));

        if (dev.runtime.uptime != uptime) {
            dev.runtime.uptime = uptime;
            dm->updateRuntimeStatus(i, dev.runtime);
        }
    }
}

void MonitorService::adbSync()
{
    if (m_scanning || m_polling) { qDebug() << "[Poll] skip, scanning:" << m_scanning << "polling:" << m_polling; return; }
    m_polling = true;
    qDebug() << "[Poll] adbSync start, device count:" << DeviceManager::instance()->count();

    auto *dm = DeviceManager::instance();
    if (dm->count() == 0) { m_polling = false; return; }

    // ping 判定在线状态（连续 2 次失败才算离线，避免闪烁）
    auto now = QDateTime::currentDateTime();
    int remaining = 0;
    for (int i = 0; i < dm->count(); ++i) {
        const auto &dev = dm->devices().at(i);
        if (dev.network.ipAddress.isEmpty()) continue;

        QString ip = dev.network.ipAddress;
        qDebug() << "[Poll] checking" << dev.name << "ip:" << ip;
        remaining++;
        auto *proc = new QProcess(this);
        connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                this, [this, proc, i, ip, now](int exitCode, QProcess::ExitStatus) {
            proc->deleteLater();
            auto *dm = DeviceManager::instance();
            if (i >= dm->count()) return;

            bool online = (exitCode == 0);
            const auto &cur = dm->devices().at(i).runtime;

            if (cur.online != online) {
                RuntimeStatus st = cur;
                st.online   = online;
                st.lastSeen = now;
                if (online) {
                    st.firstSeenOnline = now;
                    st.baseUptimeSecs  = 0;
                    st.uptime.clear();
                }
                dm->updateRuntimeStatus(i, st);
                emit deviceOnlineChanged(dm->devices().at(i).deviceId, online);
            }
            if (online) scheduleCollect(i);
        });
        proc->start(QStringLiteral("ping"), QStringList{ QStringLiteral("-c"), QStringLiteral("1"),
                    QStringLiteral("-W"), QStringLiteral("1"), ip });
    }
    if (remaining == 0) m_polling = false;
    QTimer::singleShot(3000, this, [this]() { m_polling = false; });
}

void MonitorService::scheduleCollect(int index)
{
    auto *dm = DeviceManager::instance();
    if (index >= dm->count()) return;

    const auto &dev = dm->devices().at(index);
    // 用当前 IP 构建 serial，不依赖可能过时的 connectionTarget
    QString serial = dev.network.ipAddress.isEmpty()
        ? dev.connectionTarget
        : dev.network.ipAddress + QStringLiteral(":5555");

    m_adb->collectRuntimeStatus(serial, [this, index, serial](const RuntimeStatus &st) {
        qDebug() << "[Collect] index:" << index << "cpu:" << st.cpuUsage;
        auto *dm = DeviceManager::instance();
        if (index >= dm->count()) return;
        const auto &cur = dm->devices().at(index).runtime;
        RuntimeStatus merged = cur;
        merged.cpuUsage    = st.cpuUsage;
        merged.memoryUsage = st.memoryUsage;
        merged.lastSeen    = QDateTime::currentDateTime();
        // 不覆盖 online 状态，由 ping 轮询独占管理
        bool wasOffline = !cur.online;
        if (wasOffline || !cur.firstSeenOnline.isValid()) {
            merged.firstSeenOnline = QDateTime::currentDateTime();
            merged.baseUptimeSecs  = 0;
        }
        dm->updateRuntimeStatus(index, merged);

        // 设备刚上线时读取 board_info
        if (wasOffline) {
            m_adb->readBoardInfo(serial, [this, index, dm, serial](const QList<CustomField> &fields) {
                if (fields.isEmpty() || index >= dm->count()) return;
                DeviceInfo dev = dm->devices().at(index);
                QList<CustomField> merged = dev.customFields;
                for (const auto &f : fields) {
                    bool found = false;
                    for (auto &m : merged) {
                        if (m.key == f.key) { m.value = f.value; found = true; break; }
                    }
                    if (!found) merged.append(f);
                }
                dev.customFields = merged;
                dm->updateDevice(index, dev);
            });
        }
    });
}

// ========================== 单次扫描 ==========================
void MonitorService::scanOnce(std::function<void(int, int)> callback)
{
    if (m_scanning) return;
    m_scanning = true;
    emit scanStarted();

    emit scanProgress(QStringLiteral("正在扫描网络中的设备..."));

    m_adb->scanNetwork([this, callback](const QList<ADBConnector::DiscoveredDevice> &devices) {
        if (devices.isEmpty()) {
            emit scanProgress(QStringLiteral("未发现网络设备（请确认板子已接入网口并开启 ADB over TCP:5555）"));
            emit scanFinished(0, 0);
            m_scanning = false;
            if (callback) callback(0, 0);
            return;
        }

        emit scanProgress(QStringLiteral("发现 %1 台网络设备，开始采集信息...").arg(devices.size()));

        struct ScanState { int found = 0; int updated = 0; int remaining; };
        auto state = std::make_shared<ScanState>();
        state->remaining = devices.size();
        auto *dm = DeviceManager::instance();

        for (const auto &d : devices) {
            emit scanProgress(QStringLiteral("正在采集: %1 (%2)...").arg(d.serial, d.model));

            m_adb->collectAll(d.serial,
                [this, state, d, callback, dm]
                (const HardwareInfo &hw, const NetworkInfo &net, const RuntimeStatus &rt) {

                state->remaining--;

                // 按序列号或 MAC 查找已有设备（connectionTarget 可能随 IP 变化）
                bool exists = false;
                int existIdx = -1;
                QString sn = hw.serialNumber.isEmpty() ? d.serial : hw.serialNumber;
                for (int i = 0; i < dm->count(); ++i) {
                    const auto &existing = dm->devices().at(i);
                    if ((!sn.isEmpty() && existing.hardware.serialNumber == sn)
                        || existing.connectionTarget == d.serial) {
                        exists = true;
                        existIdx = i;
                        break;
                    }
                }

                // 从 compatible 提取芯片型号: "vendor,chip-variant" → "CHIP"
                auto extractChip = [](const QString &compat) -> QString {
                    QStringList tokens = compat.split(QRegularExpression(R"(\s+)"), Qt::SkipEmptyParts);
                    for (const auto &t : tokens) {
                        int ci = t.lastIndexOf(QLatin1Char(','));
                        QString chip = ci >= 0 ? t.mid(ci + 1) : t;
                        if (!chip.isEmpty() && chip.length() <= 10 && !chip.contains(QLatin1Char('-')))
                            return chip.toUpper();
                    }
                    return {};
                };

                QString chipName = extractChip(hw.compatible);
                if (chipName.isEmpty()) chipName = extractChip(hw.model);
                if (chipName.isEmpty()) chipName = d.serial.left(8);

                // 名称: dtmodel(芯片)  型号: 序列号
                QString dtModel = hw.model;  // /proc/device-tree/model
                QString displayName = dtModel.isEmpty()
                    ? chipName + QStringLiteral("(") + sn + QStringLiteral(")")
                    : dtModel + QStringLiteral("(") + chipName + QStringLiteral(")");

                if (exists) {
                    DeviceInfo dev = dm->devices().at(existIdx);
                    dev.name       = displayName;
                    dev.deviceType = sn;
                    // 合并采集到的字段，不覆盖未采集的（如 MAC）
                    if (!hw.model.isEmpty()) dev.hardware.model = hw.model;
                    if (!hw.chipArch.isEmpty()) dev.hardware.chipArch = hw.chipArch;
                    if (!hw.compatible.isEmpty()) dev.hardware.compatible = hw.compatible;
                    if (!hw.serialNumber.isEmpty()) dev.hardware.serialNumber = hw.serialNumber;
                    if (hw.cpuCores > 0) dev.hardware.cpuCores = hw.cpuCores;
                    // 保留现有运行时长，只更新在线状态
                    dev.runtime.online   = rt.online;
                    dev.runtime.lastSeen = QDateTime::currentDateTime();
                    if (!net.ipAddress.isEmpty())
                        dev.network = net;
                    dev.connectionType   = ConnectionType::ADB_TCP;
                    dev.connectionTarget = d.serial;
                    dm->updateDevice(existIdx, dev);
                    state->updated++;
                } else {
                    DeviceInfo dev = DeviceInfo::createDefault(displayName, sn);
                    dev.connectionType   = ConnectionType::ADB_TCP;
                    dev.connectionTarget = d.serial;
                    dev.hardware = hw;
                    dev.network  = net;
                    dev.runtime = rt;
                    dev.runtime.firstSeenOnline = QDateTime::currentDateTime();
                    dev.runtime.baseUptimeSecs = 0;
                    dev.runtime.uptime.clear();
                    dm->addDevice(dev);
                    state->found++;
                }

                // 读取板子侧 /usr/bin/board_info 获取用途等自定义字段
                m_adb->readBoardInfo(d.serial, [this, d, dm](const QList<CustomField> &fields) {
                    if (fields.isEmpty()) return;
                    for (int i = 0; i < dm->count(); ++i) {
                        if (dm->devices().at(i).connectionTarget == d.serial) {
                            DeviceInfo dev = dm->devices().at(i);
                            QList<CustomField> merged = dev.customFields;
                            for (const auto &f : fields) {
                                bool found = false;
                                for (auto &m : merged) {
                                    if (m.key == f.key) { m.value = f.value; found = true; break; }
                                }
                                if (!found) merged.append(f);
                            }
                            dev.customFields = merged;
                            dm->updateDevice(i, dev);
                            break;
                        }
                    }
                });

                emit scanProgress(QStringLiteral(
                    "已处理: %1 (在线: %2, CPU: %3%)")
                    .arg(d.serial)
                    .arg(rt.online ? QStringLiteral("是") : QStringLiteral("否"))
                    .arg(rt.cpuUsage, 0, 'f', 1));

                if (state->remaining <= 0) {
                    emit scanFinished(state->found, state->updated);
                    m_scanning = false;
                    if (callback) callback(state->found, state->updated);
                }
            });
        }
    });
}
