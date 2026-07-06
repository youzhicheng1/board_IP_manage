#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QDialog>
#include <QTableView>
#include <QPushButton>
#include <QLabel>
#include <QSplitter>
#include <QMenu>
#include <QProcess>

#include "models/deviceinfo.h"
#include "ui/devicetablemodel.h"
#include "ui/devicedetailpanel.h"
#include "ui/filterbar.h"
#include "ui/historypanel.h"

// ======================================================================
//  BoardEditDialog — 设备编辑弹窗（扩展版）
// ======================================================================
class BoardEditDialog : public QDialog
{
    Q_OBJECT

public:
    explicit BoardEditDialog(const DeviceInfo &device, bool isAdd, QWidget *parent = nullptr);
    DeviceInfo getDevice() const;

private:
    void setupUI(const DeviceInfo &device, bool isAdd);
    bool validate();

    // 基础字段
    QLineEdit *m_nameEdit;
    QLabel    *m_nameLabel;
    QLineEdit *m_typeEdit;
    QComboBox *m_connTypeCombo;
    QLineEdit *m_connTargetEdit;

    // 网络字段
    QLineEdit *m_ipEdit;
    QComboBox *m_subnetCombo;
    QLineEdit *m_gatewayEdit;
    QLineEdit *m_dnsEdit;

    // 说明字段
    QLineEdit *m_purposeEdit;  // 用途（对应 board_info 的 PURPOSE）
};

// ======================================================================
//  MainWindow — 主窗口（重构后）
// ======================================================================
class MonitorService;  // 前向声明

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void onAdd();
    void onEdit();
    void onDelete();
    void onScan();
    void onExport();
    void exportToPdf(const QString &filePath);
    QString buildHtmlReport() const;
    QString buildMarkdownReport() const;
    QString buildCsvReport() const;

    // 右键菜单
    void onSSHConnect();
    void onPingCheck();

    // 批量操作
    void onBatchDelete();
    void onBatchPing();
    void onBatchExportCsv();

    // 扫描回调
    void onScanProgress(const QString &message);
    void onScanFinished(int found, int updated);

    // 表格交互
    void onSelectionChanged();
    void onDoubleClicked(const QModelIndex &index);
    void onCustomContextMenu(const QPoint &pos);

    // 历史面板
    void onShowHistory();

private:
    void setupUI();
    void setupMenuBar();
    void connectSignals();
    void applyFilter();
    void updateStatusBar(int total, int online, int offline);
    int  proxyRowToSource(int proxyRow) const;
    QList<int> selectedSourceRows() const;

    // 数据同步
    void reloadTableFromManager();
    void syncDetailPanel(int sourceRow);

    // 右键辅助
    DeviceInfo currentDevice() const;

    // --- UI 组件 ---
    FilterBar          *m_filterBar;
    QTableView         *m_tableView;
    DeviceTableModel        *m_tableModel;
    DeviceFilterProxyModel  *m_proxyModel;
    DeviceDetailPanel  *m_detailPanel;
    QSplitter          *m_splitter;

    // 按钮
    QPushButton *m_btnAdd;
    QPushButton *m_btnEdit;
    QPushButton *m_btnDelete;
    QPushButton *m_btnScan;
    QPushButton *m_btnExport;

    // 状态栏
    QLabel *m_statusLabel;
    QLabel *m_onlineCountLabel;
    QLabel *m_offlineCountLabel;

    // 右键菜单
    QMenu *m_contextMenu;

    // 服务
    MonitorService *m_monitor;

    // 历史面板
    HistoryPanel *m_historyPanel;
    QDialog      *m_historyDialog;

    // 批量操作按钮
    QPushButton *m_btnBatchDelete;
    QPushButton *m_btnBatchPing;

    // 网络工具进程
    QProcess *m_pingProcess;
};

#endif // MAINWINDOW_H
