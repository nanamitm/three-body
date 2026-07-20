#pragma once

#include <QPointF>
#include <QWidget>

class Simulation;

// シミュレーションを描画し、マウスで視点と初期条件を編集するビュー。
class SimulationView : public QWidget
{
    Q_OBJECT

public:
    explicit SimulationView(Simulation *sim, QWidget *parent = nullptr);

    void setShowTrails(bool on);
    void setShowVelocities(bool on);
    void setFollowCenterOfMass(bool on);
    void fitToContents();

signals:
    // 天体を編集したので状態表示を更新してほしい。
    void simulationEdited();
    // 編集操作中は時間を止めてほしい。
    void editingChanged(bool editing);

protected:
    void paintEvent(QPaintEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    enum class Drag {
        None,
        Pan,         // 視点の平行移動
        MoveBody,    // 天体の位置を変更
        SetVelocity, // 天体の速度を変更
    };

    QPointF worldToScreen(const QPointF &world) const;
    QPointF screenToWorld(const QPointF &screen) const;
    double bodyRadius(int index) const;
    int bodyAt(const QPointF &screen) const;
    void endDrag();
    void updateCursor();

    Simulation *m_sim;
    double m_scale = 120.0; // 1 無次元単位あたりのピクセル数
    QPointF m_offset;       // 重心（または原点）からのパン量
    bool m_showTrails = true;
    bool m_showVelocities = false;
    bool m_followCom = true;

    Drag m_drag = Drag::None;
    int m_dragIndex = -1;
    int m_hoverIndex = -1;
    QPointF m_lastMousePos;
    QPointF m_dragScreenPos;
};
