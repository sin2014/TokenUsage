#pragma once

#include "AppSettings.h"
#include "UsageData.h"

#include <QIcon>
#include <QMainWindow>
#include <QPixmap>
#include <QThread>

class QButtonGroup;
class QAbstractButton;
class QCloseEvent;
class QEvent;
class QLabel;
class QListWidget;
class QPaintEvent;
class QResizeEvent;
class QScreen;
class QShowEvent;
class QTimer;
class QToolButton;
class UsageEngine;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;
    static QIcon applicationIcon();

signals:
    void configureRequested(const AppSettings& settings);
    void refreshRequested();

protected:
    void closeEvent(QCloseEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;
    bool nativeEvent(const QByteArray& eventType, void* message, long* result) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    static constexpr int DefaultVisibleRows = 8;

    void buildInterface();
    void updateDisplay();
    void updateList(const UsageReport& report);
    void fitTotal();
    void applyGlass();
    void updateBackdrop();
    void updateWindowRegion();
    void trackScreen(QScreen* screen);
    void scheduleScreenSync();
    void syncScreen();
    void updateDetailFooter();
    void updateRate();
    void saveSettings();
    QVector<UsageTableRow> groupedRows(const UsageReport& report) const;
    QString periodKey() const;
    static QString countText(qint64 value);
    static QIcon controlIcon(const QString& name);

    AppSettings m_settings;
    UsageSnapshotPtr m_snapshot;
    QThread m_worker;
    UsageEngine* m_engine = nullptr;
    QButtonGroup* m_periods = nullptr;
    QButtonGroup* m_view = nullptr;
    QToolButton* m_refresh = nullptr;
    QLabel* m_rate = nullptr;
    QToolButton* m_brand = nullptr;
    QTimer* m_screenSyncTimer = nullptr;
    QMetaObject::Connection m_windowScreenConnection;
    QMetaObject::Connection m_screenDpiConnection;
    QMetaObject::Connection m_screenGeometryConnection;
    QMetaObject::Connection m_screenWorkAreaConnection;
    QAbstractButton* m_startup = nullptr;
    QButtonGroup* m_detailButtons = nullptr;
    QWidget* m_detailFooter = nullptr;
    QWidget* m_titleBar = nullptr;
    QWidget* m_summary = nullptr;
    QLabel* m_total = nullptr;
    QLabel* m_cost = nullptr;
    QLabel* m_error = nullptr;
    QLabel* m_empty = nullptr;
    QListWidget* m_list = nullptr;
    QPixmap m_grain;
    QString m_expandedKey;
    bool m_toolModels = false;
    bool m_glassEnabled = false;
    bool m_inSystemMove = false;
    bool m_brandHovered = false;
};
