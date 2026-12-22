#include "MainWindow.h"

#include "ReferenceUi.h"
#include "UsageEngine.h"

#include <QAbstractButton>
#include <QButtonGroup>
#include <QCloseEvent>
#include <QEvent>
#include <QFrame>
#include <QFontMetrics>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QListWidget>
#include <QLocale>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QResizeEvent>
#include <QScrollBar>
#include <QScreen>
#include <QSet>
#include <QSettings>
#include <QShowEvent>
#include <QStyle>
#include <QStyleOptionViewItem>
#include <QStyledItemDelegate>
#include <QToolButton>
#include <QTimer>
#include <QVBoxLayout>
#include <QWindow>
#include <QtMath>
#include <algorithm>
#ifdef Q_OS_WIN
#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>
#endif

class UsageListDelegate : public QStyledItemDelegate
{
public:
    static constexpr int RowHeight = 50;

    explicit UsageListDelegate(QObject* parent)
        : QStyledItemDelegate(parent)
    {
    }

    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override;

    void paint(QPainter* painter, const QStyleOptionViewItem& option,
        const QModelIndex& index) const override
    {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        const QRectF area = QRectF(option.rect).adjusted(0, 0, -3, 0);
        if (option.state & QStyle::State_MouseOver)
        {
            painter->setPen(Qt::NoPen);
            painter->setBrush(QColor(255, 255, 255, 35));
            painter->drawRoundedRect(area.adjusted(-2, 0, 2, -2), 5, 5);
        }

        const QColor color = index.data(Qt::UserRole + 2).value<QColor>();
        const QIcon icon = index.data(Qt::DecorationRole).value<QIcon>();
        if (!icon.isNull())
        {
            icon.paint(painter, QRect(qRound(area.left()), qRound(area.top() + 6), 13, 13));
        }
        else
        {
            painter->setPen(Qt::NoPen);
            painter->setBrush(color);
            painter->drawEllipse(QPointF(area.left() + 6, area.top() + 12), 3, 3);
        }

        QFont numberFont(QStringLiteral("Consolas"));
        numberFont.setPixelSize(12);
        painter->setFont(numberFont);
        const QString tokens = QLocale(QLocale::English).toString(
            index.data(Qt::UserRole).toLongLong());
        const int numberWidth = QFontMetrics(numberFont).horizontalAdvance(tokens);
        const qreal numberLeft = area.right() - numberWidth;
        painter->setPen(QColor(QStringLiteral("#30332F")));
        painter->drawText(QRectF(numberLeft, area.top() + 2, numberWidth, 20),
            Qt::AlignRight | Qt::AlignVCenter, tokens);

        QFont nameFont(QStringLiteral("Consolas"));
        nameFont.setPixelSize(12);
        painter->setFont(nameFont);
        const QRectF nameArea(area.left() + 23, area.top() + 2,
            qMax(0.0, numberLeft - area.left() - 34), 20);
        const QString label = QFontMetrics(nameFont).elidedText(
            index.data(Qt::DisplayRole).toString(), Qt::ElideRight, qRound(nameArea.width()));
        painter->drawText(nameArea, Qt::AlignLeft | Qt::AlignVCenter, label);

        numberFont.setPixelSize(10);
        painter->setFont(numberFont);
        painter->setPen(QColor(77, 82, 76, 145));
        painter->drawText(QRectF(area.left(), area.top() + 21, area.width(), 14),
            Qt::AlignRight | Qt::AlignVCenter, index.data(Qt::UserRole + 3).toString());

        const QRectF track(area.left(), area.top() + 39, area.width(), 4);
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(68, 76, 73, 20));
        painter->drawRoundedRect(track, 2.5, 2.5);
        const double ratio = index.data(Qt::UserRole + 1).toDouble();
        if (ratio > 0.0)
        {
            const QRectF filled(track.left(), track.top(),
                qMax(3.0, track.width() * ratio), track.height());
            const QVariantList segments = index.data(Qt::UserRole + 8).toList();
            if (segments.isEmpty())
            {
                painter->setBrush(color);
                painter->drawRoundedRect(filled, 2.5, 2.5);
            }
            else
            {
                painter->save();
                QPainterPath clip;
                clip.addRoundedRect(filled, 2.5, 2.5);
                painter->setClipPath(clip);
                qreal left = filled.left();
                const double rowTokens = index.data(Qt::UserRole).toDouble();
                for (const QVariant& value : segments)
                {
                    const QVariantMap segment = value.toMap();
                    const qreal width = rowTokens > 0
                        ? filled.width() * segment.value(QStringLiteral("tokens")).toDouble() / rowTokens : 0.0;
                    painter->fillRect(QRectF(left, filled.top(), width, filled.height()),
                        segment.value(QStringLiteral("color")).value<QColor>());
                    left += width;
                }
                painter->restore();
            }
        }
        const QVariantList details = index.data(Qt::UserRole + 4).toList();
        if (!details.isEmpty())
        {
            painter->setPen(QPen(QColor(58, 65, 60, 25), 1));
            painter->drawLine(QPointF(area.left() + 4, area.top() + RowHeight),
                QPointF(area.left() + 4, area.bottom() - 10));
            const bool dots = index.data(Qt::UserRole + 7).toBool();
            for (int row = 0; row < details.size(); ++row)
            {
                const QVariantMap detail = details[row].toMap();
                const qreal top = area.top() + RowHeight - 3 + row * 20;
                const QString metric = detail.value(QStringLiteral("value")).toString();
                QFont metricFont(QStringLiteral("Consolas"));
                metricFont.setPixelSize(11);
                painter->setFont(metricFont);
                painter->setPen(QColor(QStringLiteral("#4D524C")));
                const int metricWidth = QFontMetrics(metricFont).horizontalAdvance(metric);
                painter->drawText(QRectF(area.right() - metricWidth, top, metricWidth, 20),
                    Qt::AlignRight | Qt::AlignVCenter, metric);
                qreal labelLeft = area.left() + 17;
                if (dots)
                {
                    painter->setPen(Qt::NoPen);
                    painter->setBrush(detail.value(QStringLiteral("color")).value<QColor>());
                    painter->drawEllipse(QPointF(labelLeft + 3, top + 10), 3, 3);
                    labelLeft += 13;
                }
                QFont detailFont(QStringLiteral("Microsoft YaHei UI"));
                detailFont.setPixelSize(11);
                painter->setFont(detailFont);
                const QFontMetrics metrics(detailFont);
                const QString share = detail.value(QStringLiteral("share")).toString();
                const int shareWidth = share.isEmpty() ? 0 : metrics.horizontalAdvance(share) + 6;
                const int labelWidth = qMax(0, qRound(area.right() - labelLeft) - metricWidth - shareWidth - 12);
                const QString name = metrics.elidedText(
                    detail.value(QStringLiteral("label")).toString(), Qt::ElideRight, labelWidth);
                painter->setPen(QColor(QStringLiteral("#62675E")));
                painter->drawText(QRectF(labelLeft, top, labelWidth, 20), Qt::AlignVCenter, name);
                painter->setPen(QColor(100, 106, 96, 150));
                painter->drawText(QRectF(labelLeft + metrics.horizontalAdvance(name) + 6,
                    top, shareWidth, 20), Qt::AlignVCenter, share);
            }
        }
        painter->setPen(QPen(QColor(58, 65, 60, 17), 1));
        painter->drawLine(QPointF(area.left(), area.bottom() - 1),
            QPointF(area.right(), area.bottom() - 1));
        painter->restore();
    }
};

QSize UsageListDelegate::sizeHint(const QStyleOptionViewItem&, const QModelIndex& index) const
{
    const int count = index.data(Qt::UserRole + 4).toList().size();
    return QSize(260, RowHeight + (count > 0 ? count * 20 + 8 : 0));
}

class StartupSwitch : public QAbstractButton
{
public:
    explicit StartupSwitch(QWidget* parent)
        : QAbstractButton(parent)
    {
        setCheckable(true);
        setFixedSize(78, 28);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::StrongFocus);
        setAccessibleName(QString::fromUtf8(u8"开机自动启动"));
        setToolTip(QString::fromUtf8(u8"开机自动启动"));
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        QFont labelFont(QStringLiteral("Microsoft YaHei UI"));
        labelFont.setPixelSize(10);
        painter.setFont(labelFont);
        painter.setPen(QColor(QStringLiteral("#72796C")));
        painter.drawText(QRectF(0, 0, 25, 28), Qt::AlignVCenter, QString::fromUtf8(u8"自启"));
        const QRectF track(27, 2, 50, 24);
        painter.setPen(QPen(hasFocus() ? QColor(QStringLiteral("#49a3b0")) : QColor(95, 105, 87, 55), 1));
        painter.setBrush(isChecked() ? QColor(QStringLiteral("#49a3b0")) : QColor(110, 120, 102, 35));
        painter.drawRoundedRect(track, 12, 12);
        QFont stateFont(QStringLiteral("Consolas"));
        stateFont.setPixelSize(9);
        painter.setFont(stateFont);
        painter.setPen(isChecked() ? QColor(Qt::white) : QColor(QStringLiteral("#747B6E")));
        painter.drawText(QRectF(isChecked() ? 30 : 48, 2, 27, 24),
            Qt::AlignCenter, isChecked() ? QStringLiteral("ON") : QStringLiteral("OFF"));
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(QStringLiteral("#FAFBF7")));
        painter.drawEllipse(QRectF(isChecked() ? 55 : 29, 4, 20, 20));
    }
};

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent), m_settings(AppSettings::load())
{
    qRegisterMetaType<AppSettings>("AppSettings");
    qRegisterMetaType<UsageSnapshotPtr>("UsageSnapshotPtr");
    m_screenSyncTimer = new QTimer(this);
    m_screenSyncTimer->setSingleShot(true);
    connect(m_screenSyncTimer, &QTimer::timeout, this, &MainWindow::syncScreen);
    setWindowTitle(QStringLiteral("TokenUsageLite"));
    setWindowIcon(applicationIcon());
    setWindowFlags(Qt::Window | Qt::FramelessWindowHint
        | Qt::WindowMinimizeButtonHint | Qt::WindowCloseButtonHint);
    setAttribute(Qt::WA_TranslucentBackground);
    resize(340, 600);
    setMinimumSize(320, 360);
    setMaximumWidth(600);
    buildInterface();
    if (!m_settings.windowGeometry.isEmpty())
    {
        restoreGeometry(m_settings.windowGeometry);
    }

    QImage grain(64, 64, QImage::Format_ARGB32_Premultiplied);
    grain.fill(Qt::transparent);
    QPainter grainPainter(&grain);
    for (int y = 0; y < grain.height(); ++y)
    {
        for (int x = 0; x < grain.width(); ++x)
        {
            const int level = (x * 73 + y * 151 + x * y * 17) % 11;
            grainPainter.setPen(QColor(255, 255, 255, level));
            grainPainter.drawPoint(x, y);
        }
    }
    grainPainter.end();
    m_grain = QPixmap::fromImage(grain);

    m_engine = new UsageEngine;
    m_engine->moveToThread(&m_worker);
    connect(&m_worker, &QThread::finished, m_engine, &QObject::deleteLater);
    connect(this, &MainWindow::configureRequested, m_engine, &UsageEngine::configure);
    connect(this, &MainWindow::refreshRequested, m_engine, &UsageEngine::refresh);
    connect(m_engine, &UsageEngine::snapshotReady, this, [this](const UsageSnapshotPtr& snapshot)
    {
        m_snapshot = snapshot;
        m_error->hide();
        updateDisplay();
    });
    connect(m_engine, &UsageEngine::busyChanged, this, [this](bool busy, const QString&)
    {
        m_refresh->setEnabled(!busy);
        m_refresh->setToolTip(busy ? QString::fromUtf8(u8"正在统计本地用量…")
            : QString::fromUtf8(u8"立即更新 Token 统计"));
    });
    connect(m_engine, &UsageEngine::scanFailed, this, [this](const QString& message)
    {
        m_error->setText(message);
        m_error->setToolTip(message);
        m_error->show();
        m_refresh->setEnabled(true);
    });
    m_worker.start();
    emit configureRequested(m_settings);
}

MainWindow::~MainWindow()
{
    QMetaObject::invokeMethod(m_engine, "stop", Qt::BlockingQueuedConnection);
    m_worker.quit();
    m_worker.wait();
}

QIcon MainWindow::applicationIcon()
{
    return QIcon(QStringLiteral(":/app/application.ico"));
}

QIcon MainWindow::controlIcon(const QString& name)
{
    QPixmap image(48, 48);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(2.0, 2.0);
    painter.setPen(QPen(QColor(QStringLiteral("#62665E")), 1.35,
        Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.setBrush(Qt::NoBrush);
    if (name == QStringLiteral("refresh"))
    {
        painter.drawArc(QRectF(5, 5, 14, 14), 40 * 16, 285 * 16);
        QPolygonF arrow;
        arrow << QPointF(18, 4.5) << QPointF(18.5, 9) << QPointF(14, 8.5);
        painter.drawPolyline(arrow);
    }
    else if (name == QStringLiteral("settings"))
    {
        QPolygonF gear;
        for (int point = 0; point < 32; ++point)
        {
            const double angle = point * M_PI / 16.0;
            const double radius = (point % 4 == 0 || point % 4 == 3) ? 7.0 : 9.0;
            gear << QPointF(12 + qCos(angle) * radius, 12 + qSin(angle) * radius);
        }
        painter.drawPolygon(gear);
        painter.drawEllipse(QPointF(12, 12), 3, 3);
    }
    else if (name == QStringLiteral("projects"))
    {
        painter.drawRoundedRect(QRectF(4, 8, 16, 12), 2, 2);
        painter.drawPolyline(QPolygonF() << QPointF(4, 8) << QPointF(4, 5)
            << QPointF(10, 5) << QPointF(13, 8));
    }
    else if (name == QStringLiteral("models"))
    {
        for (int petal = 0; petal < 4; ++petal)
        {
            painter.save();
            painter.translate(12, 12);
            painter.rotate(petal * 90.0);
            painter.drawRoundedRect(QRectF(-3, -9, 6, 10), 2.5, 2.5);
            painter.restore();
        }
    }
    else
    {
        for (int row = 0; row < 2; ++row)
        {
            for (int column = 0; column < 2; ++column)
            {
                painter.drawRoundedRect(QRectF(4 + column * 9, 4 + row * 9, 6, 6), 1, 1);
            }
        }
    }
    return QIcon(image);
}

void MainWindow::buildInterface()
{
    setStyleSheet(QStringLiteral(
        "QMainWindow, QWidget#surface { background: transparent; }"
        "QWidget { color: #30332F; font-family: 'Microsoft YaHei UI'; }"
        "QLabel { background: transparent; }"
        "QLabel#eyebrow { color: #777B72; font-family: 'Consolas'; font-size: 10px; }"
        "QLabel#total { font-family: 'Segoe UI'; font-weight: 600; }"
        "QLabel#cost { color: #777B72; font-family: 'Consolas'; font-size: 11px; }"
        "QLabel#empty { color: #888D83; font-size: 11px; }"
        "QLabel#error { color: #9A5247; font-size: 11px; background: rgba(255, 237, 230, 130); border-radius: 5px; padding: 7px; }"
        "QToolButton { background: transparent; border: none; border-radius: 6px; padding: 3px; }"
        "QToolButton:hover { background: rgba(255, 255, 255, 90); }"
        "QToolButton:pressed { background: rgba(70, 80, 70, 20); }"
        "QToolButton:disabled { background: transparent; }"
        "QToolButton#brand { font-family: 'Consolas'; font-size: 18px; font-weight: 700; padding: 0; }"
        "QLabel#rate { font-family: 'Consolas'; font-size: 10px; color: #73796E; padding: 0 3px; }"
        "QToolButton#view { font-size: 10px; padding: 0 3px; border: 1px solid transparent; border-radius: 6px; }"
        "QToolButton::menu-indicator { image: none; width: 0; }"
        "QFrame#segments { background: rgba(255, 255, 255, 55); border: 1px solid rgba(255, 255, 255, 90); border-radius: 9px; }"
        "QToolButton#period { font-family: 'Consolas'; font-size: 9px; color: #74786F; padding: 0 9px; border: 1px solid transparent; border-radius: 6px; }"
        "QToolButton#period:checked, QToolButton#view:checked { color: #30332F; background: rgba(80, 87, 77, 24); border: 1px solid rgba(80, 87, 77, 42); }"
        "QListWidget { background: transparent; border: none; outline: none; }"
        "QListWidget::item { background: transparent; border: none; }"
        "QScrollBar:vertical { background: transparent; width: 3px; margin: 2px 0; }"
        "QScrollBar::handle:vertical { background: rgba(72, 83, 75, 60); border-radius: 1px; min-height: 25px; }"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }"
        "QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }"
        "QComboBox { background: rgba(255, 255, 255, 45); border: 1px solid rgba(80, 87, 77, 40); border-radius: 6px; padding: 5px 9px; font-size: 11px; }"
        "QComboBox:hover { background: rgba(255, 255, 255, 95); }"
        "QComboBox::drop-down { border-left: 1px solid rgba(80, 87, 77, 24); width: 21px; }"
        "QComboBox QAbstractItemView { background: #EEEEEA; border: 1px solid #CED0C9; selection-background-color: #DDE2DB; color: #30332F; outline: none; }"
        "QDialog { background: #F1F2ED; }"
        "QLabel#muted { color: #777B72; font-size: 11px; }"
        "QPushButton { background: #FAFAF7; border: 1px solid #D3D6CD; border-radius: 6px; padding: 7px 14px; }"
        "QPushButton:hover { background: #E4E9DF; }"
        "QCheckBox { spacing: 7px; }"
        "QMenu { background: #F1F2ED; border: 1px solid #CFD3C8; padding: 4px; }"
        "QMenu::item { padding: 7px 22px; border-radius: 4px; }"
        "QMenu::item:selected { background: #DDE3D6; }"
        "QToolTip { background: #F6F7F1; color: #30332F; border: 1px solid #CFD3C8; padding: 5px; }"));

    auto* surface = new QWidget(this);
    surface->setObjectName(QStringLiteral("surface"));
    setCentralWidget(surface);
    auto* layout = new QVBoxLayout(surface);
    layout->setContentsMargins(16, 12, 16, 10);
    layout->setSpacing(0);

    m_titleBar = new QWidget(surface);
    auto* header = new QHBoxLayout(m_titleBar);
    header->setContentsMargins(0, 0, 0, 0);
    header->setSpacing(0);
    auto* brand = new QToolButton(surface);
    m_brand = brand;
    brand->setObjectName(QStringLiteral("brand"));
    brand->setText(QString::fromUtf8(u8"Σ."));
    brand->setFixedSize(27, 29);
    brand->setFocusPolicy(Qt::NoFocus);
    brand->setCursor(Qt::PointingHandCursor);
    auto* windowMenu = new QMenu(brand);
    windowMenu->addAction(QString::fromUtf8(u8"最小化"), this, &QWidget::showMinimized);
    windowMenu->addAction(QString::fromUtf8(u8"关闭"), this, &QWidget::close);
    brand->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(brand, &QWidget::customContextMenuRequested, this, [brand, windowMenu](const QPoint& point)
    {
        windowMenu->exec(brand->mapToGlobal(point));
    });
    header->addWidget(brand);
    m_rate = new QLabel(surface);
    m_rate->setObjectName(QStringLiteral("rate"));
    m_rate->setText(QString::fromUtf8(u8"— tok/s"));
    m_rate->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_rate->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    m_rate->hide();
    header->addWidget(m_rate);
    header->addStretch();
    m_startup = new StartupSwitch(m_titleBar);
    m_startup->setChecked(AppSettings::startWithWindows());
    header->addWidget(m_startup);
    layout->addWidget(m_titleBar);
    layout->addSpacing(12);

    auto* overview = new QWidget(surface);
    auto* overviewLayout = new QGridLayout(overview);
    overviewLayout->setContentsMargins(0, 0, 0, 0);
    overviewLayout->setHorizontalSpacing(10);
    overviewLayout->setVerticalSpacing(0);
    overviewLayout->setColumnStretch(0, 1);
    m_summary = new QWidget(overview);
    m_summary->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    auto* summaryLayout = new QVBoxLayout(m_summary);
    summaryLayout->setContentsMargins(0, 0, 0, 0);
    summaryLayout->setSpacing(0);
    auto* caption = new QHBoxLayout;
    caption->setSpacing(6);
    auto* eyebrow = new QLabel(QStringLiteral("TOTAL TOKENS"), m_summary);
    eyebrow->setObjectName(QStringLiteral("eyebrow"));
    caption->addWidget(eyebrow);
    m_refresh = new QToolButton(m_summary);
    m_refresh->setIcon(controlIcon(QStringLiteral("refresh")));
    m_refresh->setIconSize(QSize(14, 14));
    m_refresh->setFixedSize(18, 18);
    m_refresh->setToolTip(QString::fromUtf8(u8"立即更新 Token 统计"));
    m_refresh->setAccessibleName(QString::fromUtf8(u8"立即更新"));
    caption->addWidget(m_refresh);
    caption->addStretch();
    summaryLayout->addLayout(caption);

    auto* filters = new QWidget(overview);
    auto* filtersLayout = new QVBoxLayout(filters);
    filtersLayout->setContentsMargins(0, 0, 0, 0);
    filtersLayout->setSpacing(6);
    overviewLayout->addWidget(filters, 0, 1, Qt::AlignRight | Qt::AlignTop);
    auto* viewFrame = new QFrame(filters);
    viewFrame->setObjectName(QStringLiteral("segments"));
    auto* viewLayout = new QHBoxLayout(viewFrame);
    viewLayout->setContentsMargins(3, 3, 3, 3);
    viewLayout->setSpacing(1);
    m_view = new QButtonGroup(this);
    const QStringList viewLabels{
        QString::fromUtf8(u8"工具"), QString::fromUtf8(u8"模型"), QString::fromUtf8(u8"项目")};
    const QStringList viewIcons{
        QStringLiteral("views/tool"), QStringLiteral("views/model"), QStringLiteral("views/project")};
    for (int index = 0; index < viewLabels.size(); ++index)
    {
        auto* button = new QToolButton(viewFrame);
        button->setObjectName(QStringLiteral("view"));
        button->setText(viewLabels[index]);
        button->setIcon(ReferenceUi::icon(viewIcons[index]));
        button->setIconSize(QSize(12, 12));
        button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        button->setFixedSize(46, 23);
        button->setCheckable(true);
        m_view->addButton(button, index);
        viewLayout->addWidget(button);
    }
    m_view->button(qBound(0, m_settings.viewIndex, 2))->setChecked(true);
    filtersLayout->addWidget(viewFrame, 0, Qt::AlignRight);

    auto* segments = new QFrame(filters);
    segments->setObjectName(QStringLiteral("segments"));
    auto* periodLayout = new QHBoxLayout(segments);
    periodLayout->setContentsMargins(3, 3, 3, 3);
    periodLayout->setSpacing(1);
    m_periods = new QButtonGroup(this);
    const QStringList periods{QStringLiteral("DAY"), QStringLiteral("MONTH"), QStringLiteral("TOTAL")};
    const QStringList periodHints{
        QString::fromUtf8(u8"今日"), QString::fromUtf8(u8"本月"), QString::fromUtf8(u8"累计")};
    for (int index = 0; index < periods.size(); ++index)
    {
        auto* button = new QToolButton(segments);
        button->setObjectName(QStringLiteral("period"));
        button->setText(periods[index]);
        button->setToolTip(periodHints[index]);
        button->setCheckable(true);
        button->setFixedSize(46, 23);
        m_periods->addButton(button, index);
        periodLayout->addWidget(button);
    }
    m_periods->button(qBound(0, m_settings.periodIndex, 2))->setChecked(true);
    filtersLayout->insertWidget(0, segments, 0, Qt::AlignRight);

    auto* detailFooter = new QFrame(filters);
    detailFooter->setObjectName(QStringLiteral("segments"));
    m_detailFooter = detailFooter;
    auto* detailLayout = new QHBoxLayout(detailFooter);
    detailLayout->setContentsMargins(3, 3, 3, 3);
    detailLayout->setSpacing(0);
    m_detailButtons = new QButtonGroup(this);
    for (int index = 0; index < 2; ++index)
    {
        auto* button = new QToolButton(detailFooter);
        button->setObjectName(QStringLiteral("period"));
        button->setFixedHeight(23);
        button->setCheckable(true);
        m_detailButtons->addButton(button, index);
        detailLayout->addWidget(button);
    }
    detailFooter->hide();
    filtersLayout->addWidget(detailFooter, 0, Qt::AlignRight);
    m_total = new QLabel(QString::fromUtf8(u8"—"), m_summary);
    m_total->setObjectName(QStringLiteral("total"));
    m_total->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_total->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_total->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    summaryLayout->addWidget(m_total);
    m_cost = new QLabel(QString::fromUtf8(u8"—"), m_summary);
    m_cost->setObjectName(QStringLiteral("cost"));
    m_cost->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_cost->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    summaryLayout->addWidget(m_cost);
    overviewLayout->addWidget(m_summary, 0, 0, Qt::AlignTop);
    layout->addWidget(overview);
    layout->addSpacing(8);

    m_error = new QLabel(surface);
    m_error->setObjectName(QStringLiteral("error"));
    m_error->setTextFormat(Qt::PlainText);
    m_error->setWordWrap(true);
    m_error->setMaximumHeight(65);
    m_error->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_error->hide();
    layout->addWidget(m_error);
    m_list = new QListWidget(surface);
    m_list->setItemDelegate(new UsageListDelegate(m_list));
    m_list->setSelectionMode(QAbstractItemView::NoSelection);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->setMouseTracking(true);
    m_list->setUniformItemSizes(false);
    m_list->setSpacing(0);
    m_list->viewport()->setAutoFillBackground(false);
    layout->addWidget(m_list, 1);
    m_empty = new QLabel(QString::fromUtf8(u8"等待本地记录\n点击刷新即可立即统计"), m_list->viewport());
    m_empty->setObjectName(QStringLiteral("empty"));
    m_empty->setAlignment(Qt::AlignCenter);
    m_empty->setAttribute(Qt::WA_TransparentForMouseEvents);

    connect(m_startup, &QAbstractButton::toggled, this, [](bool enabled)
    {
        AppSettings::setStartWithWindows(enabled);
    });
    brand->installEventFilter(this);
    m_total->installEventFilter(this);
    connect(brand, &QToolButton::clicked, this, [this]()
    {
        m_settings.burnRate = !m_settings.burnRate;
        updateRate();
        saveSettings();
    });
    connect(m_detailButtons, QOverload<int>::of(&QButtonGroup::buttonClicked), this, [this](int index)
    {
        if (m_view->checkedId() == 0)
        {
            m_toolModels = index == 1;
        }
        else
        {
            m_settings.projectModels = index == 1;
        }
        saveSettings();
        updateDisplay();
    });
    connect(m_list, &QListWidget::itemClicked, this, [this](QListWidgetItem* item)
    {
        const QString key = item->data(Qt::UserRole + 6).toString();
        m_expandedKey = m_expandedKey == key ? QString() : key;
        updateDisplay();
    });
    connect(m_refresh, &QToolButton::clicked, this, [this]()
    {
        m_refresh->setEnabled(false);
        emit refreshRequested();
    });
    connect(m_view, QOverload<int>::of(&QButtonGroup::buttonClicked), this, [this]()
    {
        m_expandedKey.clear();
        saveSettings();
        updateDisplay();
    });
    connect(m_periods, QOverload<int>::of(&QButtonGroup::buttonClicked), this, [this]()
    {
        saveSettings();
        updateDisplay();
    });
    updateDisplay();
}

QString MainWindow::countText(qint64 value)
{
    return QLocale(QLocale::English).toString(value);
}

QString MainWindow::periodKey() const
{
    const QStringList keys{QStringLiteral("today"), QStringLiteral("month"), QStringLiteral("allTime")};
    return keys[m_periods->checkedId()];
}

void MainWindow::updateDisplay()
{
    if (!m_snapshot)
    {
        updateRate();
        fitTotal();
        return;
    }
    const UsageReport report = m_snapshot->periods.value(periodKey());
    const UsageTotals totals = report.totals();
    m_total->setText(countText(totals.total));
    m_cost->setText(m_snapshot->pricingAvailable
        ? ReferenceUi::dollars(totals) : QString::fromUtf8(u8"—"));
    updateRate();
    fitTotal();
    updateList(report);
    updateDetailFooter();
    if (m_settings.fitWholeRows)
    {
        scheduleScreenSync();
    }
}

QVector<UsageTableRow> MainWindow::groupedRows(const UsageReport& report) const
{
    QMap<QString, UsageTableRow> rows;
    QMap<QString, QSet<QString>> clients;
    for (const UsageEntry& entry : report.entries)
    {
        QString key;
        QString label;
        if (m_view->checkedId() == 0)
        {
            key = entry.client;
            label = ReferenceUi::clientName(entry.client);
        }
        else if (m_view->checkedId() == 1)
        {
            key = entry.model;
            label = entry.model.isEmpty() ? QString::fromUtf8(u8"未知模型") : entry.model;
        }
        else
        {
            key = entry.project;
            label = entry.projectLabel.isEmpty() ? QString::fromUtf8(u8"未识别项目") : entry.projectLabel;
        }
        UsageTableRow& row = rows[key];
        row.key = QString::number(m_view->checkedId()) + QLatin1Char(':') + key;
        row.label = label;
        row.usage.add(entry.usage);
        row.tools[entry.client].add(entry.usage);
        row.models[entry.model].add(entry.usage);
        clients[key].insert(entry.client);
    }
    QVector<UsageTableRow> result;
    for (auto iterator = rows.begin(); iterator != rows.end(); ++iterator)
    {
        UsageTableRow& row = iterator.value();
        QString vendor;
        if (m_view->checkedId() == 0)
        {
            vendor = iterator.key();
            row.icon = vendor;
        }
        else if (m_view->checkedId() == 1)
        {
            vendor = ReferenceUi::modelVendor(iterator.key());
            row.icon = vendor.isEmpty() ? QStringLiteral("token-monitor") : vendor;
            if (iterator.key() == QStringLiteral("unknown"))
            {
                row.icon = clients.value(iterator.key()) == QSet<QString>{QStringLiteral("codex")}
                    ? QStringLiteral("codex") : QString();
            }
        }
        else
        {
            row.icon = QStringLiteral("views/project-row");
            vendor = QStringLiteral("codex");
        }
        row.color = ReferenceUi::color(vendor);
        result.append(row);
    }
    std::sort(result.begin(), result.end(), [](const UsageTableRow& left, const UsageTableRow& right)
    {
        if (left.usage.total != right.usage.total)
        {
            return left.usage.total > right.usage.total;
        }
        return left.label < right.label;
    });
    return result;
}

void MainWindow::updateList(const UsageReport& report)
{
    const QVector<UsageTableRow> rows = groupedRows(report);
    const int scroll = m_list->verticalScrollBar()->value();
    const qint64 maximum = rows.isEmpty() ? 0 : rows.first().usage.total;
    bool foundExpanded = false;
    m_list->setUpdatesEnabled(false);
    m_list->clear();
    for (const UsageTableRow& row : rows)
    {
        auto* item = new QListWidgetItem(row.label, m_list);
        if (!row.icon.isEmpty())
        {
            item->setIcon(ReferenceUi::icon(row.icon));
        }
        item->setData(Qt::UserRole, row.usage.total);
        item->setData(Qt::UserRole + 1, maximum > 0
            ? static_cast<double>(row.usage.total) / static_cast<double>(maximum) : 0.0);
        item->setData(Qt::UserRole + 2, row.color);
        item->setData(Qt::UserRole + 3, m_snapshot->pricingAvailable
            ? ReferenceUi::dollars(row.usage) : QString::fromUtf8(u8"—"));
        item->setData(Qt::UserRole + 6, row.key);
        const bool project = m_view->checkedId() == 2;
        const QVariantList attribution = project
            ? ReferenceUi::attributionDetails(m_settings.projectModels ? row.models : row.tools,
                row.usage.total, m_settings.projectModels, m_snapshot->pricingAvailable) : QVariantList();
        if (project)
        {
            item->setData(Qt::UserRole + 8, attribution);
        }
        if (row.key == m_expandedKey && row.usage.total > 0)
        {
            foundExpanded = true;
            QVariantList details;
            if (project)
            {
                details = attribution;
            }
            else if (m_view->checkedId() == 0 && m_toolModels && !row.models.isEmpty())
            {
                details = ReferenceUi::attributionDetails(row.models, row.usage.total, true,
                    m_snapshot->pricingAvailable);
            }
            else
            {
                details = ReferenceUi::tokenDetails(row.usage);
            }
            item->setData(Qt::UserRole + 4, details);
            item->setData(Qt::UserRole + 7, project);
        }
    }
    if (!foundExpanded)
    {
        m_expandedKey.clear();
    }
    m_list->doItemsLayout();
    m_empty->setText(QString::fromUtf8(u8"当前范围暂无记录"));
    m_empty->setVisible(rows.isEmpty());
    m_list->verticalScrollBar()->setValue(scroll);
    m_list->setUpdatesEnabled(true);
}

void MainWindow::fitTotal()
{
    m_total->ensurePolished();
    QFont font = m_total->font();
    int size = 38;
    font.setPixelSize(size);
    const int available = qMax(1, m_total->contentsRect().width() - 2);
    while (size > 18 && QFontMetrics(font).horizontalAdvance(m_total->text()) > available)
    {
        font.setPixelSize(--size);
    }
    m_total->setFont(font);
}

void MainWindow::updateDetailFooter()
{
    const int view = m_view->checkedId();
    const bool visible = !m_expandedKey.isEmpty() && (view == 0 || view == 2);
    m_detailFooter->setVisible(visible);
    if (!visible)
    {
        return;
    }
    m_detailButtons->button(0)->setText(view == 0
        ? QStringLiteral("Tokens") : QString::fromUtf8(u8"工具"));
    m_detailButtons->button(1)->setText(QString::fromUtf8(u8"模型"));
    m_detailButtons->button((view == 0 ? m_toolModels : m_settings.projectModels) ? 1 : 0)->setChecked(true);
}

void MainWindow::updateRate()
{
    const UsageTotals totals = m_snapshot
        ? m_snapshot->periods.value(periodKey()).totals() : UsageTotals();
    const QString text = ReferenceUi::rate(totals, m_settings.burnRate);
    m_rate->setText(text);
    m_rate->setVisible(m_brandHovered && !text.startsWith(QString::fromUtf8(u8"—")));
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_total && event->type() == QEvent::Resize)
    {
        fitTotal();
    }
    if (watched == m_brand)
    {
        if (event->type() == QEvent::Enter)
        {
            m_brandHovered = true;
            updateRate();
        }
        else if (event->type() == QEvent::Leave || event->type() == QEvent::Hide)
        {
            m_brandHovered = false;
            updateRate();
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::saveSettings()
{
    m_settings.periodIndex = m_periods->checkedId();
    m_settings.viewIndex = m_view->checkedId();
    m_settings.windowGeometry = saveGeometry();
    m_settings.save();
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    saveSettings();
    QMainWindow::closeEvent(event);
}

void MainWindow::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    painter.fillRect(rect(), Qt::transparent);
    painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
    QPainterPath outline;
    outline.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 13, 13);
    painter.setClipPath(outline);
    const QColor background = m_glassEnabled
        ? (m_inSystemMove ? QColor(233, 235, 227, 210) : QColor(244, 245, 237, 30))
        : QColor(233, 235, 227);
    painter.fillPath(outline, background);
    QLinearGradient wash(0, 0, width(), height());
    wash.setColorAt(0, QColor(255, 255, 255, 35));
    wash.setColorAt(1, QColor(95, 103, 84, 8));
    painter.fillPath(outline, wash);
    painter.drawTiledPixmap(rect(), m_grain);
    painter.setClipping(false);
    painter.setPen(QPen(QColor(255, 255, 255, 110), 1));
    painter.drawPath(outline);
}

void MainWindow::resizeEvent(QResizeEvent* event)
{
    QMainWindow::resizeEvent(event);
    if (!m_screenSyncTimer->isActive())
    {
        updateWindowRegion();
    }
    fitTotal();
    m_empty->setGeometry(m_list->viewport()->rect());
}

void MainWindow::showEvent(QShowEvent* event)
{
    QMainWindow::showEvent(event);
    if (!m_windowScreenConnection)
    {
        m_windowScreenConnection = connect(windowHandle(), &QWindow::screenChanged,
            this, [this](QScreen* screen)
        {
            trackScreen(screen);
            scheduleScreenSync();
        });
    }
    trackScreen(windowHandle()->screen());
    applyGlass();
    m_empty->setGeometry(m_list->viewport()->rect());
    scheduleScreenSync();
}

void MainWindow::trackScreen(QScreen* screen)
{
    disconnect(m_screenDpiConnection);
    disconnect(m_screenGeometryConnection);
    disconnect(m_screenWorkAreaConnection);
    if (!screen)
    {
        return;
    }
    m_screenDpiConnection = connect(screen, &QScreen::logicalDotsPerInchChanged,
        this, &MainWindow::scheduleScreenSync);
    m_screenGeometryConnection = connect(screen, &QScreen::geometryChanged,
        this, &MainWindow::scheduleScreenSync);
    m_screenWorkAreaConnection = connect(screen, &QScreen::availableGeometryChanged,
        this, &MainWindow::scheduleScreenSync);
}

void MainWindow::scheduleScreenSync()
{
    // 合并同一轮的屏幕事件，等 Qt 完成新 DPI、字体和原生建议尺寸的处理。
    m_screenSyncTimer->start(0);
}

void MainWindow::syncScreen()
{
    QScreen* screen = windowHandle()->screen();
    if (screen && !m_inSystemMove)
    {
        const QSize available = screen->availableGeometry().size();
        const QSize fitted(qMin(width(), available.width()), qMin(height(), available.height()));
        if (fitted != size())
        {
            resize(fitted);
        }
    }
    centralWidget()->layout()->invalidate();
    centralWidget()->layout()->activate();
    m_titleBar->layout()->invalidate();
    m_titleBar->layout()->activate();
    fitTotal();
    centralWidget()->layout()->activate();
    m_list->doItemsLayout();
    if (m_settings.fitWholeRows && !m_inSystemMove)
    {
        // 用顶部布局和实际条目高度反算窗口，默认最多八条，空间不足时整行收缩。
        const int chromeHeight = height() - m_list->viewport()->height();
        const int availableHeight = screen ? screen->availableGeometry().height()
            : chromeHeight + DefaultVisibleRows * UsageListDelegate::RowHeight;
        int viewportHeight = 0;
        for (int row = 0; row < DefaultVisibleRows; ++row)
        {
            const int rowHeight = row < m_list->count()
                ? m_list->sizeHintForRow(row) : UsageListDelegate::RowHeight;
            if (chromeHeight + viewportHeight + rowHeight > availableHeight)
            {
                break;
            }
            viewportHeight += rowHeight;
        }
        const int fittedHeight = chromeHeight + qMax(UsageListDelegate::RowHeight, viewportHeight);
        if (height() != fittedHeight)
        {
            resize(width(), fittedHeight);
            centralWidget()->layout()->activate();
            m_list->doItemsLayout();
        }
    }
    m_empty->setGeometry(m_list->viewport()->rect());
    updateWindowRegion();
    updateBackdrop();
    m_list->viewport()->update();
    update();
}

void MainWindow::applyGlass()
{
#ifdef Q_OS_WIN
    const HWND handle = reinterpret_cast<HWND>(winId());
    const LONG_PTR style = GetWindowLongPtrW(handle, GWL_STYLE);
    SetWindowLongPtrW(handle, GWL_STYLE, (style | WS_THICKFRAME | WS_MINIMIZEBOX | WS_SYSMENU)
        & ~static_cast<LONG_PTR>(WS_MAXIMIZEBOX));
    SetWindowPos(handle, nullptr, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    const DWMNCRENDERINGPOLICY rendering = DWMNCRP_DISABLED;
    DwmSetWindowAttribute(handle, DWMWA_NCRENDERING_POLICY, &rendering, sizeof(rendering));
    const MARGINS margins{0, 0, 0, 0};
    DwmExtendFrameIntoClientArea(handle, &margins);
#endif
    updateWindowRegion();
    updateBackdrop();
}

void MainWindow::updateWindowRegion()
{
#ifdef Q_OS_WIN
    if (!testAttribute(Qt::WA_WState_Created))
    {
        return;
    }
    const HWND handle = reinterpret_cast<HWND>(winId());
    const int nativeWidth = qRound(width() * devicePixelRatioF());
    const int nativeHeight = qRound(height() * devicePixelRatioF());
    const int radius = qRound(13 * devicePixelRatioF());
    // 按实际绘制尺寸裁剪原生窗口，避免帧扩展区形成额外的方形外框。
    const HRGN region = CreateRoundRectRgn(0, 0, nativeWidth + 1,
        nativeHeight + 1, radius * 2, radius * 2);
    if (!SetWindowRgn(handle, region, TRUE))
    {
        DeleteObject(region);
    }
#else
    QPainterPath outline;
    outline.addRoundedRect(QRectF(rect()), 13, 13);
    setMask(QRegion(outline.toFillPolygon().toPolygon()));
#endif
}

void MainWindow::updateBackdrop()
{
#ifdef Q_OS_WIN
    const HWND handle = reinterpret_cast<HWND>(winId());
    struct AccentPolicy
    {
        int state;
        int flags;
        DWORD color;
        int animation;
    };
    struct CompositionData
    {
        int attribute;
        void* data;
        SIZE_T size;
    };
    using SetCompositionAttribute = BOOL(WINAPI*)(HWND, CompositionData*);
    const auto setComposition = reinterpret_cast<SetCompositionAttribute>(
        GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetWindowCompositionAttribute"));
    QSettings personalization(
        QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize"),
        QSettings::NativeFormat);
    HIGHCONTRASTW contrast{};
    contrast.cbSize = sizeof(contrast);
    SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0);
    const bool enabled = personalization.value(QStringLiteral("EnableTransparency"), 1).toBool()
        && !(contrast.dwFlags & HCF_HIGHCONTRASTON);
    // 原生移动和缩放期间使用轻量模糊，避免 Win10 的 Acrylic 拖动卡滞。
    const int accentState = enabled ? (m_inSystemMove ? 3 : 4) : 0;
    AccentPolicy accent{accentState, 2, 0xC0E8ECEB, 0};
    CompositionData compositionData{19, &accent, sizeof(accent)};
    m_glassEnabled = setComposition && setComposition(handle, &compositionData) && enabled;
#endif
    update();
}

bool MainWindow::nativeEvent(const QByteArray& eventType, void* message, long* result)
{
#ifdef Q_OS_WIN
    const MSG* nativeMessage = static_cast<MSG*>(message);
    if (nativeMessage->message == WM_DPICHANGED || nativeMessage->message == WM_DISPLAYCHANGE)
    {
        // 不吞掉消息，由 Qt 应用 Windows 提供的跨屏尺寸，再更新自定义边界。
        scheduleScreenSync();
    }
    if (nativeMessage->message == WM_SIZING)
    {
        m_settings.fitWholeRows = false;
    }
    if (nativeMessage->message == WM_ENTERSIZEMOVE)
    {
        m_inSystemMove = true;
        updateBackdrop();
    }
    else if (nativeMessage->message == WM_EXITSIZEMOVE)
    {
        m_inSystemMove = false;
        updateBackdrop();
        scheduleScreenSync();
    }
    if (nativeMessage->message == WM_NCCALCSIZE && nativeMessage->wParam)
    {
        *result = 0;
        return true;
    }
    if (nativeMessage->message == WM_NCHITTEST)
    {
        POINT nativePoint{GET_X_LPARAM(nativeMessage->lParam), GET_Y_LPARAM(nativeMessage->lParam)};
        ScreenToClient(nativeMessage->hwnd, &nativePoint);
        const QPoint point(qRound(nativePoint.x / devicePixelRatioF()),
            qRound(nativePoint.y / devicePixelRatioF()));
        const bool left = point.x() < 6;
        const bool right = point.x() >= width() - 6;
        const bool top = point.y() < 6;
        const bool bottom = point.y() >= height() - 6;
        if (top || bottom || left || right)
        {
            if (top)
            {
                *result = left ? HTTOPLEFT : (right ? HTTOPRIGHT : HTTOP);
            }
            else if (bottom)
            {
                *result = left ? HTBOTTOMLEFT : (right ? HTBOTTOMRIGHT : HTBOTTOM);
            }
            else
            {
                *result = left ? HTLEFT : HTRIGHT;
            }
            return true;
        }
        const int titleBottom = m_titleBar->mapTo(this, QPoint(0, m_titleBar->height())).y();
        if (point.y() < titleBottom)
        {
            bool interactive = false;
            for (QWidget* widget = childAt(point); widget && widget != this; widget = widget->parentWidget())
            {
                if (qobject_cast<QAbstractButton*>(widget))
                {
                    interactive = true;
                    break;
                }
            }
            if (!interactive)
            {
                *result = HTCAPTION;
                return true;
            }
        }
    }
#endif
    return QMainWindow::nativeEvent(eventType, message, result);
}
