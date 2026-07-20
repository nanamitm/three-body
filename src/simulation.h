#pragma once

#include "body.h"

#include <QVector>
#include <array>

// 三体問題の数値積分。単位は G = 1 の無次元系。
class Simulation
{
public:
    enum class Preset {
        Figure8,     // Chenciner–Montgomery の 8 の字解
        Lagrange,    // 正三角形（ラグランジュ）解
        Pythagorean, // Burrau のピタゴラス三体問題（3-4-5）
        Hierarchical, // 連星 + 外側を回る第三天体
        Random,      // ランダム初期条件
    };

    Simulation();

    void setPreset(Preset preset);
    Preset preset() const { return m_preset; }
    void reset() { setPreset(m_preset); }

    // dt だけ時間を進める。近接遭遇時は内部で自動的に細かく刻む。
    void advance(double dt);

    const QVector<Body> &bodies() const { return m_bodies; }
    double time() const { return m_time; }

    double kineticEnergy() const;
    double potentialEnergy() const;
    double totalEnergy() const { return kineticEnergy() + potentialEnergy(); }
    double initialEnergy() const { return m_initialEnergy; }
    double angularMomentum() const;
    QPointF centerOfMass() const;

    // 系の広がり（重心から最も遠い天体までの距離）。ビューの初期倍率に使う。
    double characteristicScale() const;

    void setTrailLength(int points);
    int trailLength() const { return m_trailLength; }
    void clearTrails();

    double softening() const { return m_softening; }
    void setSoftening(double eps) { m_softening = eps; }

private:
    using State = std::array<QPointF, 3>;

    State accelerations(const State &pos) const;
    void integrateRK4(double dt);
    double stableStep() const;
    void appendTrailPoints();

    QVector<Body> m_bodies;
    Preset m_preset = Preset::Figure8;
    double m_time = 0.0;
    double m_initialEnergy = 0.0;
    double m_softening = 1.0e-3;
    int m_trailLength = 1500;
};
