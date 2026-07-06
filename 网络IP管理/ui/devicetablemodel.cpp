#include "devicetablemodel.h"
#include <QApplication>
#include <QPalette>
#include <cmath>

DeviceTableModel::DeviceTableModel(QObject *parent)
    : QAbstractTableModel(parent) {}

// ---------- 行列数 ----------
int DeviceTableModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) return 0;
    return m_devices.size();
}

int DeviceTableModel::columnCount(const QModelIndex &parent) const
{
    if (parent.isValid()) return 0;
    return ColCount;
}

// ---------- 数据 ----------
QVariant DeviceTableModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_devices.size())
        return {};

    const auto &dev = m_devices[index.row()];
    int col = index.column();

    // --- 前景色 / 背景色（在线绿、离线红） ---
    if (role == Qt::ForegroundRole) {
        if (dev.runtime.online)
            return QColor(0x10, 0x7C, 0x10);  // 深绿
        else
            return QColor(0xA4, 0x26, 0x26);  // 暗红
    }
    if (role == Qt::BackgroundRole) {
        return rowBgColor(dev.runtime.online);
    }

    // --- 状态图标（DecorationRole） ---
    if (role == Qt::DecorationRole && col == ColStatus) {
        return statusIcon(dev.runtime.online);
    }

    // --- 文本对齐 ---
    if (role == Qt::TextAlignmentRole)
        return Qt::AlignCenter;

    // --- 字体 ---
    if (role == Qt::FontRole && col == ColName) {
        QFont f = QApplication::font();
        f.setBold(true);
        f.setPointSize(f.pointSize() + 1);
        return f;
    }

    // --- UserRole: online status (用于 QSortFilterProxyModel 状态筛选) ---
    if (role == Qt::UserRole && col == ColStatus)
        return dev.runtime.online;

    // --- DisplayRole ---
    if (role != Qt::DisplayRole && role != Qt::ToolTipRole)
        return {};

    switch (col) {
    case ColStatus:
        return dev.runtime.online ? QStringLiteral("● 在线") : QStringLiteral("○ 离线");
    case ColName:
        return dev.name;
    case ColType:
        return dev.deviceType;
    case ColConnection:
        return connectionTypeName(dev.connectionType);
    case ColIP:
        return dev.network.ipAddress;
    case ColMAC:
        return dev.network.macAddress.isEmpty() ? dev.hardware.macAddress : dev.network.macAddress;
    case ColCPU:
        if (dev.runtime.cpuUsage > 0)
            return QString::number(std::round(dev.runtime.cpuUsage)) + QStringLiteral("%");
        return QStringLiteral("—");
    case ColMemory:
        if (dev.runtime.memoryUsage > 0)
            return QString::number(std::round(dev.runtime.memoryUsage)) + QStringLiteral("%");
        return QStringLiteral("—");
    case ColTemp:
        if (dev.runtime.temperature > 0)
            return QString::number(dev.runtime.temperature, 'f', 1) + QStringLiteral("℃");
        return QStringLiteral("—");
    case ColUptime:
        return dev.runtime.uptime.isEmpty() ? QStringLiteral("—") : dev.runtime.uptime;
    case ColPurpose:
        for (const auto &cf : dev.customFields) {
            if (cf.key == QStringLiteral("PURPOSE"))
                return cf.value;
        }
        return dev.customFields.isEmpty() ? QStringLiteral("—") : dev.customFields.first().value;
    default:
        return {};
    }
}

// ---------- 表头 ----------
QVariant DeviceTableModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole)
        return {};

    switch (section) {
    case ColStatus:     return QStringLiteral("状态");
    case ColName:       return QStringLiteral("板卡名称");
    case ColType:       return QStringLiteral("序列号");
    case ColConnection: return QStringLiteral("连接方式");
    case ColIP:         return QStringLiteral("IP 地址");
    case ColMAC:        return QStringLiteral("MAC 地址");
    case ColCPU:        return QStringLiteral("CPU");
    case ColMemory:     return QStringLiteral("内存");
    case ColTemp:       return QStringLiteral("温度");
    case ColUptime:     return QStringLiteral("运行时长");
    case ColPurpose:    return QStringLiteral("用途");
    default:            return {};
    }
}

Qt::ItemFlags DeviceTableModel::flags(const QModelIndex &index) const
{
    if (!index.isValid()) return Qt::NoItemFlags;
    return Qt::ItemIsEnabled | Qt::ItemIsSelectable;
}

// ---------- 数据管理 ----------
void DeviceTableModel::setDevices(const QList<DeviceInfo> &devices)
{
    beginResetModel();
    m_devices = devices;
    endResetModel();
}

void DeviceTableModel::updateDevice(int row, const DeviceInfo &device)
{
    if (row < 0 || row >= m_devices.size()) return;
    m_devices[row] = device;
    emit dataChanged(index(row, 0), index(row, ColCount - 1));
}

void DeviceTableModel::updateRuntime(int row, const RuntimeStatus &status)
{
    if (row < 0 || row >= m_devices.size()) return;
    bool wasOnline = m_devices[row].runtime.online;
    m_devices[row].runtime = status;
    // 在线状态变化时刷新整行（前景色/背景色需要更新所有列）
    if (wasOnline != status.online)
        emit dataChanged(index(row, 0), index(row, ColCount - 1));
    else
        emit dataChanged(index(row, ColCPU), index(row, ColUptime));
}

void DeviceTableModel::removeDevice(int row)
{
    if (row < 0 || row >= m_devices.size()) return;
    beginRemoveRows(QModelIndex(), row, row);
    m_devices.removeAt(row);
    endRemoveRows();
}

void DeviceTableModel::addDevice(const DeviceInfo &device)
{
    int row = m_devices.size();
    beginInsertRows(QModelIndex(), row, row);
    m_devices.append(device);
    endInsertRows();
}

// ---------- 静态辅助 ----------
QString DeviceTableModel::statusIcon(bool online)
{
    return online ? QStringLiteral("🟢") : QStringLiteral("🔴");
}

QColor DeviceTableModel::rowBgColor(bool online)
{
    if (online)
        return QColor(0xF0, 0xFB, 0xF0);  // 淡绿
    else
        return QColor(0xFD, 0xF0, 0xF0);  // 淡红
}
