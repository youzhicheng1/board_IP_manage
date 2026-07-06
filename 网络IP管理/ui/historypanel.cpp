#include "historypanel.h"
#include "services/historyservice.h"
#include <QHeaderView>
#include <QMessageBox>
#include <QFont>
#include <QTimer>

HistoryPanel::HistoryPanel(QWidget *parent)
    : QWidget(parent)
{
    setupUI();
}

void HistoryPanel::setupUI()
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(10);

    // 标题
    auto *header = new QHBoxLayout();
    auto *title = new QLabel(QStringLiteral("📋 操作历史"));
    QFont tf = title->font();
    tf.setPointSize(16);
    tf.setBold(true);
    title->setFont(tf);
    header->addWidget(title);
    header->addStretch();

    m_countLabel = new QLabel();
    header->addWidget(m_countLabel);
    layout->addLayout(header);

    // 筛选栏
    auto *filterRow = new QHBoxLayout();
    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setPlaceholderText(QStringLiteral("搜索历史记录..."));
    m_searchEdit->setClearButtonEnabled(true);
    m_searchEdit->setFixedHeight(30);
    m_searchEdit->setStyleSheet(
        QStringLiteral("QLineEdit { border: 1px solid #CCC; border-radius: 4px; padding: 2px 8px; }"));

    m_typeCombo = new QComboBox(this);
    m_typeCombo->addItem(QStringLiteral("全部"), -1);
    m_typeCombo->addItem(actionIcon(HistoryAction::DeviceAdded) + QStringLiteral(" 添加"), static_cast<int>(HistoryAction::DeviceAdded));
    m_typeCombo->addItem(actionIcon(HistoryAction::DeviceEdited) + QStringLiteral(" 编辑"), static_cast<int>(HistoryAction::DeviceEdited));
    m_typeCombo->addItem(actionIcon(HistoryAction::DeviceDeleted) + QStringLiteral(" 删除"), static_cast<int>(HistoryAction::DeviceDeleted));
    m_typeCombo->addItem(actionIcon(HistoryAction::ScanFinished) + QStringLiteral(" 扫描"), static_cast<int>(HistoryAction::ScanFinished));
    m_typeCombo->addItem(actionIcon(HistoryAction::ExportDone) + QStringLiteral(" 导出"), static_cast<int>(HistoryAction::ExportDone));
    m_typeCombo->setFixedHeight(30);

    m_btnClear = new QPushButton(QStringLiteral("清空记录"));
    m_btnClear->setStyleSheet(
        QStringLiteral("QPushButton { background: #D13438; color: white; border-radius: 4px; "
                       "padding: 4px 12px; } QPushButton:hover { background: #B92B2F; }"));
    m_btnClear->setFixedHeight(30);

    filterRow->addWidget(m_searchEdit, 1);
    filterRow->addWidget(m_typeCombo);
    filterRow->addWidget(m_btnClear);
    layout->addLayout(filterRow);

    // 表格
    m_table = new QTableWidget(0, 4, this);
    m_table->setHorizontalHeaderLabels({
        QStringLiteral("时间"), QStringLiteral("操作"), QStringLiteral("设备"), QStringLiteral("详情")
    });
    auto *hdr = m_table->horizontalHeader();
    hdr->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    hdr->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    hdr->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    hdr->setStretchLastSection(true);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(true);
    m_table->verticalHeader()->setVisible(false);
    m_table->verticalHeader()->setDefaultSectionSize(36);
    m_table->setSortingEnabled(false);
    layout->addWidget(m_table, 1);

    // 信号
    auto doFilter = [this]() { refresh(); };
    connect(m_searchEdit, &QLineEdit::textChanged, this, [this, doFilter]() {
        QTimer::singleShot(200, this, doFilter);
    });
    connect(m_typeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, doFilter);
    connect(m_btnClear, &QPushButton::clicked, this, [this]() {
        auto *hs = HistoryService::instance();
        if (hs->entries().isEmpty()) return;
        QMessageBox msgBox(this);
        msgBox.setWindowTitle(QStringLiteral("确认"));
        msgBox.setText(QStringLiteral("清空所有历史记录？"));
        msgBox.setIcon(QMessageBox::Warning);
        msgBox.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
        msgBox.button(QMessageBox::Yes)->setText(QStringLiteral("是"));
        msgBox.button(QMessageBox::No)->setText(QStringLiteral("否"));
        if (msgBox.exec() == QMessageBox::Yes) {
            hs->clear();
            refresh();
        }
    });

    connect(m_table, &QTableWidget::cellDoubleClicked, this, [this](int row, int /*col*/) {
        auto *item = m_table->item(row, 3);
        if (item) {
            QString deviceId = item->data(Qt::UserRole).toString();
            if (!deviceId.isEmpty())
                emit deviceClicked(deviceId);
        }
    });
}

void HistoryPanel::refresh()
{
    auto *hs = HistoryService::instance();
    QString keyword = m_searchEdit->text().trimmed();
    int actionType = m_typeCombo->currentData().toInt();

    QList<HistoryEntry> list;
    if (!keyword.isEmpty())
        list = hs->search(keyword);
    else if (actionType >= 0)
        list = hs->filterByAction(static_cast<HistoryAction>(actionType));
    else
        list = hs->entries();

    m_countLabel->setText(QStringLiteral("共 %1 条").arg(list.size()));
    loadEntries(list);
}

void HistoryPanel::loadEntries(const QList<HistoryEntry> &entries)
{
    m_table->setRowCount(0);
    m_table->setRowCount(entries.size());

    for (int i = 0; i < entries.size(); ++i) {
        const auto &e = entries[i];

        auto *timeItem = new QTableWidgetItem(
            e.timestamp.toString(QStringLiteral("MM-dd hh:mm:ss")));
        timeItem->setTextAlignment(Qt::AlignCenter);
        m_table->setItem(i, 0, timeItem);

        auto *actionItem = new QTableWidgetItem(
            actionIcon(e.action) + QStringLiteral(" ") + actionName(e.action));
        m_table->setItem(i, 1, actionItem);

        auto *nameItem = new QTableWidgetItem(
            e.deviceName.isEmpty() ? QStringLiteral("—") : e.deviceName);
        m_table->setItem(i, 2, nameItem);

        auto *detailItem = new QTableWidgetItem(e.detail);
        detailItem->setData(Qt::UserRole, e.deviceId);  // 存储 deviceId
        m_table->setItem(i, 3, detailItem);
    }
}
