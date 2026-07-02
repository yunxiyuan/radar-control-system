#pragma once

#include <QWidget>
#include <QPainter>
#include <vector>
#include <mutex>
#include "FrameTypes.h"

/**
 * @brief 雷达 PPI 圆形显示视图（替代 VC6 MFC 的 CView/CDC 绘图）
 *
 * MFC 迁移映射:
 *   CDC::Ellipse()       → QPainter::drawEllipse()
 *   CDC::MoveTo/LineTo() → QPainter::drawLine()
 *   MemDC 双缓冲          → Qt 内置双缓冲（默认开启）
 *   OnDraw() 回调         → paintEvent()
 */
class RadarPPIView : public QWidget {
    Q_OBJECT

public:
    explicit RadarPPIView(QWidget* parent = nullptr);

    // ── 数据输入 ───────────────────────────────

    void setFrame(const radar::RadarFrame& frame);
    void clear();

    // ── 显示参数 ───────────────────────────────

    void setRange(int maxRangeMm) { m_maxRange = maxRangeMm; }
    void setAzimuth(float azimuthDeg) { m_azimuth = azimuthDeg; }
    void setShowTrails(bool show) { m_showTrails = show; }
    void setBackgroundColor(const QColor& c) { m_bgColor = c; }

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    void drawRadarCircle(QPainter& painter);
    void drawScanLine(QPainter& painter);
    void drawTargets(QPainter& painter);
    void drawGrid(QPainter& painter);
    void drawInfoOverlay(QPainter& painter);

    QPointF polarToWidget(float rangeMm, float azimuthDeg) const;
    QPointF center() const { return QPointF(width() / 2.0, height() / 2.0); }

    // ── 数据 ───────────────────────────────────
    radar::RadarFrame m_currentFrame;
    std::vector<radar::ScanPoint> m_trail; // 余辉轨迹
    std::mutex m_dataMutex;

    // ── 显示参数 ───────────────────────────────
    float   m_azimuth     = 0.0f;
    int     m_maxRange    = 15000;     // mm
    int     m_radiusPx    = 280;
    bool    m_showTrails  = true;
    QColor  m_bgColor     = QColor(0, 10, 0);        // 雷达绿背景
    QColor  m_gridColor   = QColor(0, 80, 0, 100);
    QColor  m_scanColor   = QColor(0, 255, 0, 180);
    QColor  m_targetColor = QColor(255, 255, 0);      // 黄色目标
    QColor  m_trailColor  = QColor(0, 180, 0, 80);
};
