#ifndef DEVICEDETAILPANEL_H
#define DEVICEDETAILPANEL_H

#include <QWidget>
#include <QLabel>
#include <QFormLayout>
#include <QGroupBox>
#include <QScrollArea>
#include <QPushButton>
#include <QVBoxLayout>
#include <QList>
#include "models/deviceinfo.h"

// ======================================================================
//  DeviceDetailPanel — 右侧设备详情面板（停靠或内嵌）
// ======================================================================
class DeviceDetailPanel : public QWidget
{
    Q_OBJECT

public:
    explicit DeviceDetailPanel(QWidget *parent = nullptr);

    void showDevice(const DeviceInfo &device);
    void updateRuntime(const RuntimeStatus &status);
    void clear();

signals:
    void editRequested(const QString &deviceId);
    void sshRequested(const QString &deviceId);

private:
    void setupUI();

    // 标题区
    QLabel *m_titleLabel;
    QLabel *m_statusBadge;
    QLabel *m_connectionBadge;

    // 分组展示
    QGroupBox *m_hwGroup;
    QFormLayout *m_hwLayout;

    QGroupBox *m_netGroup;
    QFormLayout *m_netLayout;

    QGroupBox *m_runtimeGroup;
    QFormLayout *m_runtimeLayout;

    QGroupBox *m_customGroup;
    QFormLayout *m_customLayout;

    // QLabel *m_notesLabel;  // 已移除，用 customFields/PURPOSE 替代

    // 操作按钮
    QPushButton *m_btnSSH;

    QScrollArea *m_scrollArea;
    QString m_currentDeviceId;

    void clearGroupBox(QGroupBox *box);
    void addFormRow(QFormLayout *layout, const QString &label, const QString &value, QLabel **outLabel = nullptr);
};

#endif // DEVICEDETAILPANEL_H
