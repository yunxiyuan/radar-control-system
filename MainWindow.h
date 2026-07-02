#pragma once

#include <QMainWindow>
#include <QTimer>
#include <memory>
#include <mutex>
#include "CDataProcessor.h"
#include "CConfigManager.h"
#include "CAlarmEngine.h"
#include "CDataLogger.h"

class RadarPPIView;
class ParameterDialog;
class AlarmPanel;

/**
 * @brief 雷达显控主窗口（替代 VC6 MFC 的 CMainFrame）
 *
 * 布局:
 *   ┌─────────────┬──────────┐
 *   │             │ 告警面板  │
 *   │  PPI 显示   │          │
 *   │             │ 状态栏    │
 *   │             ├──────────┤
 *   │             │ 工具栏    │
 *   └─────────────┴──────────┘
 */
class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

private slots:
    void onStartAcquisition();
    void onStopAcquisition();
    void onOpenSettings();
    void onOpenReplay();
    void onClearDisplay();
    void onFrameReceived(const radar::RadarFrame& frame);
    void onAlarmReceived(int code, const std::string& msg);
    void onPollTimer();

private:
    void setupUI();
    void setupMenuBar();
    void setupToolBar();
    void setupStatusBar();
    void connectSignals();
    void loadConfig();
    void saveConfig();

    // ── 核心组件 ───────────────────────────────
    std::unique_ptr<radar::CDataProcessor> m_processor;
    std::unique_ptr<CConfigManager>        m_config;
    std::unique_ptr<CAlarmEngine>          m_alarms;
    std::unique_ptr<radar::CDataLogger>    m_logger;

    // ── GUI 组件 ───────────────────────────────
    RadarPPIView*     m_ppiView   = nullptr;
    AlarmPanel*       m_alarmPanel = nullptr;
    ParameterDialog*  m_paramDialog = nullptr;

    // ── 定时器 ─────────────────────────────────
    QTimer* m_statusTimer = nullptr;
    QTimer* m_redrawTimer = nullptr;

    // ── 状态 ───────────────────────────────────
    bool m_acquiring = false;
    radar::RadarFrame m_latestFrame;
    std::mutex m_frameLock;
};
