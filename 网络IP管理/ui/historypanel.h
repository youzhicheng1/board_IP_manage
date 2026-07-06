#ifndef HISTORYPANEL_H
#define HISTORYPANEL_H

#include <QWidget>
#include <QTableWidget>
#include <QLineEdit>
#include <QPushButton>
#include <QComboBox>
#include <QLabel>
#include <QHBoxLayout>
#include <QVBoxLayout>

// ======================================================================
//  HistoryPanel — 操作历史记录查看面板
// ======================================================================
class HistoryPanel : public QWidget
{
    Q_OBJECT

public:
    explicit HistoryPanel(QWidget *parent = nullptr);

    void refresh();

signals:
    void deviceClicked(const QString &deviceId);

private:
    void setupUI();
    void loadEntries(const QList<struct HistoryEntry> &entries);

    QTableWidget *m_table;
    QLineEdit    *m_searchEdit;
    QComboBox    *m_typeCombo;
    QPushButton  *m_btnClear;
    QLabel       *m_countLabel;
};

#endif // HISTORYPANEL_H
