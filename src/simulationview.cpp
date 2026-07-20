#include "simulationview.h"

#include "simulation.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>

namespace {
constexpr int kTrailChunks = 10; // 軌跡をこの数に分けて濃さを変える
}

SimulationView::SimulationView(const Simulation *sim, QWidget *parent)
    : QWidget(parent), m_sim(sim)
{
    setMinimumSize(480, 480);
    setMouseTracking(false);
    setAutoFillBackground(false);
    setCursor(Qt::OpenHandCursor);
}

void SimulationView::setShowTrails(bool on)
{
    m_showTrails = on;
    update();
}

void SimulationView::setShowVelocities(bool on)
{
    m_showVelocities = on;
    update();
}

void SimulationView::setFollowCenterOfMass(bool on)
{
    m_followCom = on;
    update();
}

void SimulationView::fitToContents()
{
    const double scale = m_sim->characteristicScale();
    const double halfExtent = std::min(width(), height()) / 2.0;
    m_scale = std::max(4.0, halfExtent / (scale * 1.4));
    m_offset = QPointF(0.0, 0.0);
    update();
}

QPointF SimulationView::worldToScreen(const QPointF &world) const
{
    const QPointF center(width() / 2.0, height() / 2.0);
    const QPointF origin = (m_followCom ? m_sim->centerOfMass() : QPointF(0.0, 0.0)) + m_offset;
    const QPointF d = world - origin;
    // y 軸は数学の向き（上が正）に合わせて反転する。
    return center + QPointF(d.x() * m_scale, -d.y() * m_scale);
}

void SimulationView::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(rect(), QColor(0x0b, 0x0d, 0x14));

    const auto &bodies = m_sim->bodies();

    if (m_showTrails) {
        for (const auto &b : bodies) {
            const int n = b.trail.size();
            if (n < 2)
                continue;
            for (int chunk = 0; chunk < kTrailChunks; ++chunk) {
                const int from = static_cast<int>(std::floor(double(n - 1) * chunk / kTrailChunks));
                const int to = static_cast<int>(std::floor(double(n - 1) * (chunk + 1) / kTrailChunks));
                if (to - from < 1)
                    continue;
                QPainterPath path(worldToScreen(b.trail[from]));
                for (int i = from + 1; i <= to; ++i)
                    path.lineTo(worldToScreen(b.trail[i]));

                QColor c = b.color;
                c.setAlphaF(0.06 + 0.5 * (double(chunk + 1) / kTrailChunks));
                p.setPen(QPen(c, 1.4));
                p.drawPath(path);
            }
        }
    }

    for (const auto &b : bodies) {
        const QPointF sp = worldToScreen(b.pos);
        const double radius = std::clamp(4.0 * std::cbrt(b.mass), 3.0, 18.0);

        QRadialGradient glow(sp, radius * 4.0);
        QColor g = b.color;
        g.setAlphaF(0.35);
        glow.setColorAt(0.0, g);
        g.setAlphaF(0.0);
        glow.setColorAt(1.0, g);
        p.setPen(Qt::NoPen);
        p.setBrush(glow);
        p.drawEllipse(sp, radius * 4.0, radius * 4.0);

        p.setBrush(b.color);
        p.drawEllipse(sp, radius, radius);

        if (m_showVelocities) {
            const QPointF tip = sp + QPointF(b.vel.x(), -b.vel.y()) * m_scale * 0.3;
            QColor c = b.color;
            c.setAlphaF(0.8);
            p.setPen(QPen(c, 1.5));
            p.drawLine(sp, tip);
        }
    }

    // 重心
    const QPointF comScreen = worldToScreen(m_sim->centerOfMass());
    p.setPen(QPen(QColor(255, 255, 255, 90), 1.0));
    p.setBrush(Qt::NoBrush);
    p.drawLine(comScreen + QPointF(-6, 0), comScreen + QPointF(6, 0));
    p.drawLine(comScreen + QPointF(0, -6), comScreen + QPointF(0, 6));

    // スケールバー
    const double barPixels = 100.0;
    const double barWorld = barPixels / m_scale;
    p.setPen(QPen(QColor(255, 255, 255, 120), 1.0));
    const QPointF barStart(16, height() - 20);
    p.drawLine(barStart, barStart + QPointF(barPixels, 0));
    p.drawLine(barStart + QPointF(0, -4), barStart + QPointF(0, 4));
    p.drawLine(barStart + QPointF(barPixels, -4), barStart + QPointF(barPixels, 4));
    p.drawText(barStart + QPointF(0, -8), QString::number(barWorld, 'g', 3) + QStringLiteral(" [L]"));
}

void SimulationView::wheelEvent(QWheelEvent *event)
{
    const double factor = std::pow(1.0015, event->angleDelta().y());
    m_scale = std::clamp(m_scale * factor, 0.5, 20000.0);
    update();
}

void SimulationView::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_dragging = true;
        m_lastMousePos = event->position();
        setCursor(Qt::ClosedHandCursor);
    }
}

void SimulationView::mouseMoveEvent(QMouseEvent *event)
{
    if (!m_dragging)
        return;
    const QPointF delta = event->position() - m_lastMousePos;
    m_lastMousePos = event->position();
    m_offset -= QPointF(delta.x() / m_scale, -delta.y() / m_scale);
    update();
}

void SimulationView::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_dragging = false;
        setCursor(Qt::OpenHandCursor);
    }
}

void SimulationView::mouseDoubleClickEvent(QMouseEvent *)
{
    m_offset = QPointF(0.0, 0.0);
    fitToContents();
}
