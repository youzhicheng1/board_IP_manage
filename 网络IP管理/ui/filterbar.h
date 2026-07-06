#ifndef FILTERBAR_H
#define FILTERBAR_H

#include <QWidget>
#include <QLineEdit>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QTimer>

// ======================================================================
//  FilterBar — 搜索框 + 状态下拉筛选
// ======================================================================
class FilterBar : public QWidget
{
    Q_OBJECT

public:
    explicit FilterBar(QWidget *parent = nullptr);

    QString searchText() const;
    int statusFilter() const;   // -1=全部, 0=离线, 1=在线

signals:
    void filterChanged();       // 任一条件变化时触发（防抖）

private:
    void setupUI();

    QLineEdit *m_searchEdit;
    QComboBox *m_statusCombo;
    QTimer    *m_debounce;
};

#endif // FILTERBAR_H
