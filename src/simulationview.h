#pragma once

#include <QPointF>
#include <QWidget>

class Simulation;

// シミュレーション結果を描画するビュー。ホイールで拡大縮小、ドラッグで平行移動。
class SimulationView : public QWidget
{
    Q_OBJECT

public:
    explicit SimulationView(const Simulation *sim, QWidget *parent = nullptr);

    void setShowTrails(bool on);
    void setShowVelocities(bool on);
    void setFollowCenterOfMass(bool on);
    void fitToContents();

protected:
    void paintEvent(QPaintEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;

private:
    QPointF worldToScreen(const QPointF &world) const;

    const Simulation *m_sim;
    double m_scale = 120.0;  // 1 無次元単位あたりのピクセル数
    QPointF m_offset;        // 画面中央に映すワールド座標
    bool m_showTrails = true;
    bool m_showVelocities = false;
    bool m_followCom = true;
    bool m_dragging = false;
    QPointF m_lastMousePos;
};
