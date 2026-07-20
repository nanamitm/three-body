#include "simulation.h"

#include <QRandomGenerator>
#include <algorithm>
#include <cmath>
#include <limits>

namespace {

constexpr double kPi = 3.14159265358979323846;

double dot(const QPointF &a, const QPointF &b)
{
    return a.x() * b.x() + a.y() * b.y();
}

double norm(const QPointF &v)
{
    return std::sqrt(dot(v, v));
}

double cross(const QPointF &a, const QPointF &b)
{
    return a.x() * b.y() - a.y() * b.x();
}

QString bodyName(int index)
{
    if (index < 26)
        return QString(QChar('A' + index));
    return QString::number(index + 1);
}

} // namespace

Simulation::Simulation()
{
    setPreset(Preset::Figure8);
}

void Simulation::setIntegrator(Integrator integrator)
{
    m_integrator = integrator;
    invalidateAcceleration();
}

QString Simulation::integratorKey(Integrator integrator)
{
    switch (integrator) {
    case Integrator::RK4:            return QStringLiteral("rk4");
    case Integrator::VelocityVerlet: return QStringLiteral("verlet");
    case Integrator::Yoshida4:       return QStringLiteral("yoshida4");
    }
    return QStringLiteral("yoshida4");
}

QStringList Simulation::integratorKeys()
{
    return {QStringLiteral("rk4"), QStringLiteral("verlet"), QStringLiteral("yoshida4")};
}

std::optional<Simulation::Integrator> Simulation::integratorFromKey(const QString &key)
{
    const QString k = key.trimmed().toLower();
    for (const auto integrator :
         {Integrator::RK4, Integrator::VelocityVerlet, Integrator::Yoshida4}) {
        if (integratorKey(integrator) == k)
            return integrator;
    }
    return std::nullopt;
}

QString Simulation::presetKey(Preset preset)
{
    switch (preset) {
    case Preset::Figure8:      return QStringLiteral("figure8");
    case Preset::Lagrange:     return QStringLiteral("lagrange");
    case Preset::Pythagorean:  return QStringLiteral("pythagorean");
    case Preset::Hierarchical: return QStringLiteral("hierarchical");
    case Preset::Ring:         return QStringLiteral("ring");
    case Preset::Random:       return QStringLiteral("random");
    }
    return QStringLiteral("figure8");
}

QStringList Simulation::presetKeys()
{
    return {QStringLiteral("figure8"),      QStringLiteral("lagrange"),
            QStringLiteral("pythagorean"),  QStringLiteral("hierarchical"),
            QStringLiteral("ring"),         QStringLiteral("random")};
}

std::optional<Simulation::Preset> Simulation::presetFromKey(const QString &key)
{
    const QString k = key.trimmed().toLower();
    for (const auto preset : {Preset::Figure8, Preset::Lagrange, Preset::Pythagorean,
                              Preset::Hierarchical, Preset::Ring, Preset::Random}) {
        if (presetKey(preset) == k)
            return preset;
    }
    return std::nullopt;
}

bool Simulation::presetHasVariableCount(Preset preset)
{
    return preset == Preset::Ring || preset == Preset::Random;
}

void Simulation::setRequestedBodyCount(int n)
{
    m_requestedCount = std::clamp(n, 2, 200);
}

void Simulation::setPreset(Preset preset)
{
    m_preset = preset;
    m_time = 0.0;
    m_bodies.clear();

    auto addBody = [this](const QPointF &pos, const QPointF &vel, double mass) {
        Body b;
        b.pos = pos;
        b.vel = vel;
        b.mass = mass;
        m_bodies.append(b);
    };

    switch (preset) {
    case Preset::Figure8: {
        // 質量が等しい 3 体が 1 本の 8 の字を追いかける周期解。
        const QPointF r1(-0.97000436, 0.24308753);
        const QPointF v3(-0.93240737, -0.86473146);
        addBody(r1, -v3 / 2.0, 1.0);
        addBody(-r1, -v3 / 2.0, 1.0);
        addBody(QPointF(0.0, 0.0), v3, 1.0);
        m_softening = 1.0e-4;
        break;
    }
    case Preset::Lagrange: {
        // 正三角形を保ったまま重心の周りを回る円軌道解。
        const double a = 2.0;                // 三角形の一辺
        const double r = a / std::sqrt(3.0); // 重心からの距離
        const double omega = std::sqrt(3.0 / (a * a * a));
        for (int i = 0; i < 3; ++i) {
            const double th = 2.0 * kPi * i / 3.0;
            addBody(QPointF(r * std::cos(th), r * std::sin(th)),
                    QPointF(-omega * r * std::sin(th), omega * r * std::cos(th)),
                    1.0);
        }
        m_softening = 1.0e-4;
        break;
    }
    case Preset::Pythagorean: {
        // 3-4-5 の直角三角形の頂点に静止配置。激しい近接遭遇の末に 1 体が放出される。
        addBody(QPointF(1.0, 3.0), QPointF(0.0, 0.0), 3.0);
        addBody(QPointF(-2.0, -1.0), QPointF(0.0, 0.0), 4.0);
        addBody(QPointF(1.0, -1.0), QPointF(0.0, 0.0), 5.0);
        m_softening = 1.0e-3;
        break;
    }
    case Preset::Hierarchical: {
        // 内側の連星と、その周りを大きく回る第三天体。
        const double mBin = 1.0;
        const double sep = 0.6;
        const double vBin = std::sqrt(mBin / (2.0 * sep));
        addBody(QPointF(-sep, 0.0), QPointF(0.0, -vBin), mBin);
        addBody(QPointF(sep, 0.0), QPointF(0.0, vBin), mBin);

        const double mOuter = 0.2;
        const double rOuter = 5.0;
        addBody(QPointF(0.0, rOuter),
                QPointF(-std::sqrt((2.0 * mBin + mOuter) / rOuter), 0.0),
                mOuter);
        m_softening = 1.0e-3;
        break;
    }
    case Preset::Ring: {
        // 重い中心星と、その周りをほぼ円軌道で回る軽い天体のリング。
        const int satellites = std::max(1, m_requestedCount - 1);
        const double mCentral = 100.0;
        const double mSat = 0.05;
        addBody(QPointF(0.0, 0.0), QPointF(0.0, 0.0), mCentral);
        for (int i = 0; i < satellites; ++i) {
            const double th = 2.0 * kPi * i / satellites;
            const double r = 2.0 + 3.0 * double(i % 3) / 3.0;
            const double v = std::sqrt(mCentral / r);
            addBody(QPointF(r * std::cos(th), r * std::sin(th)),
                    QPointF(-v * std::sin(th), v * std::cos(th)),
                    mSat);
        }
        m_softening = 5.0e-3;
        break;
    }
    case Preset::Random: {
        auto *rng = QRandomGenerator::global();
        const int n = std::max(2, m_requestedCount);
        const double extent = 1.5 + 0.35 * std::sqrt(double(n));
        for (int i = 0; i < n; ++i) {
            addBody(QPointF(rng->generateDouble() * 2.0 * extent - extent,
                            rng->generateDouble() * 2.0 * extent - extent),
                    QPointF(rng->generateDouble() * 0.6 - 0.3,
                            rng->generateDouble() * 0.6 - 0.3),
                    0.5 + rng->generateDouble() * 1.5);
        }
        m_softening = 2.0e-2;
        break;
    }
    }

    assignAppearance();
    normalizeToCenterOfMass();
    m_referenceEnergy = totalEnergy();
}

int Simulation::addBody(const QPointF &pos, const QPointF &vel, double mass)
{
    Body b;
    b.pos = pos;
    b.vel = vel;
    b.mass = std::max(1.0e-6, mass);
    b.trail.append(pos);
    m_bodies.append(b);
    assignAppearance();
    invalidateAcceleration();
    rebaseEnergy();
    return m_bodies.size() - 1;
}

void Simulation::removeBody(int index)
{
    if (index < 0 || index >= m_bodies.size())
        return;
    m_bodies.remove(index);
    assignAppearance();
    invalidateAcceleration();
    rebaseEnergy();
}

void Simulation::setBodyPosition(int index, const QPointF &pos)
{
    if (index < 0 || index >= m_bodies.size())
        return;
    m_bodies[index].pos = pos;
    // つかんで動かした軌跡は意味がないので捨てる。
    m_bodies[index].trail.clear();
    m_bodies[index].trail.append(pos);
    invalidateAcceleration();
}

void Simulation::setBodyVelocity(int index, const QPointF &vel)
{
    if (index < 0 || index >= m_bodies.size())
        return;
    m_bodies[index].vel = vel;
}

void Simulation::assignAppearance()
{
    const int n = m_bodies.size();
    for (int i = 0; i < n; ++i) {
        // 3 体までは見分けやすい固定色、それ以上は色相を等分する。
        if (n <= 3) {
            static const QColor fixed[3] = {
                QColor(0xff, 0x6b, 0x6b),
                QColor(0x4e, 0xcd, 0xc4),
                QColor(0xff, 0xd9, 0x3d),
            };
            m_bodies[i].color = fixed[i % 3];
        } else {
            m_bodies[i].color = QColor::fromHsvF(double(i) / n, 0.55, 1.0);
        }
        m_bodies[i].name = bodyName(i);
    }
}

void Simulation::normalizeToCenterOfMass()
{
    double totalMass = 0.0;
    QPointF com(0.0, 0.0);
    QPointF momentum(0.0, 0.0);
    for (const auto &b : m_bodies) {
        totalMass += b.mass;
        com += b.pos * b.mass;
        momentum += b.vel * b.mass;
    }
    if (totalMass <= 0.0)
        return;
    com /= totalMass;
    const QPointF driftVel = momentum / totalMass;
    for (auto &b : m_bodies) {
        b.pos -= com;
        b.vel -= driftVel;
        b.trail.clear();
        b.trail.append(b.pos);
    }
    invalidateAcceleration();
}

void Simulation::accelerations(const State &pos, State &out) const
{
    const int n = m_bodies.size();
    out.resize(n);
    const double eps2 = m_softening * m_softening;
    for (int i = 0; i < n; ++i)
        out[i] = QPointF(0.0, 0.0);

    // 作用・反作用を使って対ごとに 1 回だけ計算する。
    for (int i = 0; i < n; ++i) {
        for (int j = i + 1; j < n; ++j) {
            const QPointF d = pos[j] - pos[i];
            const double r2 = dot(d, d) + eps2;
            const double invR3 = 1.0 / (r2 * std::sqrt(r2));
            out[i] += d * (m_bodies[j].mass * invR3);
            out[j] -= d * (m_bodies[i].mass * invR3);
        }
    }
}

void Simulation::ensureAcceleration()
{
    if (m_accValid && m_acc.size() == m_bodies.size())
        return;
    State pos(m_bodies.size());
    for (int i = 0; i < m_bodies.size(); ++i)
        pos[i] = m_bodies[i].pos;
    accelerations(pos, m_acc);
    m_accValid = true;
}

// v += a * factor（a はキャッシュ済みの現在位置での加速度）
void Simulation::kick(double factor)
{
    ensureAcceleration();
    for (int i = 0; i < m_bodies.size(); ++i)
        m_bodies[i].vel += m_acc[i] * factor;
}

// x += v * factor。位置が動くので加速度キャッシュは無効になる。
void Simulation::drift(double factor)
{
    for (auto &b : m_bodies)
        b.pos += b.vel * factor;
    invalidateAcceleration();
}

void Simulation::integrate(double h)
{
    switch (m_integrator) {
    case Integrator::RK4:
        integrateRK4(h);
        break;
    case Integrator::VelocityVerlet:
        integrateVerlet(h);
        break;
    case Integrator::Yoshida4:
        integrateYoshida4(h);
        break;
    }
}

// kick-drift-kick 形式の leapfrog。2 次精度でシンプレクティック。
void Simulation::integrateVerlet(double h)
{
    kick(h / 2.0);
    drift(h);
    kick(h / 2.0);
}

// 吉田の合成法。leapfrog を 3 つ重ねて 4 次精度にする。
void Simulation::integrateYoshida4(double h)
{
    static const double cbrt2 = std::cbrt(2.0);
    static const double w1 = 1.0 / (2.0 - cbrt2);
    static const double w0 = -cbrt2 / (2.0 - cbrt2);
    static const double c[4] = {w1 / 2.0, (w0 + w1) / 2.0, (w0 + w1) / 2.0, w1 / 2.0};
    static const double d[3] = {w1, w0, w1};

    for (int k = 0; k < 4; ++k) {
        drift(c[k] * h);
        if (k < 3)
            kick(d[k] * h);
    }
}

void Simulation::integrateRK4(double h)
{
    const int n = m_bodies.size();
    State p0(n), v0(n);
    for (int i = 0; i < n; ++i) {
        p0[i] = m_bodies[i].pos;
        v0[i] = m_bodies[i].vel;
    }

    State a1, a2, a3, a4;
    accelerations(p0, a1);

    State p2(n), v2(n);
    for (int i = 0; i < n; ++i) {
        p2[i] = p0[i] + v0[i] * (h / 2.0);
        v2[i] = v0[i] + a1[i] * (h / 2.0);
    }
    accelerations(p2, a2);

    State p3(n), v3(n);
    for (int i = 0; i < n; ++i) {
        p3[i] = p0[i] + v2[i] * (h / 2.0);
        v3[i] = v0[i] + a2[i] * (h / 2.0);
    }
    accelerations(p3, a3);

    State p4(n), v4(n);
    for (int i = 0; i < n; ++i) {
        p4[i] = p0[i] + v3[i] * h;
        v4[i] = v0[i] + a3[i] * h;
    }
    accelerations(p4, a4);

    for (int i = 0; i < n; ++i) {
        m_bodies[i].pos = p0[i] + (v0[i] + (v2[i] + v3[i]) * 2.0 + v4[i]) * (h / 6.0);
        m_bodies[i].vel = v0[i] + (a1[i] + (a2[i] + a3[i]) * 2.0 + a4[i]) * (h / 6.0);
    }
    invalidateAcceleration();
}

double Simulation::stableStep() const
{
    const int n = m_bodies.size();
    if (n < 2)
        return 1.0e-2;

    double minDist = std::numeric_limits<double>::max();
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j)
            minDist = std::min(minDist, norm(m_bodies[j].pos - m_bodies[i].pos));
    minDist = std::max(minDist, m_softening);

    double maxSpeed = 1.0e-6;
    for (const auto &b : m_bodies)
        maxSpeed = std::max(maxSpeed, norm(b.vel));

    State pos(n);
    for (int i = 0; i < n; ++i)
        pos[i] = m_bodies[i].pos;
    State acc;
    accelerations(pos, acc);
    double maxAcc = 1.0e-6;
    for (const auto &a : acc)
        maxAcc = std::max(maxAcc, norm(a));

    // 「最接近距離の何分の一かを移動する時間」を刻み幅の上限にする。
    // 係数は積分器の次数と安定性に合わせる（leapfrog 系は近接遭遇に弱い）。
    double safety = 0.01;
    switch (m_integrator) {
    case Integrator::RK4:            safety = 0.01;  break;
    case Integrator::Yoshida4:       safety = 0.01;  break;
    case Integrator::VelocityVerlet: safety = 0.004; break;
    }

    const double dtVel = minDist / maxSpeed;
    const double dtAcc = std::sqrt(minDist / maxAcc);
    return safety * std::min(dtVel, dtAcc);
}

void Simulation::advance(double dt)
{
    if (dt <= 0.0 || m_bodies.isEmpty())
        return;

    // 刻み幅はブロック単位で見直す。ブロック内は一定なのでシンプレクティック法の
    // 性質をほぼ保ちつつ、フレームの途中で始まる急接近にも追随できる。
    constexpr int kMaxSubSteps = 20000;
    constexpr int kStepsPerBlock = 16;

    double remaining = dt;
    int used = 0;
    while (remaining > 0.0 && used < kMaxSubSteps) {
        const double h = std::min(stableStep(), remaining);
        if (!(h > 0.0))
            break;
        const int steps = std::clamp(static_cast<int>(std::ceil(remaining / h)),
                                     1, std::min(kStepsPerBlock, kMaxSubSteps - used));
        for (int i = 0; i < steps; ++i)
            integrate(h);
        const double advanced = h * steps;
        remaining -= advanced;
        m_time += advanced;
        used += steps;
    }
    // ステップ上限に達した場合、残りは進めない（見た目はスローモーションになる）。

    appendTrailPoints();
}

void Simulation::appendTrailPoints()
{
    if (m_trailLength <= 0)
        return;
    for (auto &b : m_bodies) {
        b.trail.append(b.pos);
        if (b.trail.size() > m_trailLength)
            b.trail.remove(0, b.trail.size() - m_trailLength);
    }
}

void Simulation::setTrailLength(int points)
{
    m_trailLength = std::max(0, points);
    for (auto &b : m_bodies) {
        if (b.trail.size() > m_trailLength)
            b.trail.remove(0, b.trail.size() - m_trailLength);
    }
}

void Simulation::clearTrails()
{
    for (auto &b : m_bodies) {
        b.trail.clear();
        b.trail.append(b.pos);
    }
}

double Simulation::kineticEnergy() const
{
    double k = 0.0;
    for (const auto &b : m_bodies)
        k += 0.5 * b.mass * dot(b.vel, b.vel);
    return k;
}

double Simulation::potentialEnergy() const
{
    const int n = m_bodies.size();
    const double eps2 = m_softening * m_softening;
    double u = 0.0;
    for (int i = 0; i < n; ++i) {
        for (int j = i + 1; j < n; ++j) {
            const QPointF d = m_bodies[j].pos - m_bodies[i].pos;
            u -= m_bodies[i].mass * m_bodies[j].mass / std::sqrt(dot(d, d) + eps2);
        }
    }
    return u;
}

double Simulation::angularMomentum() const
{
    double l = 0.0;
    for (const auto &b : m_bodies)
        l += b.mass * cross(b.pos, b.vel);
    return l;
}

QPointF Simulation::centerOfMass() const
{
    QPointF com(0.0, 0.0);
    double total = 0.0;
    for (const auto &b : m_bodies) {
        com += b.pos * b.mass;
        total += b.mass;
    }
    return total > 0.0 ? com / total : com;
}

double Simulation::characteristicScale() const
{
    const QPointF com = centerOfMass();
    double maxR = 0.0;
    for (const auto &b : m_bodies)
        maxR = std::max(maxR, norm(b.pos - com));
    return std::max(maxR, 0.5);
}
