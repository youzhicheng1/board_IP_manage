#ifndef DEVICETABLEMODEL_H
#define DEVICETABLEMODEL_H

#include <QAbstractTableModel>
#include <QSortFilterProxyModel>
#include <QColor>
#include <QFont>
#include "models/deviceinfo.h"

// ======================================================================
//  DeviceTableModel — 自定义表格模型，支持状态着色
// ======================================================================
class DeviceTableModel : public QAbstractTableModel
{
    Q_OBJECT

public:
    enum Column {
        ColStatus = 0,   // 在线/离线 图标
        ColName,          // 板卡名称
        ColType,          // 设备型号
        ColConnection,    // 连接方式
        ColIP,            // IP 地址
        ColMAC,           // MAC 地址
        ColCPU,           // CPU 占用
        ColMemory,        // 内存占用
        ColTemp,          // 温度
        ColUptime,        // 运行时长
        ColPurpose,       // 用途
        ColCount
    };

    explicit DeviceTableModel(QObject *parent = nullptr);

    // QAbstractTableModel interface
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;

    // 数据管理
    void setDevices(const QList<DeviceInfo> &devices);
    void updateDevice(int row, const DeviceInfo &device);
    void updateRuntime(int row, const RuntimeStatus &status);
    void removeDevice(int row);
    void addDevice(const DeviceInfo &device);

    const DeviceInfo &deviceAt(int row) const { return m_devices[row]; }
    QList<DeviceInfo> &devicesRef() { return m_devices; }

private:
    QList<DeviceInfo> m_devices;

    static QString statusIcon(bool online);
    static QColor rowBgColor(bool online);
};

// ======================================================================
//  DeviceFilterProxyModel — 支持按在线状态 + 文本筛选
// ======================================================================
class DeviceFilterProxyModel : public QSortFilterProxyModel
{
    Q_OBJECT

public:
    explicit DeviceFilterProxyModel(QObject *parent = nullptr)
        : QSortFilterProxyModel(parent), m_statusFilter(-1) {}

    void setStatusFilter(int filter) {
        m_statusFilter = filter;
        invalidateFilter();
    }

    int statusFilter() const { return m_statusFilter; }

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override
    {
        // 状态筛选
        if (m_statusFilter == 0 || m_statusFilter == 1) {
            auto idx = sourceModel()->index(sourceRow, 0, sourceParent);
            auto *model = sourceModel();
            if (model) {
                QVariant data = model->data(idx, Qt::UserRole);
                if (data.isValid()) {
                    bool online = data.toBool();
                    if (online != (m_statusFilter == 1))
                        return false;
                }
            }
        }
        // 文本筛选（复用基类逻辑）
        return QSortFilterProxyModel::filterAcceptsRow(sourceRow, sourceParent);
    }

private:
    int m_statusFilter;
};

#endif // DEVICETABLEMODEL_H
