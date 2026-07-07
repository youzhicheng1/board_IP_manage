#ifndef HISTORYSERVICE_H
#define HISTORYSERVICE_H

#include <QObject>
#include <QList>
#include <QDateTime>
#include <QString>
#include <QJsonObject>
#include <QJsonArray>

// ======================================================================
//  操作类型枚举
// ======================================================================
enum class HistoryAction {
    DeviceAdded,
    DeviceEdited,
    DeviceDeleted,
    ScanStarted,
    ScanFinished,
    ExportDone,
    BatchExport,
    BatchDelete,
    BatchPing,
    SSHConnect,
    PingCheck
};

inline QString actionName(HistoryAction a) {
    switch (a) {
    case HistoryAction::DeviceAdded:  return QStringLiteral("添加设备");
    case HistoryAction::DeviceEdited: return QStringLiteral("编辑设备");
    case HistoryAction::DeviceDeleted:return QStringLiteral("删除设备");
    case HistoryAction::ScanStarted:  return QStringLiteral("开始扫描");
    case HistoryAction::ScanFinished: return QStringLiteral("扫描完成");
    case HistoryAction::ExportDone:   return QStringLiteral("导出报告");
    case HistoryAction::BatchExport:  return QStringLiteral("批量导出");
    case HistoryAction::BatchDelete:  return QStringLiteral("批量删除");
    case HistoryAction::BatchPing:    return QStringLiteral("批量Ping");
    case HistoryAction::SSHConnect:   return QStringLiteral("SSH 连接");
    case HistoryAction::PingCheck:    return QStringLiteral("Ping 检测");
    }
    return {};
}

inline QString actionIcon(HistoryAction a) {
    switch (a) {
    case HistoryAction::DeviceAdded:  return QStringLiteral("＋");
    case HistoryAction::DeviceEdited: return QStringLiteral("✎");
    case HistoryAction::DeviceDeleted:return QStringLiteral("✕");
    case HistoryAction::ScanStarted:  return QStringLiteral("🔍");
    case HistoryAction::ScanFinished: return QStringLiteral("✅");
    case HistoryAction::ExportDone:   return QStringLiteral("📤");
    case HistoryAction::BatchExport:  return QStringLiteral("📦");
    case HistoryAction::BatchDelete:  return QStringLiteral("🗑");
    case HistoryAction::BatchPing:    return QStringLiteral("📶");
    case HistoryAction::SSHConnect:   return QStringLiteral("💻");
    case HistoryAction::PingCheck:    return QStringLiteral("🏓");
    }
    return {};
}

// ======================================================================
//  一条历史记录
// ======================================================================
struct HistoryEntry {
    int            id = 0;
    HistoryAction  action;
    QString        deviceName;
    QString        deviceId;
    QString        detail;
    QDateTime      timestamp;
};

// ======================================================================
//  HistoryService — 操作日志记录（单例）
// ======================================================================
class HistoryService : public QObject
{
    Q_OBJECT

public:
    static HistoryService *instance();

    void setFilePath(const QString &path);
    void load();
    void save();

    void record(HistoryAction action, const QString &deviceName = {},
                const QString &deviceId = {}, const QString &detail = {});

    const QList<HistoryEntry> &entries() const { return m_entries; }
    QList<HistoryEntry> filterByDevice(const QString &deviceId) const;
    QList<HistoryEntry> filterByAction(HistoryAction action) const;
    QList<HistoryEntry> search(const QString &keyword) const;

    void clear();

signals:
    void entryAdded(const HistoryEntry &entry);
    void cleared();

private:
    explicit HistoryService(QObject *parent = nullptr);
    QList<HistoryEntry> m_entries;
    QString m_filePath;
    int m_nextId = 1;

    static HistoryService *s_instance;

    static QJsonObject entryToJson(const HistoryEntry &e);
    static HistoryEntry entryFromJson(const QJsonObject &obj);
};

#endif // HISTORYSERVICE_H
