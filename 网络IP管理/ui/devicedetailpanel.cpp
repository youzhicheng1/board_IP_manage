#include "devicedetailpanel.h"
#include <QFont>

// ---------- 构造 ----------
DeviceDetailPanel::DeviceDetailPanel(QWidget *parent)
    : QWidget(parent)
{
    setupUI();
}

void DeviceDetailPanel::setupUI()
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);

    // --- 标题行 ---
    auto *titleRow = new QHBoxLayout();
    m_titleLabel = new QLabel(QStringLiteral("选择一个设备"));
    QFont titleFont = m_titleLabel->font();
    titleFont.setPointSize(16);
    titleFont.setBold(true);
    m_titleLabel->setFont(titleFont);
    titleRow->addWidget(m_titleLabel);
    titleRow->addStretch();

    m_statusBadge = new QLabel();
    m_statusBadge->setVisible(false);
    titleRow->addWidget(m_statusBadge);

    m_connectionBadge = new QLabel();
    m_connectionBadge->setVisible(false);
    titleRow->addWidget(m_connectionBadge);

    outer->addLayout(titleRow);

    // --- 滚动区域 ---
    m_scrollArea = new QScrollArea(this);
    m_scrollArea->setWidgetResizable(true);
    m_scrollArea->setFrameShape(QFrame::NoFrame);

    auto *scrollContent = new QWidget();
    auto *scrollLayout = new QVBoxLayout(scrollContent);
    scrollLayout->setContentsMargins(0, 8, 0, 0);
    scrollLayout->setSpacing(12);

    // === 硬件信息组 ===
    m_hwGroup = new QGroupBox(QStringLiteral("🖥  硬件信息"));
    m_hwLayout = new QFormLayout(m_hwGroup);
    scrollLayout->addWidget(m_hwGroup);

    // === 网络信息组 ===
    m_netGroup = new QGroupBox(QStringLiteral("🌐  网络信息"));
    m_netLayout = new QFormLayout(m_netGroup);
    scrollLayout->addWidget(m_netGroup);

    // === 运行状态组 ===
    m_runtimeGroup = new QGroupBox(QStringLiteral("📊  运行状态"));
    m_runtimeLayout = new QFormLayout(m_runtimeGroup);
    scrollLayout->addWidget(m_runtimeGroup);

    // === 自定义字段组 ===
    m_customGroup = new QGroupBox(QStringLiteral("📋  自定义字段"));
    m_customLayout = new QFormLayout(m_customGroup);
    scrollLayout->addWidget(m_customGroup);

    scrollLayout->addStretch();
    m_scrollArea->setWidget(scrollContent);
    outer->addWidget(m_scrollArea);

    // --- 操作按钮 ---
    auto *btnRow = new QHBoxLayout();
    m_btnSSH  = new QPushButton(QStringLiteral("SSH 登录"));

    m_btnSSH->setStyleSheet(
        QStringLiteral("QPushButton { background: #0078D4; color: white; border-radius: 4px; "
                       "padding: 8px 16px; font-weight: bold; }"
                       "QPushButton:hover { opacity: 0.85; }"
                       "QPushButton:disabled { background: #CCC; }"));
    m_btnSSH->setFixedHeight(34);
    m_btnSSH->setEnabled(false);

    btnRow->addWidget(m_btnSSH);
    btnRow->addStretch();
    outer->addLayout(btnRow);

    // --- 信号 ---
    connect(m_btnSSH, &QPushButton::clicked, this, [this]() {
        emit sshRequested(m_currentDeviceId);
    });
}

// ---------- 显示设备 ----------
void DeviceDetailPanel::showDevice(const DeviceInfo &device)
{
    m_currentDeviceId = device.deviceId;

    // 标题
    m_titleLabel->setText(device.name);
    m_statusBadge->setVisible(true);
    m_statusBadge->setText(device.runtime.online
        ? QStringLiteral("🟢 在线") : QStringLiteral("🔴 离线"));
    m_connectionBadge->setVisible(true);
    m_connectionBadge->setText(
        connectionTypeIcon(device.connectionType) + QStringLiteral(" ") + connectionTypeName(device.connectionType));

    m_btnSSH->setEnabled(!device.network.ipAddress.isEmpty());

    // === 硬件 ===
    clearGroupBox(m_hwGroup);
    addFormRow(m_hwLayout, QStringLiteral("设备型号"), device.hardware.model.isEmpty() ? device.deviceType : device.hardware.model);
    addFormRow(m_hwLayout, QStringLiteral("芯片架构"), device.hardware.chipArch);
    addFormRow(m_hwLayout, QStringLiteral("MAC 地址"), device.hardware.macAddress);
    addFormRow(m_hwLayout, QStringLiteral("序列号"),   device.hardware.serialNumber);
    if (device.hardware.cpuCores > 0)
        addFormRow(m_hwLayout, QStringLiteral("CPU 核心数"), QString::number(device.hardware.cpuCores));
    if (device.hardware.totalMemoryMB > 0)
        addFormRow(m_hwLayout, QStringLiteral("总内存"), QString::number(device.hardware.totalMemoryMB) + QStringLiteral(" MB"));
    if (device.hardware.totalStorageGB > 0)
        addFormRow(m_hwLayout, QStringLiteral("总存储"), QString::number(device.hardware.totalStorageGB) + QStringLiteral(" GB"));
    m_hwGroup->setVisible(true);

    // === 网络 ===
    clearGroupBox(m_netGroup);
    addFormRow(m_netLayout, QStringLiteral("IP 地址"),   device.network.ipAddress);
    addFormRow(m_netLayout, QStringLiteral("子网掩码"),   device.network.subnetMask);
    addFormRow(m_netLayout, QStringLiteral("网关"),       device.network.gateway);
    addFormRow(m_netLayout, QStringLiteral("DNS"),        device.network.dns);
    addFormRow(m_netLayout, QStringLiteral("网卡"),       device.network.interfaceName);
    addFormRow(m_netLayout, QStringLiteral("网卡 MAC"),   device.network.macAddress);
    m_netGroup->setVisible(true);

    // === 运行时 ===
    clearGroupBox(m_runtimeGroup);
    addFormRow(m_runtimeLayout, QStringLiteral("状态"), device.runtime.online ? QStringLiteral("🟢 在线") : QStringLiteral("🔴 离线"));
    addFormRow(m_runtimeLayout, QStringLiteral("运行时长"), device.runtime.uptime.isEmpty() ? QStringLiteral("—") : device.runtime.uptime);
    if (device.runtime.cpuUsage > 0)
        addFormRow(m_runtimeLayout, QStringLiteral("CPU 占用"), QString::number(device.runtime.cpuUsage, 'f', 1) + QStringLiteral("%"));
    if (device.runtime.memoryUsage > 0)
        addFormRow(m_runtimeLayout, QStringLiteral("内存占用"), QString::number(device.runtime.memoryUsage, 'f', 1) + QStringLiteral("%"));
    if (device.runtime.temperature > 0)
        addFormRow(m_runtimeLayout, QStringLiteral("温度"), QString::number(device.runtime.temperature, 'f', 1) + QStringLiteral(" ℃"));
    if (device.runtime.lastSeen.isValid())
        addFormRow(m_runtimeLayout, QStringLiteral("最后在线"), device.runtime.lastSeen.toString(QStringLiteral("yyyy-MM-dd hh:mm:ss")));
    m_runtimeGroup->setVisible(true);

    // === 自定义字段 ===
    clearGroupBox(m_customGroup);
    if (device.customFields.isEmpty()) {
        m_customGroup->setVisible(false);
    } else {
        for (const auto &cf : device.customFields)
            addFormRow(m_customLayout, cf.key, cf.value);
        m_customGroup->setVisible(true);
    }

}

void DeviceDetailPanel::updateRuntime(const RuntimeStatus &status)
{
    if (m_currentDeviceId.isEmpty()) return;

    clearGroupBox(m_runtimeGroup);
    addFormRow(m_runtimeLayout, QStringLiteral("状态"), status.online ? QStringLiteral("🟢 在线") : QStringLiteral("🔴 离线"));
    addFormRow(m_runtimeLayout, QStringLiteral("运行时长"), status.uptime.isEmpty() ? QStringLiteral("—") : status.uptime);
    if (status.cpuUsage > 0)
        addFormRow(m_runtimeLayout, QStringLiteral("CPU 占用"), QString::number(status.cpuUsage, 'f', 1) + QStringLiteral("%"));
    if (status.memoryUsage > 0)
        addFormRow(m_runtimeLayout, QStringLiteral("内存占用"), QString::number(status.memoryUsage, 'f', 1) + QStringLiteral("%"));
    if (status.temperature > 0)
        addFormRow(m_runtimeLayout, QStringLiteral("温度"), QString::number(status.temperature, 'f', 1) + QStringLiteral(" ℃"));
    if (status.lastSeen.isValid())
        addFormRow(m_runtimeLayout, QStringLiteral("最后在线"), status.lastSeen.toString(QStringLiteral("yyyy-MM-dd hh:mm:ss")));

    m_statusBadge->setText(status.online ? QStringLiteral("🟢 在线") : QStringLiteral("🔴 离线"));
}

void DeviceDetailPanel::clear()
{
    m_currentDeviceId.clear();
    m_titleLabel->setText(QStringLiteral("选择一个设备"));
    m_statusBadge->setVisible(false);
    m_connectionBadge->setVisible(false);
    m_hwGroup->setVisible(false);
    m_netGroup->setVisible(false);
    m_runtimeGroup->setVisible(false);
    m_customGroup->setVisible(false);
    m_btnSSH->setEnabled(false);
}

// ---------- 辅助 ----------
void DeviceDetailPanel::clearGroupBox(QGroupBox *box)
{
    if (!box) return;
    QFormLayout *fl = qobject_cast<QFormLayout *>(box->layout());
    if (!fl) return;
    while (fl->rowCount() > 0)
        fl->removeRow(0);
}

void DeviceDetailPanel::addFormRow(QFormLayout *layout, const QString &label, const QString &value,
                                    QLabel **outLabel)
{
    auto *lbl = new QLabel(label + QStringLiteral("："));
    auto *val = new QLabel(value.isEmpty() ? QStringLiteral("—") : value);
    val->setTextInteractionFlags(Qt::TextSelectableByMouse);
    lbl->setStyleSheet(QStringLiteral("color: #666; font-weight: bold;"));
    layout->addRow(lbl, val);
    if (outLabel)
        *outLabel = val;
}
