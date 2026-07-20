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

constexpr int kTrailChunks = 10;    // 軌跡をこの数に分けて濃さを変える
constexpr double kPickSlack = 8.0;  // 天体をつかめる余裕（ピクセル）
constexpr double kNewBodyMass = 1.0;

} // namespace

SimulationView::SimulationView(Simulation *sim, QWidget *parent)
    : QWidget(parent), m_sim(sim)
{
    setMinimumSize(480, 480);
    setMouseTracking(true); // ホバー中の天体を光らせるため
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

QPointF SimulationView::screenToWorld(const QPointF &screen) const
{
    const QPointF center(width() / 2.0, height() / 2.0);
    const QPointF origin = (m_followCom ? m_sim->centerOfMass() : QPointF(0.0, 0.0)) + m_offset;
    const QPointF d = screen - center;
    return origin + QPointF(d.x() / m_scale, -d.y() / m_scale);
}

double SimulationView::bodyRadius(int index) const
{
    const double mass = m_sim->bodies()[index].mass;
    return std::clamp(4.0 * std::cbrt(mass), 3.0, 18.0);
}

int SimulationView::bodyAt(const QPointF &screen) const
{
    const auto &bodies = m_sim->bodies();
    // 後から描かれる（手前の）ものを優先する。
    for (int i = bodies.size() - 1; i >= 0; --i) {
        const QPointF d = worldToScreen(bodies[i].pos) - screen;
        const double r = bodyRadius(i) + kPickSlack;
        if (d.x() * d.x() + d.y() * d.y() <= r * r)
            return i;
    }
    return -1;
}

void SimulationView::updateCursor()
{
    if (m_drag == Drag::Pan)
        setCursor(Qt::ClosedHandCursor);
    else if (m_drag != Drag::None || m_hoverIndex >= 0)
        setCursor(Qt::SizeAllCursor);
    else
        setCursor(Qt::OpenHandCursor);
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

    for (int i = 0; i < bodies.size(); ++i) {
        const auto &b = bodies[i];
        const QPointF sp = worldToScreen(b.pos);
        const double radius = bodyRadius(i);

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

        // つかめる状態・つかんでいる状態を白いリングで示す。
        if (i == m_hoverIndex || i == m_dragIndex) {
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(QColor(255, 255, 255, i == m_dragIndex ? 220 : 120), 1.5));
            p.drawEllipse(sp, radius + 5.0, radius + 5.0);
        }

        if (m_showVelocities) {
            const QPointF tip = sp + QPointF(b.vel.x(), -b.vel.y()) * m_scale * 0.3;
            QColor c = b.color;
            c.setAlphaF(0.8);
            p.setPen(QPen(c, 1.5));
            p.drawLine(sp, tip);
        }
    }

    // 速度を編集中は、つかんだ点までの矢印を出す。
    if (m_drag == Drag::SetVelocity && m_dragIndex >= 0 && m_dragIndex < bodies.size()) {
        const QPointF from = worldToScreen(bodies[m_dragIndex].pos);
        const QPointF to = m_dragScreenPos;
        p.setPen(QPen(QColor(255, 255, 255, 200), 1.5));
        p.setBrush(Qt::NoBrush);
        p.drawLine(from, to);

        const QPointF dir = to - from;
        const double len = std::hypot(dir.x(), dir.y());
        if (len > 1.0) {
            const QPointF u = dir / len;
            const QPointF n(-u.y(), u.x());
            const QPointF head1 = to - u * 10.0 + n * 5.0;
            const QPointF head2 = to - u * 10.0 - n * 5.0;
            p.drawLine(to, head1);
            p.drawLine(to, head2);
        }
        const QPointF v = bodies[m_dragIndex].vel;
        p.drawText(to + QPointF(8, -8),
                   QStringLiteral("|v| = %1").arg(std::hypot(v.x(), v.y()), 0, 'f', 3));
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
    const QPointF pos = event->position();
    const int index = bodyAt(pos);

    if (event->button() == Qt::RightButton) {
        if (index >= 0) {
            m_sim->removeBody(index);
            m_hoverIndex = -1;
            emit simulationEdited();
            update();
        }
        return;
    }

    if (event->button() != Qt::LeftButton)
        return;

    if (event->modifiers() & Qt::ControlModifier) {
        // 新しい天体を置き、そのままドラッグして初速を与える。
        m_dragIndex = m_sim->addBody(screenToWorld(pos), QPointF(0.0, 0.0), kNewBodyMass);
        m_drag = Drag::SetVelocity;
        m_dragScreenPos = pos;
        emit editingChanged(true);
        emit simulationEdited();
    } else if (index >= 0) {
        m_dragIndex = index;
        m_drag = (event->modifiers() & Qt::ShiftModifier) ? Drag::SetVelocity : Drag::MoveBody;
        m_dragScreenPos = pos;
        emit editingChanged(true);
    } else {
        m_drag = Drag::Pan;
        m_lastMousePos = pos;
    }
    updateCursor();
    update();
}

void SimulationView::mouseMoveEvent(QMouseEvent *event)
{
    const QPointF pos = event->position();

    switch (m_drag) {
    case Drag::None: {
        const int hover = bodyAt(pos);
        if (hover != m_hoverIndex) {
            m_hoverIndex = hover;
            updateCursor();
            update();
        }
        return;
    }
    case Drag::Pan: {
        const QPointF delta = pos - m_lastMousePos;
        m_lastMousePos = pos;
        m_offset -= QPointF(delta.x() / m_scale, -delta.y() / m_scale);
        break;
    }
    case Drag::MoveBody:
        m_sim->setBodyPosition(m_dragIndex, screenToWorld(pos));
        emit simulationEdited();
        break;
    case Drag::SetVelocity: {
        m_dragScreenPos = pos;
        // つかんだ天体から引っ張った長さがそのまま速度になる。
        const QPointF v = screenToWorld(pos) - m_sim->bodies()[m_dragIndex].pos;
        m_sim->setBodyVelocity(m_dragIndex, v);
        emit simulationEdited();
        break;
    }
    }
    update();
}

void SimulationView::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton)
        endDrag();
}

void SimulationView::endDrag()
{
    const bool wasEditing = (m_drag == Drag::MoveBody || m_drag == Drag::SetVelocity);
    m_drag = Drag::None;
    m_dragIndex = -1;
    if (wasEditing) {
        // 編集後の状態を新しい基準にする。
        m_sim->rebaseEnergy();
        emit editingChanged(false);
        emit simulationEdited();
    }
    updateCursor();
    update();
}

void SimulationView::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (bodyAt(event->position()) < 0)
        fitToContents();
}

void SimulationView::leaveEvent(QEvent *)
{
    if (m_hoverIndex != -1) {
        m_hoverIndex = -1;
        updateCursor();
        update();
    }
}
