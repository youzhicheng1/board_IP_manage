#include "historyservice.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QStandardPaths>

HistoryService *HistoryService::s_instance = nullptr;

HistoryService *HistoryService::instance()
{
    if (!s_instance)
        s_instance = new HistoryService();
    return s_instance;
}

HistoryService::HistoryService(QObject *parent)
    : QObject(parent)
{
    m_filePath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                 + "/history.json";
}

void HistoryService::setFilePath(const QString &path)
{
    m_filePath = path;
}

// ---------- 记录 ----------
void HistoryService::record(HistoryAction action, const QString &deviceName,
                              const QString &deviceId, const QString &detail)
{
    HistoryEntry e;
    e.id         = m_nextId++;
    e.action     = action;
    e.deviceName = deviceName;
    e.deviceId   = deviceId;
    e.detail     = detail;
    e.timestamp  = QDateTime::currentDateTime();

    m_entries.prepend(e);  // 最新的在前

    // 限制最多保留 1000 条
    while (m_entries.size() > 1000)
        m_entries.removeLast();

    save();
    emit entryAdded(e);
}

// ---------- 筛选 ----------
QList<HistoryEntry> HistoryService::filterByDevice(const QString &deviceId) const
{
    QList<HistoryEntry> result;
    for (const auto &e : m_entries) {
        if (e.deviceId == deviceId)
            result.append(e);
    }
    return result;
}

QList<HistoryEntry> HistoryService::filterByAction(HistoryAction action) const
{
    QList<HistoryEntry> result;
    for (const auto &e : m_entries) {
        if (e.action == action)
            result.append(e);
    }
    return result;
}

QList<HistoryEntry> HistoryService::search(const QString &keyword) const
{
    QList<HistoryEntry> result;
    QString kw = keyword.toLower();
    for (const auto &e : m_entries) {
        if (e.deviceName.toLower().contains(kw) ||
            e.detail.toLower().contains(kw) ||
            actionName(e.action).toLower().contains(kw))
            result.append(e);
    }
    return result;
}

void HistoryService::clear()
{
    m_entries.clear();
    m_nextId = 1;
    QFile::remove(m_filePath);
    emit cleared();
}

// ---------- 持久化 ----------
QJsonObject HistoryService::entryToJson(const HistoryEntry &e)
{
    QJsonObject obj;
    obj["id"]         = e.id;
    obj["action"]     = static_cast<int>(e.action);
    obj["deviceName"] = e.deviceName;
    obj["deviceId"]   = e.deviceId;
    obj["detail"]     = e.detail;
    obj["timestamp"]  = e.timestamp.toString(Qt::ISODate);
    return obj;
}

HistoryEntry HistoryService::entryFromJson(const QJsonObject &obj)
{
    HistoryEntry e;
    e.id         = obj["id"].toInt();
    e.action     = static_cast<HistoryAction>(obj["action"].toInt());
    e.deviceName = obj["deviceName"].toString();
    e.deviceId   = obj["deviceId"].toString();
    e.detail     = obj["detail"].toString();
    e.timestamp  = QDateTime::fromString(obj["timestamp"].toString(), Qt::ISODate);
    return e;
}

void HistoryService::load()
{
    QFile file(m_filePath);
    if (!file.exists() || !file.open(QIODevice::ReadOnly))
        return;

    QByteArray raw = file.readAll();
    file.close();

    QJsonDocument doc = QJsonDocument::fromJson(raw);
    if (!doc.isArray())
        return;

    m_entries.clear();
    int maxId = 0;
    for (const auto &val : doc.array()) {
        HistoryEntry e = entryFromJson(val.toObject());
        m_entries.append(e);
        if (e.id > maxId) maxId = e.id;
    }
    m_nextId = maxId + 1;
}

void HistoryService::save()
{
    QDir().mkpath(QFileInfo(m_filePath).absolutePath());

    QJsonArray arr;
    for (const auto &e : m_entries)
        arr.append(entryToJson(e));

    QFile file(m_filePath);
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        file.write(QJsonDocument(arr).toJson(QJsonDocument::Indented));
        file.close();
    }
}
