#include "mainwindow.h"
#include "services/devicemanager.h"
#include <QDebug>
#include "services/monitorservice.h"
#include "services/historyservice.h"

#include <QApplication>
#include <QMenuBar>
#include <QHeaderView>
#include <QMessageBox>
#include <QInputDialog>
#include <QDesktopServices>
#include <QUrl>
#include <QFileDialog>
#include <QRegularExpression>
#include <QFormLayout>
#include <QDialogButtonBox>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFile>
#include <QTextStream>
#include <QJsonDocument>
#include <QJsonArray>
#include <QTextDocument>
#include <QPrinter>

// ======================================================================
//  IPv4 地址正则验证
// ======================================================================
static bool isValidIPv4(const QString &ip)
{
    static const QRegularExpression re(
        R"(^((25[0-5]|2[0-4]\d|1\d{2}|[1-9]?\d)\.){3}(25[0-5]|2[0-4]\d|1\d{2}|[1-9]?\d)$)");
    return re.match(ip.trimmed()).hasMatch();
}

// ======================================================================
//  BoardEditDialog — 添加 / 编辑设备弹窗
// ======================================================================
BoardEditDialog::BoardEditDialog(const DeviceInfo &device, bool isAdd, QWidget *parent)
    : QDialog(parent)
{
    setupUI(device, isAdd);
}

void BoardEditDialog::setupUI(const DeviceInfo &device, bool isAdd)
{
    setWindowTitle(isAdd ? QStringLiteral("添加设备") : QStringLiteral("编辑设备配置 - %1").arg(device.name));
    setMinimumWidth(460);

    auto *mainLayout = new QVBoxLayout(this);
    auto *form = new QFormLayout();

    // --- 板卡名称 ---
    if (isAdd) {
        m_nameEdit = new QLineEdit(device.name, this);
        m_nameEdit->setPlaceholderText(QStringLiteral("例如：RK3588"));
        QFont boldFont = m_nameEdit->font();
        boldFont.setBold(true);
        boldFont.setPointSize(12);
        m_nameEdit->setFont(boldFont);
        form->addRow(QStringLiteral("板卡名称："), m_nameEdit);
        m_nameLabel = nullptr;
    } else {
        m_nameLabel = new QLabel(device.name, this);
        QFont boldFont = m_nameLabel->font();
        boldFont.setBold(true);
        boldFont.setPointSize(12);
        m_nameLabel->setFont(boldFont);
        form->addRow(QStringLiteral("板卡名称："), m_nameLabel);
        m_nameEdit = nullptr;
    }

    // --- 设备型号 ---
    m_typeEdit = new QLineEdit(device.deviceType, this);
    m_typeEdit->setPlaceholderText(QStringLiteral("如 RV1103 / RK3568 / RK3588"));
    form->addRow(QStringLiteral("设备型号："), m_typeEdit);

    // --- 连接方式 ---
    m_connTypeCombo = new QComboBox(this);
    m_connTypeCombo->addItem(connectionTypeIcon(ConnectionType::Manual) + QStringLiteral(" Manual"), static_cast<int>(ConnectionType::Manual));
    m_connTypeCombo->addItem(connectionTypeIcon(ConnectionType::ADB_USB) + QStringLiteral(" ADB/USB"), static_cast<int>(ConnectionType::ADB_USB));
    m_connTypeCombo->addItem(connectionTypeIcon(ConnectionType::ADB_TCP) + QStringLiteral(" ADB/TCP"), static_cast<int>(ConnectionType::ADB_TCP));
    m_connTypeCombo->addItem(connectionTypeIcon(ConnectionType::SSH) + QStringLiteral(" SSH"), static_cast<int>(ConnectionType::SSH));
    m_connTypeCombo->setCurrentIndex(static_cast<int>(device.connectionType));
    form->addRow(QStringLiteral("连接方式："), m_connTypeCombo);

    // 连接目标
    m_connTargetEdit = new QLineEdit(device.connectionTarget, this);
    m_connTargetEdit->setPlaceholderText(QStringLiteral("ADB serial / SSH host:port"));
    form->addRow(QStringLiteral("连接目标："), m_connTargetEdit);

    // --- IP 地址 ---
    m_ipEdit = new QLineEdit(device.network.ipAddress, this);
    m_ipEdit->setPlaceholderText(QStringLiteral("例如：192.168.1.100"));
    m_ipEdit->setValidator(new QRegularExpressionValidator(
        QRegularExpression(R"(^(\d{1,3}\.){0,3}\d{0,3}$)"), m_ipEdit));
    form->addRow(QStringLiteral("IP 地址："), m_ipEdit);

    // --- 子网掩码 ---
    m_subnetCombo = new QComboBox(this);
    m_subnetCombo->setEditable(true);
    m_subnetCombo->addItems({
        QStringLiteral("255.255.255.0"),
        QStringLiteral("255.255.0.0"),
        QStringLiteral("255.0.0.0"),
        QStringLiteral("255.255.255.128"),
        QStringLiteral("255.255.255.192"),
        QStringLiteral("255.255.255.224"),
        QStringLiteral("255.255.255.240"),
        QStringLiteral("255.255.255.248"),
        QStringLiteral("255.255.255.252")
    });
    if (!device.network.subnetMask.isEmpty())
        m_subnetCombo->setCurrentText(device.network.subnetMask);
    form->addRow(QStringLiteral("子网掩码："), m_subnetCombo);

    // --- 网关 ---
    m_gatewayEdit = new QLineEdit(device.network.gateway, this);
    m_gatewayEdit->setPlaceholderText(QStringLiteral("例如：192.168.1.1"));
    m_gatewayEdit->setValidator(new QRegularExpressionValidator(
        QRegularExpression(R"(^(\d{1,3}\.){0,3}\d{0,3}$)"), m_gatewayEdit));
    form->addRow(QStringLiteral("网关地址："), m_gatewayEdit);

    // --- DNS ---
    m_dnsEdit = new QLineEdit(device.network.dns, this);
    m_dnsEdit->setPlaceholderText(QStringLiteral("例如：8.8.8.8"));
    m_dnsEdit->setValidator(new QRegularExpressionValidator(
        QRegularExpression(R"(^(\d{1,3}\.){0,3}\d{0,3}$)"), m_dnsEdit));
    form->addRow(QStringLiteral("DNS："), m_dnsEdit);

    // --- 用途 ---
    QString purposeVal;
    for (const auto &cf : device.customFields) {
        if (cf.key == QStringLiteral("PURPOSE")) { purposeVal = cf.value; break; }
    }
    m_purposeEdit = new QLineEdit(purposeVal, this);
    m_purposeEdit->setPlaceholderText(QStringLiteral("板子用途，如：人脸识别网关"));
    form->addRow(QStringLiteral("用途："), m_purposeEdit);

    mainLayout->addLayout(form);

    // --- 确定 / 取消 按钮 ---
    auto *btnBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    btnBox->button(QDialogButtonBox::Ok)->setText(QStringLiteral("确定"));
    btnBox->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("取消"));
    mainLayout->addWidget(btnBox);

    connect(btnBox, &QDialogButtonBox::accepted, this, [this, isAdd]() {
        if (!validate()) return;
        accept();
    });
    connect(btnBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

bool BoardEditDialog::validate()
{
    // 添加模式下检查名称
    if (m_nameEdit && m_nameEdit->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("验证失败"), QStringLiteral("板卡名称不能为空！"));
        m_nameEdit->setFocus();
        return false;
    }
    QString ip = m_ipEdit->text().trimmed();
    if (!isValidIPv4(ip)) {
        QMessageBox::warning(this, QStringLiteral("验证失败"),
                             QStringLiteral("IP 地址 \"%1\" 格式不正确！\n请输入有效的 IPv4 地址。").arg(ip));
        m_ipEdit->setFocus();
        return false;
    }
    QString mask = m_subnetCombo->currentText().trimmed();
    if (!isValidIPv4(mask)) {
        QMessageBox::warning(this, QStringLiteral("验证失败"),
                             QStringLiteral("子网掩码 \"%1\" 格式不正确！").arg(mask));
        m_subnetCombo->setFocus();
        return false;
    }
    QString gw = m_gatewayEdit->text().trimmed();
    if (!gw.isEmpty() && !isValidIPv4(gw)) {
        QMessageBox::warning(this, QStringLiteral("验证失败"),
                             QStringLiteral("网关地址 \"%1\" 格式不正确！").arg(gw));
        m_gatewayEdit->setFocus();
        return false;
    }
    QString dns = m_dnsEdit->text().trimmed();
    if (!dns.isEmpty() && !isValidIPv4(dns)) {
        QMessageBox::warning(this, QStringLiteral("验证失败"),
                             QStringLiteral("DNS \"%1\" 格式不正确！").arg(dns));
        m_dnsEdit->setFocus();
        return false;
    }
    return true;
}

DeviceInfo BoardEditDialog::getDevice() const
{
    DeviceInfo d;
    d.name       = m_nameEdit ? m_nameEdit->text().trimmed() : m_nameLabel->text();
    d.deviceType = m_typeEdit->text().trimmed();
    d.connectionType = static_cast<ConnectionType>(m_connTypeCombo->currentData().toInt());
    d.connectionTarget = m_connTargetEdit->text().trimmed();
    d.network.ipAddress  = m_ipEdit->text().trimmed();
    d.network.subnetMask = m_subnetCombo->currentText().trimmed();
    d.network.gateway    = m_gatewayEdit->text().trimmed();
    d.network.dns        = m_dnsEdit->text().trimmed();
    // 用途写回 customFields
    QString purpose = m_purposeEdit->text().trimmed();
    d.customFields.clear();
    if (!purpose.isEmpty())
        d.customFields.append({ QStringLiteral("PURPOSE"), purpose });
    return d;
}

// ======================================================================
//  MainWindow — 主窗口
// ======================================================================
MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent),
      m_monitor(nullptr),
      m_pingProcess(nullptr)
{
    setWindowTitle(QStringLiteral("开发板 IP 管理"));
    resize(1200, 520);
    setupUI();
    setupMenuBar();
    connectSignals();

    // 初始化数据
    DeviceManager::instance()->loadFromFile();
    HistoryService::instance()->load();
    reloadTableFromManager();

    // 启动监控服务（每 30 秒轮询一次在线状态）
    m_monitor = new MonitorService(this);
    connect(m_monitor, &MonitorService::scanProgress, this, &MainWindow::onScanProgress);
    connect(m_monitor, &MonitorService::scanFinished, this, &MainWindow::onScanFinished);
    m_monitor->start(1000);

    // 历史面板（弹窗形式）
    m_historyPanel  = nullptr;
    m_historyDialog = nullptr;
}

MainWindow::~MainWindow() {}

// ========================== UI 搭建 ==========================
void MainWindow::setupUI()
{
    auto *central = new QWidget(this);
    setCentralWidget(central);
    auto *mainLayout = new QVBoxLayout(central);
    mainLayout->setContentsMargins(12, 12, 12, 12);
    mainLayout->setSpacing(10);

    // ---- 标题栏 + 按钮 ----
    auto *headerLayout = new QHBoxLayout();
    auto *titleLabel = new QLabel(QStringLiteral("开发板 IP 管理"));
    QFont titleFont = titleLabel->font();
    titleFont.setPointSize(18);
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);
    headerLayout->addWidget(titleLabel);
    headerLayout->addStretch();

    auto makeBtn = [](const QString &text, const QString &bg) {
        auto *btn = new QPushButton(text);
        btn->setStyleSheet(
            QString("QPushButton { background: %1; color: white; border-radius: 4px; "
                    "padding: 8px 16px; font-weight: bold; font-size: 13px; }"
                    "QPushButton:hover { opacity: 0.85; }"
                    "QPushButton:disabled { background: #CCC; color: #888; }").arg(bg));
        btn->setFixedHeight(34);
        return btn;
    };

    m_btnAdd    = makeBtn(QStringLiteral("添加"),  QStringLiteral("#107C10"));
    m_btnEdit   = makeBtn(QStringLiteral("编辑"),  QStringLiteral("#EAA300"));
    m_btnDelete = makeBtn(QStringLiteral("删除"),  QStringLiteral("#D13438"));
    m_btnScan   = makeBtn(QStringLiteral("扫描"),  QStringLiteral("#6A0DAD"));
    m_btnExport = makeBtn(QStringLiteral("导出"),  QStringLiteral("#2B579A"));

    m_btnBatchDelete = makeBtn(QStringLiteral("批量删除"), QStringLiteral("#8B0000"));
    m_btnBatchPing   = makeBtn(QStringLiteral("批量Ping"), QStringLiteral("#6A0DAD"));

    m_btnEdit->setEnabled(false);
    m_btnDelete->setEnabled(false);

    headerLayout->addWidget(m_btnAdd);
    headerLayout->addWidget(m_btnEdit);
    headerLayout->addWidget(m_btnDelete);
    headerLayout->addWidget(m_btnScan);
    headerLayout->addWidget(m_btnExport);
    headerLayout->addWidget(m_btnBatchDelete);
    headerLayout->addWidget(m_btnBatchPing);

    mainLayout->addLayout(headerLayout);

    // ---- 筛选栏 ----
    m_filterBar = new FilterBar(this);
    mainLayout->addWidget(m_filterBar);

    // ---- 左右分栏 ----
    m_splitter = new QSplitter(Qt::Horizontal, this);

    // 左：表格
    m_tableModel = new DeviceTableModel(this);
    m_proxyModel = new DeviceFilterProxyModel(this);
    m_proxyModel->setSourceModel(m_tableModel);
    m_proxyModel->setFilterCaseSensitivity(Qt::CaseInsensitive);
    m_proxyModel->setFilterKeyColumn(-1);  // 全局搜索

    m_tableView = new QTableView();
    m_tableView->setModel(m_proxyModel);
    m_tableView->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tableView->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_tableView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tableView->setAlternatingRowColors(false);
    m_tableView->verticalHeader()->setVisible(false);
    m_tableView->verticalHeader()->setDefaultSectionSize(44);
    m_tableView->setSortingEnabled(true);
    m_tableView->setContextMenuPolicy(Qt::CustomContextMenu);
    m_tableView->setMinimumHeight(100);

    // 列宽
    auto *hdr = m_tableView->horizontalHeader();
    hdr->setSectionResizeMode(DeviceTableModel::ColStatus,     QHeaderView::Fixed);
    hdr->resizeSection(DeviceTableModel::ColStatus, 60);
    hdr->setSectionResizeMode(DeviceTableModel::ColName,       QHeaderView::Stretch);
    hdr->setSectionResizeMode(DeviceTableModel::ColType,       QHeaderView::ResizeToContents);
    hdr->setSectionResizeMode(DeviceTableModel::ColConnection, QHeaderView::ResizeToContents);
    hdr->setSectionResizeMode(DeviceTableModel::ColIP,         QHeaderView::ResizeToContents);
    hdr->setSectionResizeMode(DeviceTableModel::ColMAC,        QHeaderView::ResizeToContents);
    hdr->setSectionResizeMode(DeviceTableModel::ColCPU,        QHeaderView::ResizeToContents);
    hdr->setSectionResizeMode(DeviceTableModel::ColMemory,     QHeaderView::ResizeToContents);
    hdr->setSectionResizeMode(DeviceTableModel::ColUptime,     QHeaderView::ResizeToContents);

    m_splitter->addWidget(m_tableView);

    // 右：详情面板
    m_detailPanel = new DeviceDetailPanel();
    m_detailPanel->setMinimumWidth(300);
    m_detailPanel->setMaximumWidth(420);
    m_splitter->addWidget(m_detailPanel);

    m_splitter->setStretchFactor(0, 1);
    m_splitter->setStretchFactor(1, 0);

    mainLayout->addWidget(m_splitter, 1);

    // ---- 底部状态栏 ----
    auto *bottomLayout = new QHBoxLayout();
    m_statusLabel = new QLabel(QStringLiteral("就绪"));
    bottomLayout->addWidget(m_statusLabel);
    bottomLayout->addStretch();

    m_onlineCountLabel  = new QLabel();
    m_offlineCountLabel = new QLabel();
    bottomLayout->addWidget(m_onlineCountLabel);
    bottomLayout->addWidget(m_offlineCountLabel);

    mainLayout->addLayout(bottomLayout);

    // ---- 右键菜单 ----
    m_contextMenu = new QMenu(this);
    m_contextMenu->addAction(QStringLiteral("SSH 连接"),  this, &MainWindow::onSSHConnect);
    m_contextMenu->addSeparator();
    m_contextMenu->addAction(QStringLiteral("Ping 检测"), this, &MainWindow::onPingCheck);
}

void MainWindow::setupMenuBar()
{
    auto *fileMenu = menuBar()->addMenu(QStringLiteral("文件(&F)"));
    fileMenu->addAction(QStringLiteral("退出(&Q)"), QKeySequence::Quit, this, &QWidget::close);

    auto *devMenu = menuBar()->addMenu(QStringLiteral("设备(&D)"));
    devMenu->addAction(QStringLiteral("添加(&A)"), this, &MainWindow::onAdd);
    devMenu->addAction(QStringLiteral("编辑(&E)"), this, &MainWindow::onEdit);
    devMenu->addAction(QStringLiteral("删除(&D)"), this, &MainWindow::onDelete);
    devMenu->addSeparator();
    devMenu->addAction(QStringLiteral("一键扫描(&S)"), this, &MainWindow::onScan);
    devMenu->addAction(QStringLiteral("批量删除"), this, &MainWindow::onBatchDelete);
    devMenu->addAction(QStringLiteral("批量Ping"), this, &MainWindow::onBatchPing);
    devMenu->addSeparator();
    devMenu->addAction(QStringLiteral("导出报告(&E)"), this, &MainWindow::onExport);

    auto *viewMenu = menuBar()->addMenu(QStringLiteral("视图(&V)"));
    viewMenu->addAction(QStringLiteral("操作历史(&H)"), this, &MainWindow::onShowHistory);

    auto *helpMenu = menuBar()->addMenu(QStringLiteral("帮助(&H)"));
    helpMenu->addAction(QStringLiteral("关于(&A)"), this, [this]() {
        QMessageBox::about(this, QStringLiteral("关于"),
                           QStringLiteral("开发板 IP 管理 v2.0\n\n"
                                          "管理 RV1103 / RK3568 等嵌入式开发板\n"
                                          "支持 ADB + SSH 双协议"));
    });
}

// ========================== 信号连接 ==========================
void MainWindow::connectSignals()
{
    // 按钮
    connect(m_btnAdd,    &QPushButton::clicked, this, &MainWindow::onAdd);
    connect(m_btnEdit,   &QPushButton::clicked, this, &MainWindow::onEdit);
    connect(m_btnDelete, &QPushButton::clicked, this, &MainWindow::onDelete);
    connect(m_btnScan,   &QPushButton::clicked, this, &MainWindow::onScan);
    connect(m_btnExport, &QPushButton::clicked, this, &MainWindow::onExport);
    connect(m_btnBatchDelete, &QPushButton::clicked, this, &MainWindow::onBatchDelete);
    connect(m_btnBatchPing,   &QPushButton::clicked, this, &MainWindow::onBatchPing);

    // 表格选择
    connect(m_tableView->selectionModel(), &QItemSelectionModel::currentChanged,
            this, &MainWindow::onSelectionChanged);
    connect(m_tableView, &QTableView::doubleClicked,
            this, &MainWindow::onDoubleClicked);
    connect(m_tableView, &QTableView::customContextMenuRequested,
            this, &MainWindow::onCustomContextMenu);

    // 筛选
    connect(m_filterBar, &FilterBar::filterChanged, this, &MainWindow::applyFilter);

    // 详情面板按钮
    connect(m_detailPanel, &DeviceDetailPanel::sshRequested, this, [this](const QString &) {
        onSSHConnect();
    });

    // DeviceManager 信号 → 表格刷新
    auto *dm = DeviceManager::instance();
    connect(dm, &DeviceManager::listReset, this, &MainWindow::reloadTableFromManager);
    connect(dm, &DeviceManager::deviceAdded, this, [this](int) { reloadTableFromManager(); });
    connect(dm, &DeviceManager::deviceUpdated, this, [this](int index) {
        // 更新表格对应行，保留详情面板
        m_tableModel->updateDevice(index, DeviceManager::instance()->devices().at(index));
        // 如果当前选中的是该设备，同步刷新详情面板
        int srcRow = proxyRowToSource(m_tableView->currentIndex().row());
        if (srcRow == index)
            syncDetailPanel(index);
        updateStatusBar(DeviceManager::instance()->count(), 0, 0);
    });
    connect(dm, &DeviceManager::deviceRemoved, this, [this](int, const QString &) { reloadTableFromManager(); });
    // 运行时更新：仅刷新对应行，不清除详情面板
    connect(dm, &DeviceManager::runtimeChanged, this, [this](int index) {
        m_tableModel->updateRuntime(index, DeviceManager::instance()->devices().at(index).runtime);
        updateStatusBar(DeviceManager::instance()->count(), 0, 0);
        // 如果详情面板正在显示该设备，同步更新
        int proxyRow = m_tableView->currentIndex().row();
        int srcRow = proxyRowToSource(proxyRow);
        if (srcRow == index)
            m_detailPanel->updateRuntime(DeviceManager::instance()->devices().at(index).runtime);
    });
}

// ========================== 筛选 ==========================
void MainWindow::applyFilter()
{
    QString text = m_filterBar->searchText();
    int statusFilter = m_filterBar->statusFilter();

    m_proxyModel->setStatusFilter(statusFilter);
    if (text.isEmpty()) {
        m_proxyModel->setFilterFixedString(QString());
    } else {
        m_proxyModel->setFilterFixedString(text);
    }
}

int MainWindow::proxyRowToSource(int proxyRow) const
{
    if (proxyRow < 0) return -1;
    return m_proxyModel->mapToSource(m_proxyModel->index(proxyRow, 0)).row();
}

// ========================== 数据 ==========================
void MainWindow::reloadTableFromManager()
{
    m_tableModel->setDevices(DeviceManager::instance()->devices());
    applyFilter();
    updateStatusBar(DeviceManager::instance()->count(), 0, 0);
    m_detailPanel->clear();
    m_btnEdit->setEnabled(false);
    m_btnDelete->setEnabled(false);
}

void MainWindow::syncDetailPanel(int sourceRow)
{
    if (sourceRow < 0 || sourceRow >= m_tableModel->rowCount()) {
        m_detailPanel->clear();
        return;
    }
    m_detailPanel->showDevice(m_tableModel->deviceAt(sourceRow));
}

DeviceInfo MainWindow::currentDevice() const
{
    int proxyRow = m_tableView->currentIndex().row();
    int srcRow = proxyRowToSource(proxyRow);
    if (srcRow < 0) return DeviceInfo();
    return m_tableModel->deviceAt(srcRow);
}

void MainWindow::updateStatusBar(int total, int /*online*/, int /*offline*/)
{
    int online = 0, offline = 0;
    for (const auto &d : DeviceManager::instance()->devices()) {
        if (d.runtime.online) online++; else offline++;
    }
    m_statusLabel->setText(
        QStringLiteral("共 %1 台设备  |  数据文件: %2")
            .arg(total)
            .arg(DeviceManager::instance()->dataFilePath()));
    m_onlineCountLabel->setText(
        QStringLiteral("  🟢 在线: %1").arg(online));
    m_offlineCountLabel->setText(
        QStringLiteral("  🔴 离线: %1").arg(offline));
}

// ========================== 操作 ==========================
void MainWindow::onAdd()
{
    DeviceInfo empty = DeviceInfo::createDefault();
    empty.network.subnetMask = QStringLiteral("255.255.255.0");

    BoardEditDialog dlg(empty, true, this);
    if (dlg.exec() == QDialog::Accepted) {
        DeviceInfo newDev = dlg.getDevice();
        // 保留 UUID + 时间戳
        newDev.deviceId  = empty.deviceId;
        newDev.createdAt = empty.createdAt;
        newDev.updatedAt = QDateTime::currentDateTime();

        DeviceManager::instance()->addDevice(newDev);
        HistoryService::instance()->record(HistoryAction::DeviceAdded,
            newDev.name, newDev.deviceId,
            QStringLiteral("IP: %1, 型号: %2").arg(newDev.network.ipAddress, newDev.deviceType));
        m_statusLabel->setText(
            QStringLiteral("已添加: %1 (IP: %2)").arg(newDev.name, newDev.network.ipAddress));
    }
}

void MainWindow::onEdit()
{
    int srcRow = proxyRowToSource(m_tableView->currentIndex().row());
    if (srcRow < 0) return;

    DeviceInfo dev = m_tableModel->deviceAt(srcRow);
    BoardEditDialog dlg(dev, false, this);
    if (dlg.exec() == QDialog::Accepted) {
        DeviceInfo updated = dlg.getDevice();
        updated.deviceId  = dev.deviceId;
        updated.createdAt = dev.createdAt;
        updated.runtime   = dev.runtime;
        updated.hardware  = dev.hardware;
        // getDevice() 已设置了 customFields（含用途），不要覆盖
        // 对话框不编辑的 network 字段（MAC、网卡名）从原数据恢复
        updated.network.macAddress    = dev.network.macAddress;
        updated.network.interfaceName = dev.network.interfaceName;

        bool ipChanged = (dev.network.ipAddress != updated.network.ipAddress
                          || dev.network.subnetMask != updated.network.subnetMask
                          || dev.network.gateway != updated.network.gateway);

        if (ipChanged && !updated.connectionTarget.isEmpty()) {
            // IP 变更: 写文件 → ping 验证 → 确认后更新 UI
            m_statusLabel->setText(QStringLiteral("更新中... 正在写入 %1").arg(updated.name));
            qDebug() << "[Edit] pushing IP. old:" << dev.network.ipAddress << "new:" << updated.network.ipAddress;

            auto *adb = new ADBConnector(this);
            adb->applyNetworkConfig(updated.connectionTarget, updated.network,
                [this, adb, updated, srcRow, dev](bool ok, const QString &msg) {
                adb->deleteLater();
                if (ok) {
                    DeviceManager::instance()->updateDevice(srcRow, updated);
                    HistoryService::instance()->record(HistoryAction::DeviceEdited,
                        updated.name, updated.deviceId,
                        QStringLiteral("IP: %1 → %2").arg(dev.network.ipAddress, updated.network.ipAddress));
                    m_statusLabel->setText(QStringLiteral("已更新: %1").arg(updated.name));
                    // 用途推回板子（用新 IP 建 serial）
                    if (!updated.customFields.isEmpty()) {
                        QString newSerial = updated.network.ipAddress + QStringLiteral(":5555");
                        auto *adb2 = new ADBConnector(this);
                        adb2->writeBoardInfo(newSerial, updated.customFields,
                            [adb2](bool) { adb2->deleteLater(); });
                    }
                    QMessageBox::information(this, QStringLiteral("更新成功"),
                        QStringLiteral("%1\n%2").arg(updated.name, msg));
                } else {
                    m_statusLabel->setText(QStringLiteral("更新失败: %1").arg(updated.name));
                    QMessageBox::warning(this, QStringLiteral("更新失败"),
                        QStringLiteral("%1\n%2").arg(updated.name, msg));
                }
            });
        } else {
            DeviceManager::instance()->updateDevice(srcRow, updated);
            HistoryService::instance()->record(HistoryAction::DeviceEdited,
                updated.name, updated.deviceId,
                QStringLiteral("IP: %1 → %2").arg(dev.network.ipAddress, updated.network.ipAddress));
            m_statusLabel->setText(QStringLiteral("已更新: %1").arg(updated.name));
            // 用途变了就推到板子
            if (!updated.connectionTarget.isEmpty() && !updated.customFields.isEmpty()) {
                auto *adb2 = new ADBConnector(this);
                adb2->writeBoardInfo(updated.connectionTarget, updated.customFields,
                    [adb2](bool) { adb2->deleteLater(); });
            }
        }
    }
}

void MainWindow::onDelete()
{
    int srcRow = proxyRowToSource(m_tableView->currentIndex().row());
    if (srcRow < 0) return;

    const DeviceInfo &dev = m_tableModel->deviceAt(srcRow);

    QMessageBox msgBox(this);
    msgBox.setWindowTitle(QStringLiteral("确认删除"));
    msgBox.setText(QStringLiteral("确定要删除设备 \"%1\" 吗？\n\nIP: %2\n网关: %3")
                       .arg(dev.name, dev.network.ipAddress, dev.network.gateway));
    msgBox.setIcon(QMessageBox::Warning);
    msgBox.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
    msgBox.button(QMessageBox::Yes)->setText(QStringLiteral("是，删除"));
    msgBox.button(QMessageBox::No)->setText(QStringLiteral("取消"));
    msgBox.setDefaultButton(QMessageBox::No);

    if (msgBox.exec() == QMessageBox::Yes) {
        // 必须在 removeDevice 之前拷贝全部字段（removeDevice 触发信号重建表格，dev 引用会悬空）
        QString name = dev.name;
        QString ip   = dev.network.ipAddress;
        QString did  = dev.deviceId;
        DeviceManager::instance()->removeDevice(srcRow);
        HistoryService::instance()->record(HistoryAction::DeviceDeleted,
            name, did, QStringLiteral("IP: %1").arg(ip));
        m_statusLabel->setText(QStringLiteral("已删除: %1 (%2)").arg(name, ip));
    }
}

void MainWindow::onScan()
{
    m_statusLabel->setText(QStringLiteral(">>> 扫描中..."));
    m_btnScan->setEnabled(false);
    HistoryService::instance()->record(HistoryAction::ScanStarted, {}, {},
        QStringLiteral("开始扫描网络设备"));
    m_monitor->scanOnce();
}

void MainWindow::onScanProgress(const QString &message)
{
    m_statusLabel->setText(message);
}

void MainWindow::onScanFinished(int found, int updated)
{
    m_btnScan->setEnabled(true);
    reloadTableFromManager();
    HistoryService::instance()->record(HistoryAction::ScanFinished, {}, {},
        QStringLiteral("新增 %1 台, 更新 %2 台").arg(found).arg(updated));
    m_statusLabel->setText(
        QStringLiteral("扫描完成：新增 %1 台，更新 %2 台  |  共 %3 台设备")
            .arg(found).arg(updated).arg(DeviceManager::instance()->count()));
}

// ========================== 批量操作 ==========================
QList<int> MainWindow::selectedSourceRows() const
{
    QList<int> rows;
    auto *sel = m_tableView->selectionModel();
    if (!sel) return rows;
    for (const auto &idx : sel->selectedRows()) {
        int src = proxyRowToSource(idx.row());
        if (src >= 0 && !rows.contains(src))
            rows.append(src);
    }
    return rows;
}

void MainWindow::onBatchDelete()
{
    QList<int> rows = selectedSourceRows();
    if (rows.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("批量删除"), QStringLiteral("请先选择要删除的设备（Ctrl+点击多选）"));
        return;
    }

    QMessageBox msgBox(this);
    msgBox.setWindowTitle(QStringLiteral("批量删除"));
    msgBox.setText(QStringLiteral("确定要删除选中的 %1 台设备吗？此操作不可撤销。").arg(rows.size()));
    msgBox.setIcon(QMessageBox::Warning);
    msgBox.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
    msgBox.button(QMessageBox::Yes)->setText(QStringLiteral("是，批量删除"));
    msgBox.button(QMessageBox::No)->setText(QStringLiteral("取消"));
    if (msgBox.exec() != QMessageBox::Yes) return;

    // 从后往前删，避免索引变化
    std::sort(rows.begin(), rows.end(), std::greater<int>());
    for (int row : rows) {
        const auto &dev = m_tableModel->deviceAt(row);
        HistoryService::instance()->record(HistoryAction::BatchDelete,
            dev.name, dev.deviceId, QStringLiteral("IP: %1").arg(dev.network.ipAddress));
        DeviceManager::instance()->removeDevice(row);
    }
    reloadTableFromManager();
    m_statusLabel->setText(QStringLiteral("批量删除完成：%1 台设备").arg(rows.size()));
}

void MainWindow::onBatchPing()
{
    QList<int> rows = selectedSourceRows();
    if (rows.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("批量Ping"), QStringLiteral("请先选择要检测的设备（Ctrl+点击多选）"));
        return;
    }

    int reachable = 0;
    int unreachable = 0;
    for (int row : rows) {
        const auto &dev = m_tableModel->deviceAt(row);
        if (dev.network.ipAddress.isEmpty()) continue;

        QProcess proc;
        proc.start(QStringLiteral("ping"), { QStringLiteral("-c"), QStringLiteral("1"),
                   QStringLiteral("-W"), QStringLiteral("1"), dev.network.ipAddress });
        proc.waitForFinished(2000);
        if (proc.exitCode() == 0) reachable++;
        else unreachable++;
    }
    m_statusLabel->setText(
        QStringLiteral("批量Ping完成: ✅ %1 可达, ❌ %2 不可达").arg(reachable).arg(unreachable));
    HistoryService::instance()->record(HistoryAction::BatchPing, {}, {},
        QStringLiteral("%1 台设备: ✅%2 ❌%3").arg(rows.size()).arg(reachable).arg(unreachable));
}

void MainWindow::onBatchExportCsv()
{
    QList<int> rows = selectedSourceRows();
    if (rows.isEmpty()) {
        onExport();
        return;
    }

    QString filePath = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出选中设备"), QStringLiteral("selected_devices.csv"),
        QStringLiteral("CSV 表格 (*.csv);;Markdown 表格 (*.md);;HTML 网页 (*.html)"));
    if (filePath.isEmpty()) return;

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) return;
    QTextStream out(&file);

    if (filePath.endsWith(QStringLiteral(".html"))) {
        out << "<html><head><meta charset='utf-8'><style>"
               "table{border-collapse:collapse}th{background:#333;color:#fff;padding:8px}"
               "td{border:1px solid #ccc;padding:6px;text-align:center}"
               "</style></head><body><table>"
               "<tr><th>名称</th><th>型号</th><th>IP</th><th>子网</th><th>网关</th>"
               "<th>在线</th><th>CPU%</th><th>备注</th></tr>\n";
        for (int row : rows) {
            const auto &d = m_tableModel->deviceAt(row);
            out << QString("<tr><td>%1</td><td>%2</td><td>%3</td><td>%4</td><td>%5</td>"
                           "<td>%6</td><td>%7</td><td>%8</td></tr>\n")
                       .arg(d.name, d.deviceType, d.network.ipAddress,
                            d.network.subnetMask, d.network.gateway,
                            d.runtime.online ? QStringLiteral("在线") : QStringLiteral("离线"),
                            d.runtime.cpuUsage > 0 ? QString::number(d.runtime.cpuUsage, 'f', 1) + "%" : "—",
                            d.notes);
        }
        out << "</table></body></html>\n";
    } else if (filePath.endsWith(QStringLiteral(".md"))) {
        out << "| 名称 | 型号 | IP | 状态 | CPU% | 备注 |\n";
        out << "|------|------|----|------|------|------|\n";
        for (int row : rows) {
            const auto &d = m_tableModel->deviceAt(row);
            out << QString("| %1 | %2 | %3 | %4 | %5 | %6 |\n")
                       .arg(d.name, d.deviceType, d.network.ipAddress,
                            d.runtime.online ? QStringLiteral("在线") : QStringLiteral("离线"),
                            d.runtime.cpuUsage > 0 ? QString::number(d.runtime.cpuUsage, 'f', 1) + "%" : "—",
                            d.notes);
        }
    } else {
        out << QStringLiteral("名称,型号,IP地址,子网掩码,网关,在线,CPU%,备注\n");
        for (int row : rows) {
            const auto &d = m_tableModel->deviceAt(row);
            out << QString("\"%1\",\"%2\",\"%3\",\"%4\",\"%5\",\"%6\",\"%7\",\"%8\"\n")
                       .arg(d.name, d.deviceType, d.network.ipAddress,
                            d.network.subnetMask, d.network.gateway,
                            d.runtime.online ? QStringLiteral("在线") : QStringLiteral("离线"),
                            d.runtime.cpuUsage > 0 ? QString::number(d.runtime.cpuUsage, 'f', 1) + "%" : "—",
                            d.notes);
        }
    }
    file.close();
    HistoryService::instance()->record(HistoryAction::BatchExport, {}, {},
        QStringLiteral("导出选中 %1 台设备").arg(rows.size()));
    m_statusLabel->setText(QStringLiteral("已导出 %1 台: %2").arg(rows.size()).arg(filePath));
}

// ========================== 历史面板 ==========================
void MainWindow::onShowHistory()
{
    if (!m_historyDialog) {
        m_historyDialog = new QDialog(this);
        m_historyDialog->setWindowTitle(QStringLiteral("操作历史"));
        m_historyDialog->resize(700, 500);
        auto *layout = new QVBoxLayout(m_historyDialog);
        layout->setContentsMargins(0, 0, 0, 0);
        m_historyPanel = new HistoryPanel(m_historyDialog);
        layout->addWidget(m_historyPanel);
    }
    m_historyPanel->refresh();
    m_historyDialog->show();
    m_historyDialog->raise();
}

void MainWindow::onExport()
{
    HistoryService::instance()->record(HistoryAction::ExportDone, {}, {},
        QStringLiteral("导出设备报告"));

    QString filePath = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出报告"),
        QStringLiteral("device_report.csv"),
        QStringLiteral("CSV 表格 (*.csv);;Markdown 表格 (*.md);;HTML 网页 (*.html);;PDF 文档 (*.pdf)"));

    if (filePath.isEmpty()) return;

    if (filePath.endsWith(QStringLiteral(".pdf"))) {
        exportToPdf(filePath);
        return;
    }

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QMessageBox::warning(this, QStringLiteral("导出失败"), QStringLiteral("无法写入文件: %1").arg(filePath));
        return;
    }

    QTextStream out(&file);

    if (filePath.endsWith(QStringLiteral(".html"))) {
        out << buildHtmlReport();
    } else if (filePath.endsWith(QStringLiteral(".md"))) {
        out << buildMarkdownReport();
    } else {
        out << buildCsvReport();
    }
    file.close();
    m_statusLabel->setText(QStringLiteral("已导出: %1").arg(filePath));
}

// ========================== 表格交互 ==========================
void MainWindow::onSelectionChanged()
{
    int srcRow = proxyRowToSource(m_tableView->currentIndex().row());
    bool hasSel = (srcRow >= 0);
    m_btnEdit->setEnabled(hasSel);
    m_btnDelete->setEnabled(hasSel);

    if (hasSel)
        syncDetailPanel(srcRow);
    else
        m_detailPanel->clear();
}

void MainWindow::onDoubleClicked(const QModelIndex &index)
{
    Q_UNUSED(index)
    onEdit();
}

void MainWindow::onCustomContextMenu(const QPoint &pos)
{
    QModelIndex idx = m_tableView->indexAt(pos);
    if (!idx.isValid()) return;
    // 确保该行被选中
    m_tableView->selectRow(idx.row());
    m_contextMenu->popup(m_tableView->viewport()->mapToGlobal(pos));
}

// ========================== 右键菜单操作 ==========================
// ========================== 报表生成辅助 ==========================
QString MainWindow::buildHtmlReport() const
{
    QString html;
    QTextStream out(&html);
    out << "<html><head><meta charset='utf-8'><title>设备报告</title>"
           "<style>body{font-family:sans-serif;margin:20px}"
           "table{border-collapse:collapse;width:100%}"
           "th{background:#333;color:#fff;padding:8px}"
           "td{border:1px solid #ccc;padding:6px;text-align:center}"
           "tr:nth-child(even){background:#f9f9f9}"
           "</style></head><body>\n";
    out << "<h1>开发板 IP 管理报告</h1>\n";
    out << "<p>生成时间: " << QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd hh:mm:ss")) << "</p>\n";
    out << "<table><tr><th>名称</th><th>型号</th><th>IP</th><th>子网</th><th>网关</th>"
           "<th>在线</th><th>CPU%</th><th>内存%</th><th>运行时长</th><th>备注</th></tr>\n";
    for (const auto &d : DeviceManager::instance()->devices()) {
        out << QString("<tr><td>%1</td><td>%2</td><td>%3</td><td>%4</td><td>%5</td>"
                       "<td>%6</td><td>%7</td><td>%8</td><td>%9</td><td>%10</td></tr>\n")
                   .arg(d.name, d.deviceType, d.network.ipAddress,
                        d.network.subnetMask, d.network.gateway,
                        d.runtime.online ? QStringLiteral("在线") : QStringLiteral("离线"),
                        d.runtime.cpuUsage > 0 ? QString::number(d.runtime.cpuUsage, 'f', 1) + "%" : "—",
                        d.runtime.memoryUsage > 0 ? QString::number(d.runtime.memoryUsage, 'f', 1) + "%" : "—",
                        d.runtime.uptime.isEmpty() ? "—" : d.runtime.uptime,
                        d.notes);
    }
    out << "</table>\n</body></html>\n";
    return html;
}

QString MainWindow::buildMarkdownReport() const
{
    QString md;
    QTextStream out(&md);
    out << "# 开发板 IP 管理报告\n\n";
    out << "> 生成时间: " << QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd hh:mm:ss")) << "\n\n";

    // Markdown 表格头 + 分隔线
    out << "| 名称 | 型号 | IP 地址 | 子网掩码 | 网关 | 状态 | CPU% | 内存% | 运行时长 | 备注 |\n";
    out << "|------|------|---------|----------|------|------|------|-------|----------|------|\n";

    for (const auto &d : DeviceManager::instance()->devices()) {
        out << QString("| %1 | %2 | %3 | %4 | %5 | %6 | %7 | %8 | %9 | %10 |\n")
                   .arg(d.name, d.deviceType, d.network.ipAddress,
                        d.network.subnetMask, d.network.gateway,
                        d.runtime.online ? QStringLiteral("🟢 在线") : QStringLiteral("🔴 离线"),
                        d.runtime.cpuUsage > 0 ? QString::number(d.runtime.cpuUsage, 'f', 1) + "%" : "—",
                        d.runtime.memoryUsage > 0 ? QString::number(d.runtime.memoryUsage, 'f', 1) + "%" : "—",
                        d.runtime.uptime.isEmpty() ? "—" : d.runtime.uptime,
                        d.notes);
    }
    out << QString("\n> 共 %1 台设备\n").arg(DeviceManager::instance()->count());
    return md;
}

QString MainWindow::buildCsvReport() const
{
    QString csv;
    QTextStream out(&csv);
    out << QStringLiteral("名称,型号,IP地址,子网掩码,网关,DNS,MAC,状态,CPU%,内存%,运行时长,备注\n");
    for (const auto &d : DeviceManager::instance()->devices()) {
        out << QString("\"%1\",\"%2\",\"%3\",\"%4\",\"%5\",\"%6\",\"%7\",\"%8\",\"%9\",\"%10\",\"%11\",\"%12\"\n")
                   .arg(d.name, d.deviceType, d.network.ipAddress,
                        d.network.subnetMask, d.network.gateway, d.network.dns,
                        d.hardware.macAddress,
                        d.runtime.online ? QStringLiteral("在线") : QStringLiteral("离线"),
                        QString::number(d.runtime.cpuUsage, 'f', 1),
                        QString::number(d.runtime.memoryUsage, 'f', 1),
                        d.runtime.uptime, d.notes);
    }
    return csv;
}

void MainWindow::exportToPdf(const QString &filePath)
{
    QTextDocument doc;
    doc.setHtml(buildHtmlReport());
    doc.setPageSize(QSizeF(210, 297));  // A4 mm

    QPrinter printer(QPrinter::HighResolution);
    printer.setOutputFormat(QPrinter::PdfFormat);
    printer.setOutputFileName(filePath);
    printer.setPageSize(QPageSize(QPageSize::A4));
    doc.print(&printer);

    HistoryService::instance()->record(HistoryAction::ExportDone, {}, {},
        QStringLiteral("导出 PDF 报告"));
    m_statusLabel->setText(QStringLiteral("PDF 已导出: %1").arg(filePath));
}

void MainWindow::onSSHConnect()
{
    DeviceInfo dev = currentDevice();
    if (dev.network.ipAddress.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("SSH 连接"), QStringLiteral("该设备未配置 IP 地址。"));
        return;
    }

    QString ip = dev.network.ipAddress;
    // 用 x-terminal-emulator 打开新终端执行 ssh（跳过 host key 检查，开发板场景）
    QStringList args;
    args << QStringLiteral("-e") << QStringLiteral("ssh")
         << QStringLiteral("-o") << QStringLiteral("StrictHostKeyChecking=no")
         << QStringLiteral("-o") << QStringLiteral("UserKnownHostsFile=/dev/null")
         << QStringLiteral("root@%1").arg(ip);

    if (!QProcess::startDetached(QStringLiteral("x-terminal-emulator"), args)) {
        // fallback: 提示用户手动复制
        QMessageBox::information(this, QStringLiteral("SSH 连接"),
                                 QStringLiteral("请手动在终端执行:\nssh root@%1").arg(ip));
        HistoryService::instance()->record(HistoryAction::SSHConnect, dev.name, dev.deviceId,
            QStringLiteral("SSH 连接失败: %1").arg(ip));
    } else {
        m_statusLabel->setText(QStringLiteral("已打开 SSH 终端: root@%1").arg(ip));
        HistoryService::instance()->record(HistoryAction::SSHConnect, dev.name, dev.deviceId,
            QStringLiteral("SSH root@%1").arg(ip));
    }
}

void MainWindow::onPingCheck()
{
    DeviceInfo dev = currentDevice();
    if (dev.network.ipAddress.isEmpty()) return;

    if (!m_pingProcess)
        m_pingProcess = new QProcess(this);

    QString devName = dev.name;
    QString devId = dev.deviceId;
    connect(m_pingProcess, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this, devName, devId](int exitCode, QProcess::ExitStatus) {
        QString ip = currentDevice().network.ipAddress;
        if (exitCode == 0) {
            m_statusLabel->setText(QStringLiteral("Ping %1 → ✅ 可达").arg(ip));
            HistoryService::instance()->record(HistoryAction::PingCheck, devName, devId,
                QStringLiteral("Ping %1 → 可达").arg(ip));
        } else {
            m_statusLabel->setText(QStringLiteral("Ping %1 → ❌ 不可达").arg(ip));
            HistoryService::instance()->record(HistoryAction::PingCheck, devName, devId,
                QStringLiteral("Ping %1 → 不可达").arg(ip));
        }
    }, Qt::SingleShotConnection);

    m_pingProcess->start(QStringLiteral("ping"), { QStringLiteral("-c"), QStringLiteral("2"),
                          QStringLiteral("-W"), QStringLiteral("1"), dev.network.ipAddress });
}
