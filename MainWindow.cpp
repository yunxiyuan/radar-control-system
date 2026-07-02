#include "MainWindow.h"
#include "RadarPPIView.h"
#include "ParameterDialog.h"
#include "AlarmPanel.h"
#include "SimulatedSerialAdaptor.h"

#ifdef _WIN32
#include "Win32SerialAdaptor.h"
#else
#include "PosixSerialAdaptor.h"
#endif

#include <QThread>

#include <QMenuBar>
#include <QToolBar>
#include <QStatusBar>
#include <QSplitter>
#include <QVBoxLayout>
#include <QMessageBox>
#include <QApplication>
#include <QAction>
#include <QLabel>

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    // 初始化非 GUI 组件
    m_config  = std::make_unique<CConfigManager>("radar_config.ini");
    m_alarms  = std::make_unique<CAlarmEngine>();
    m_logger  = std::make_unique<radar::CDataLogger>("radar_data.bin");

    setupUI();
    setupMenuBar();
    setupToolBar();
    setupStatusBar();
    connectSignals();
    loadConfig();

    setWindowTitle("雷达显控系统 - Linux 版 (Qt6)");

    // 状态刷新定时器
    m_statusTimer = new QTimer(this);
    connect(m_statusTimer, &QTimer::timeout, this, &MainWindow::onPollTimer);
    m_statusTimer->start(200); // 5Hz status update

    // 重绘定时器
    m_redrawTimer = new QTimer(this);
    connect(m_redrawTimer, &QTimer::timeout, m_ppiView,
            static_cast<void (QWidget::*)()>(&QWidget::update));
    m_redrawTimer->start(50); // 20fps
}

MainWindow::~MainWindow()
{
    saveConfig();
    if (m_acquiring) {
        m_processor->stop();
    }
}

// ── UI 布局 ──────────────────────────────────────

void MainWindow::setupUI()
{
    auto* centralWidget = new QWidget(this);
    auto* hSplitter = new QSplitter(Qt::Horizontal, centralWidget);

    // 左侧 PPI 显示
    m_ppiView = new RadarPPIView(hSplitter);
    m_ppiView->setMinimumSize(600, 400);

    // 右侧面板
    auto* rightPanel = new QWidget(hSplitter);
    auto* rightLayout = new QVBoxLayout(rightPanel);

    m_alarmPanel = new AlarmPanel(rightPanel);
    rightLayout->addWidget(m_alarmPanel);

    hSplitter->setStretchFactor(0, 3);
    hSplitter->setStretchFactor(1, 1);

    auto* mainLayout = new QVBoxLayout(centralWidget);
    mainLayout->addWidget(hSplitter);

    setCentralWidget(centralWidget);
    resize(1024, 700);
}

void MainWindow::setupMenuBar()
{
    auto* fileMenu = menuBar()->addMenu("文件(&F)");

    QAction* startAct = fileMenu->addAction("开始采集(&S)");
    startAct->setShortcut(QKeySequence("Ctrl+S"));
    connect(startAct, &QAction::triggered, this, &MainWindow::onStartAcquisition);

    QAction* stopAct = fileMenu->addAction("停止采集(&T)");
    stopAct->setShortcut(QKeySequence("Ctrl+T"));
    connect(stopAct, &QAction::triggered, this, &MainWindow::onStopAcquisition);

    fileMenu->addSeparator();

    QAction* replayAct = fileMenu->addAction("数据回放(&R)...");
    connect(replayAct, &QAction::triggered, this, &MainWindow::onOpenReplay);

    fileMenu->addSeparator();

    QAction* exitAct = fileMenu->addAction("退出(&X)");
    exitAct->setShortcut(QKeySequence::Quit);
    connect(exitAct, &QAction::triggered, qApp, &QApplication::quit);

    auto* viewMenu = menuBar()->addMenu("视图(&V)");
    QAction* clearAct = viewMenu->addAction("清除显示(&C)");
    connect(clearAct, &QAction::triggered, this, &MainWindow::onClearDisplay);

    auto* toolsMenu = menuBar()->addMenu("工具(&T)");
    QAction* settingsAct = toolsMenu->addAction("参数设置(&P)...");
    settingsAct->setShortcut(QKeySequence("Ctrl+P"));
    connect(settingsAct, &QAction::triggered, this, &MainWindow::onOpenSettings);
}

void MainWindow::setupToolBar()
{
    auto* toolbar = addToolBar("主工具栏");
    toolbar->setMovable(false);

    toolbar->addAction("▶ 开始采集", this, &MainWindow::onStartAcquisition);
    toolbar->addAction("⏹ 停止采集", this, &MainWindow::onStopAcquisition);
    toolbar->addSeparator();
    toolbar->addAction("⚙ 参数设置", this, &MainWindow::onOpenSettings);
    toolbar->addAction("🗑 清除", this, &MainWindow::onClearDisplay);
}

void MainWindow::setupStatusBar()
{
    statusBar()->showMessage("就绪 | 等待串口连接...");
}

void MainWindow::connectSignals()
{
    // 告警引擎 → GUI
    m_alarms->setHandler([this](const CAlarmEngine::AlarmRecord& rec) {
        QMetaObject::invokeMethod(this, [this, code = rec.code, msg = rec.message]() {
            onAlarmReceived(code, msg);
        }, Qt::QueuedConnection);
    });
}

// ── 配置加载 ─────────────────────────────────────

void MainWindow::loadConfig()
{
    m_config->load();

    ISerialPort::Config serCfg;
    serCfg.portName   = m_config->get<std::string>("Serial", "Port", "/dev/ttyUSB0");
    serCfg.baudRate   = m_config->get<int>("Serial", "BaudRate", 115200);
    serCfg.dataBits   = static_cast<uint8_t>(m_config->get<int>("Serial", "DataBits", 8));
    serCfg.rs485Mode  = m_config->get<int>("Serial", "RS485", 1) != 0;

    m_ppiView->setRange(m_config->get<int>("Radar", "MaxRange", 15000));
}

void MainWindow::saveConfig()
{
    m_config->save();
}

// ── 槽函数 ───────────────────────────────────────

void MainWindow::onStartAcquisition()
{
    if (m_acquiring) return;

    ISerialPort::Config serCfg;
    serCfg.portName  = m_config->get<std::string>("Serial", "Port", "/dev/ttyUSB0");
    serCfg.baudRate  = m_config->get<int>("Serial", "BaudRate", 115200);
    serCfg.dataBits  = 8;
    serCfg.rs485Mode = true;

    std::unique_ptr<ISerialPort> adaptor;
    if (m_config->get<int>("Serial", "Simulation", 0)) {
        adaptor = std::make_unique<SimulatedSerialAdaptor>();
    }
#ifdef _WIN32
    else {
        adaptor = std::make_unique<Win32SerialAdaptor>();
    }
#else
    else {
        adaptor = std::make_unique<PosixSerialAdaptor>();
    }
#endif

    m_processor = std::make_unique<radar::CDataProcessor>(std::move(adaptor));

    m_processor->setFrameCallback([this](const radar::RadarFrame& frame) {
        QMetaObject::invokeMethod(this, [this, frame]() {
            onFrameReceived(frame);
        }, Qt::QueuedConnection);
    });

    m_processor->setAlarmCallback([this](int code, const std::string& msg) {
        QMetaObject::invokeMethod(this, [this, code, msg]() {
            onAlarmReceived(code, msg);
        }, Qt::QueuedConnection);
    });

    if (m_processor->start(serCfg)) {
        m_acquiring = true;
        m_logger->newSession();
        const char* mode = m_config->get<int>("Serial", "Simulation", 0) ? "模拟模式" : "串口模式";
        statusBar()->showMessage(
            QString("%1 | %2 | %3 bps")
                .arg(mode)
                .arg(QString::fromStdString(serCfg.portName))
                .arg(serCfg.baudRate));
    } else {
        QMessageBox::critical(this, "错误", "无法打开串口，请检查连接和参数设置。");
    }
}

void MainWindow::onStopAcquisition()
{
    if (!m_acquiring) return;
    m_processor->stop();
    m_processor.reset();
    m_acquiring = false;
    statusBar()->showMessage("已停止采集");
}

void MainWindow::onOpenSettings()
{
    if (!m_paramDialog) {
        m_paramDialog = new ParameterDialog(m_config.get(), this);
    }
    m_paramDialog->exec();
}

void MainWindow::onOpenReplay()
{
    auto frames = m_logger->loadAll();
    if (frames.empty()) {
        QMessageBox::information(this, "回放", "无已记录数据");
        return;
    }

    statusBar()->showMessage(QString("回放 %1 帧").arg(frames.size()));

    // 逐帧回放
    for (size_t i = 0; i < frames.size(); ++i) {
        m_ppiView->setFrame(frames[i]);
        QApplication::processEvents();
        QThread::msleep(50); // 模拟 20Hz 帧率
    }

    statusBar()->showMessage("回放完成");
}

void MainWindow::onClearDisplay()
{
    m_ppiView->clear();
}

void MainWindow::onFrameReceived(const radar::RadarFrame& frame)
{
    m_ppiView->setFrame(frame);
    m_logger->append(frame);

    // 运动检测
    auto movers = m_processor->detectMovingTargets(frame);
    for (const auto& pt : movers) {
        m_alarms->info(100, "运动目标: 方位 " + std::to_string(pt.azimuth) +
                            "°, 距离 " + std::to_string(pt.range) + "mm");
    }
}

void MainWindow::onAlarmReceived(int code, const std::string& msg)
{
    m_alarmPanel->addAlarm(code, QString::fromStdString(msg));
}

void MainWindow::onPollTimer()
{
    if (!m_acquiring || !m_processor) return;

    QString stats = QString("帧: %1 | CRC错误: %2 | 字节: %3")
        .arg(m_processor->totalFrames())
        .arg(m_processor->crcErrors())
        .arg(m_processor->totalBytes());
    statusBar()->showMessage(stats);
}
