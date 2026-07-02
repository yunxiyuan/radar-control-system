#include "RadarPPIView.h"
#include <QPainter>
#include <QtMath>
#include <algorithm>

RadarPPIView::RadarPPIView(QWidget* parent)
    : QWidget(parent)
{
    setMinimumSize(300, 300);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setAutoFillBackground(true);

    QPalette pal = palette();
    pal.setColor(QPalette::Window, m_bgColor);
    setPalette(pal);
}

void RadarPPIView::setFrame(const radar::RadarFrame& frame)
{
    std::lock_guard<std::mutex> lock(m_dataMutex);
    m_currentFrame = frame;

    // 更新余辉
    if (m_showTrails) {
        for (const auto& pt : frame.points) {
            m_trail.push_back(pt);
        }
        // 限制余辉点数
        if (m_trail.size() > 50000) {
            m_trail.erase(m_trail.begin(), m_trail.begin() + 10000);
        }
    }
}

void RadarPPIView::clear()
{
    std::lock_guard<std::mutex> lock(m_dataMutex);
    m_currentFrame.clear();
    m_trail.clear();
}

// ── 绘图 ─────────────────────────────────────────

void RadarPPIView::paintEvent(QPaintEvent* /*event*/)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    drawRadarCircle(painter);  // 背景圆 + 网格
    drawTargets(painter);       // 目标点迹
    drawScanLine(painter);      // 扫描线
    drawInfoOverlay(painter);   // 文字信息
}

void RadarPPIView::drawRadarCircle(QPainter& painter)
{
    QPointF c = center();
    m_radiusPx = std::min(width(), height()) / 2 - 20;

    // 背景填充
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0, 15, 0));
    painter.drawEllipse(c, m_radiusPx, m_radiusPx);

    drawGrid(painter);

    // 外圈
    painter.setPen(QPen(m_gridColor, 2));
    painter.setBrush(Qt::NoBrush);
    painter.drawEllipse(c, m_radiusPx, m_radiusPx);
}

void RadarPPIView::drawGrid(QPainter& painter)
{
    QPointF c = center();
    painter.setPen(QPen(m_gridColor, 1, Qt::DotLine));

    // 距离刻度圈
    for (int r = m_radiusPx / 4; r <= m_radiusPx; r += m_radiusPx / 4) {
        painter.drawEllipse(c, r, r);
    }

    // 方位刻度线
    painter.setPen(QPen(m_gridColor, 1));
    for (int deg = 0; deg < 360; deg += 30) {
        float rad = qDegreesToRadians(static_cast<float>(deg));
        float x = c.x() + m_radiusPx * std::cos(rad);
        float y = c.y() - m_radiusPx * std::sin(rad);
        float x0 = c.x() + (m_radiusPx - 15) * std::cos(rad);
        float y0 = c.y() - (m_radiusPx - 15) * std::sin(rad);
        painter.drawLine(QPointF(x0, y0), QPointF(x, y));

        // 方位标签
        painter.drawText(QPointF(x - 10, y - 5), QString::number(deg) + "°");
    }
}

void RadarPPIView::drawScanLine(QPainter& painter)
{
    QPointF c = center();
    float rad = qDegreesToRadians(m_azimuth);
    float x = c.x() + m_radiusPx * std::cos(rad);
    float y = c.y() - m_radiusPx * std::sin(rad);

    QPen pen(m_scanColor, 2);
    painter.setPen(pen);
    painter.drawLine(c, QPointF(x, y));

    // 扫描方向箭头
    m_azimuth += 1.0f;
    if (m_azimuth >= 360.0f) m_azimuth -= 360.0f;
}

void RadarPPIView::drawTargets(QPainter& painter)
{
    std::lock_guard<std::mutex> lock(m_dataMutex);

    // 余辉
    if (m_showTrails) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(m_trailColor);
        for (const auto& pt : m_trail) {
            if (!pt.isValid()) continue;
            QPointF pos = polarToWidget(static_cast<float>(pt.range), pt.azimuth);
            painter.drawEllipse(pos, 1.5, 1.5);
        }
    }

    // 当前帧点迹
    painter.setPen(Qt::NoPen);
    painter.setBrush(m_targetColor);
    for (const auto& pt : m_currentFrame.points) {
        if (!pt.isValid()) continue;
        QPointF pos = polarToWidget(static_cast<float>(pt.range), pt.azimuth);
        painter.drawEllipse(pos, 3, 3);
    }
}

void RadarPPIView::drawInfoOverlay(QPainter& painter)
{
    painter.setPen(QColor(0, 255, 0));
    painter.setFont(QFont("monospace", 9));

    int lineHeight = 16;
    int x = 10, y = 20;

    painter.drawText(x, y, QString("帧: %1").arg(m_currentFrame.sequence));
    y += lineHeight;
    painter.drawText(x, y, QString("点数: %1").arg(m_currentFrame.size()));
    y += lineHeight;
    painter.drawText(x, y, QString("量程: %1 m").arg(m_maxRange / 1000.0, 0, 'f', 1));
}

// ── 坐标转换 ─────────────────────────────────────

QPointF RadarPPIView::polarToWidget(float rangeMm, float azimuthDeg) const
{
    QPointF c = center();
    float ratio = static_cast<float>(m_radiusPx) / static_cast<float>(m_maxRange);
    float r = std::min(rangeMm * ratio, static_cast<float>(m_radiusPx));
    float rad = qDegreesToRadians(azimuthDeg);

    return QPointF(
        c.x() + r * std::cos(rad),
        c.y() - r * std::sin(rad)
    );
}

void RadarPPIView::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    m_radiusPx = std::min(width(), height()) / 2 - 20;
}
