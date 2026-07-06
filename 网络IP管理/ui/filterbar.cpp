#include "filterbar.h"

FilterBar::FilterBar(QWidget *parent)
    : QWidget(parent)
{
    setupUI();
}

void FilterBar::setupUI()
{
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(10);

    // 搜索框
    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setPlaceholderText(QStringLiteral("🔍  搜索设备名称 / IP / MAC / 型号..."));
    m_searchEdit->setClearButtonEnabled(true);
    m_searchEdit->setFixedHeight(34);
    m_searchEdit->setStyleSheet(
        QStringLiteral("QLineEdit { border: 1px solid #CCC; border-radius: 4px; "
                       "padding: 4px 10px; font-size: 13px; }"
                       "QLineEdit:focus { border-color: #0078D4; }"));

    // 状态筛选下拉
    m_statusCombo = new QComboBox(this);
    m_statusCombo->addItem(QStringLiteral("全部设备"),   -1);
    m_statusCombo->addItem(QStringLiteral("🟢 在线"),   1);
    m_statusCombo->addItem(QStringLiteral("🔴 离线"),   0);
    m_statusCombo->setFixedHeight(34);
    m_statusCombo->setStyleSheet(
        QStringLiteral("QComboBox { border: 1px solid #CCC; border-radius: 4px; "
                       "padding: 4px 8px; font-size: 13px; }"));

    layout->addWidget(m_searchEdit, 1);
    layout->addWidget(new QLabel(QStringLiteral("筛选：")));
    layout->addWidget(m_statusCombo);

    // 防抖定时器（300ms）
    m_debounce = new QTimer(this);
    m_debounce->setSingleShot(true);
    m_debounce->setInterval(300);

    connect(m_searchEdit, &QLineEdit::textChanged, m_debounce,
            QOverload<>::of(&QTimer::start));
    connect(m_statusCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &FilterBar::filterChanged);
    connect(m_debounce, &QTimer::timeout, this, &FilterBar::filterChanged);
}

QString FilterBar::searchText() const
{
    return m_searchEdit->text().trimmed();
}

int FilterBar::statusFilter() const
{
    return m_statusCombo->currentData().toInt();
}
