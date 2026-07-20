#pragma once

#include "body.h"

#include <QStringList>
#include <QVector>
#include <optional>

// 重力多体系の数値積分。単位は G = 1 の無次元系。
class Simulation
{
public:
    enum class Preset {
        Figure8,      // Chenciner–Montgomery の 8 の字解（3 体）
        Lagrange,     // 正三角形（ラグランジュ）解（3 体）
        Pythagorean,  // Burrau のピタゴラス三体問題（3 体）
        Hierarchical, // 連星 + 外側を回る第三天体（3 体）
        Ring,         // 中心星 + 円軌道のリング（N 体）
        Random,       // ランダム初期条件（N 体）
    };

    // 時間積分の方式。Verlet と Yoshida4 はシンプレクティックで、
    // 刻み幅が一定なら長時間でもエネルギーが系統的にはずれない。
    enum class Integrator {
        RK4,            // 4 次ルンゲ＝クッタ（非シンプレクティック）
        VelocityVerlet, // 2 次シンプレクティック（leapfrog）
        Yoshida4,       // 4 次シンプレクティック（吉田の合成法）
    };

    Simulation();

    void setIntegrator(Integrator integrator);
    Integrator integrator() const { return m_integrator; }
    static QString integratorKey(Integrator integrator);
    static QStringList integratorKeys();
    static std::optional<Integrator> integratorFromKey(const QString &key);

    void setPreset(Preset preset);
    Preset preset() const { return m_preset; }
    void reset() { setPreset(m_preset); }

    // コマンドラインや設定で使う安定した識別子（表示名とは別）。
    static QString presetKey(Preset preset);
    static QStringList presetKeys();
    static std::optional<Preset> presetFromKey(const QString &key);

    // Ring / Random で生成する天体数。他のプリセットでは無視される。
    void setRequestedBodyCount(int n);
    int requestedBodyCount() const { return m_requestedCount; }
    static bool presetHasVariableCount(Preset preset);

    // dt だけ時間を進める。1 フレーム内は刻み幅を一定に保つ（シンプレクティック性のため）。
    void advance(double dt);

    const QVector<Body> &bodies() const { return m_bodies; }
    int bodyCount() const { return m_bodies.size(); }

    // --- マウス編集用 ---
    // 追加された天体の添字を返す。
    int addBody(const QPointF &pos, const QPointF &vel, double mass);
    void removeBody(int index);
    void setBodyPosition(int index, const QPointF &pos);
    void setBodyVelocity(int index, const QPointF &vel);
    // 編集後に |ΔE/E₀| の基準を取り直す。
    void rebaseEnergy() { m_referenceEnergy = totalEnergy(); }
    double time() const { return m_time; }

    double kineticEnergy() const;
    double potentialEnergy() const;
    double totalEnergy() const { return kineticEnergy() + potentialEnergy(); }
    double referenceEnergy() const { return m_referenceEnergy; }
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
    using State = QVector<QPointF>;

    void accelerations(const State &pos, State &out) const;
    void integrate(double h);
    void integrateRK4(double h);
    void integrateVerlet(double h);
    void integrateYoshida4(double h);
    void kick(double factor);
    void drift(double factor);
    void ensureAcceleration();
    void invalidateAcceleration() { m_accValid = false; }
    double stableStep() const;
    void appendTrailPoints();
    void normalizeToCenterOfMass();
    void assignAppearance();

    QVector<Body> m_bodies;
    Preset m_preset = Preset::Figure8;
    Integrator m_integrator = Integrator::Yoshida4;

    // leapfrog 系で 1 ステップあたりの加速度評価を 1 回に抑えるためのキャッシュ。
    State m_acc;
    bool m_accValid = false;

    int m_requestedCount = 12;
    double m_time = 0.0;
    double m_referenceEnergy = 0.0;
    double m_softening = 1.0e-3;
    int m_trailLength = 1500;
};
