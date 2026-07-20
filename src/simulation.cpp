#include "simulation.h"

#include <QRandomGenerator>
#include <algorithm>
#include <cmath>
#include <limits>

namespace {

constexpr int kBodyCount = 3;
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

} // namespace

Simulation::Simulation()
{
    m_bodies.resize(kBodyCount);
    setPreset(Preset::Figure8);
}

void Simulation::setPreset(Preset preset)
{
    m_preset = preset;
    m_time = 0.0;

    const QColor colors[kBodyCount] = {
        QColor(0xff, 0x6b, 0x6b),
        QColor(0x4e, 0xcd, 0xc4),
        QColor(0xff, 0xd9, 0x3d),
    };
    const QString names[kBodyCount] = {QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("C")};

    m_bodies.resize(kBodyCount);
    for (int i = 0; i < kBodyCount; ++i) {
        m_bodies[i].color = colors[i];
        m_bodies[i].name = names[i];
        m_bodies[i].mass = 1.0;
        m_bodies[i].trail.clear();
    }

    switch (preset) {
    case Preset::Figure8: {
        // 質量が等しい 3 体が 1 本の 8 の字を追いかける周期解。
        const QPointF r1(-0.97000436, 0.24308753);
        const QPointF v3(-0.93240737, -0.86473146);
        m_bodies[0].pos = r1;
        m_bodies[1].pos = -r1;
        m_bodies[2].pos = QPointF(0.0, 0.0);
        m_bodies[0].vel = -v3 / 2.0;
        m_bodies[1].vel = -v3 / 2.0;
        m_bodies[2].vel = v3;
        m_softening = 1.0e-4;
        break;
    }
    case Preset::Lagrange: {
        // 正三角形を保ったまま重心の周りを回る円軌道解。
        const double a = 2.0;           // 三角形の一辺
        const double r = a / std::sqrt(3.0); // 重心からの距離
        const double omega = std::sqrt(3.0 * 1.0 / (a * a * a));
        for (int i = 0; i < kBodyCount; ++i) {
            const double th = 2.0 * kPi * i / kBodyCount;
            m_bodies[i].pos = QPointF(r * std::cos(th), r * std::sin(th));
            m_bodies[i].vel = QPointF(-omega * r * std::sin(th), omega * r * std::cos(th));
        }
        m_softening = 1.0e-4;
        break;
    }
    case Preset::Pythagorean: {
        // 3-4-5 の直角三角形の頂点に静止配置。激しい近接遭遇の末に 1 体が放出される。
        m_bodies[0].mass = 3.0;
        m_bodies[1].mass = 4.0;
        m_bodies[2].mass = 5.0;
        m_bodies[0].pos = QPointF(1.0, 3.0);
        m_bodies[1].pos = QPointF(-2.0, -1.0);
        m_bodies[2].pos = QPointF(1.0, -1.0);
        for (auto &b : m_bodies)
            b.vel = QPointF(0.0, 0.0);
        m_softening = 1.0e-3;
        break;
    }
    case Preset::Hierarchical: {
        // 内側の連星と、その周りを大きく回る第三天体。
        const double mBin = 1.0;
        const double sep = 0.6;
        const double vBin = std::sqrt(mBin / (2.0 * sep)); // 円軌道の連星
        m_bodies[0].mass = mBin;
        m_bodies[1].mass = mBin;
        m_bodies[0].pos = QPointF(-sep, 0.0);
        m_bodies[1].pos = QPointF(sep, 0.0);
        m_bodies[0].vel = QPointF(0.0, -vBin);
        m_bodies[1].vel = QPointF(0.0, vBin);

        const double mOuter = 0.2;
        const double rOuter = 5.0;
        m_bodies[2].mass = mOuter;
        m_bodies[2].pos = QPointF(0.0, rOuter);
        m_bodies[2].vel = QPointF(-std::sqrt((2.0 * mBin + mOuter) / rOuter), 0.0);
        m_softening = 1.0e-3;
        break;
    }
    case Preset::Random: {
        auto *rng = QRandomGenerator::global();
        for (int i = 0; i < kBodyCount; ++i) {
            m_bodies[i].mass = 0.5 + rng->generateDouble() * 1.5;
            m_bodies[i].pos = QPointF(rng->generateDouble() * 4.0 - 2.0,
                                      rng->generateDouble() * 4.0 - 2.0);
            m_bodies[i].vel = QPointF(rng->generateDouble() * 0.6 - 0.3,
                                      rng->generateDouble() * 0.6 - 0.3);
        }
        m_softening = 2.0e-3;
        break;
    }
    }

    // 重心を原点に、全体の運動量をゼロに揃える（描画が流れていかないように）。
    double totalMass = 0.0;
    QPointF com(0.0, 0.0);
    QPointF momentum(0.0, 0.0);
    for (const auto &b : m_bodies) {
        totalMass += b.mass;
        com += b.pos * b.mass;
        momentum += b.vel * b.mass;
    }
    com /= totalMass;
    const QPointF driftVel = momentum / totalMass;
    for (auto &b : m_bodies) {
        b.pos -= com;
        b.vel -= driftVel;
        b.trail.clear();
        b.trail.append(b.pos);
    }

    m_initialEnergy = totalEnergy();
}

Simulation::State Simulation::accelerations(const State &pos) const
{
    State acc{};
    const double eps2 = m_softening * m_softening;
    for (int i = 0; i < kBodyCount; ++i) {
        QPointF a(0.0, 0.0);
        for (int j = 0; j < kBodyCount; ++j) {
            if (i == j)
                continue;
            const QPointF d = pos[j] - pos[i];
            const double r2 = dot(d, d) + eps2;
            const double invR3 = 1.0 / (r2 * std::sqrt(r2));
            a += d * (m_bodies[j].mass * invR3);
        }
        acc[i] = a;
    }
    return acc;
}

void Simulation::integrateRK4(double h)
{
    State p0, v0;
    for (int i = 0; i < kBodyCount; ++i) {
        p0[i] = m_bodies[i].pos;
        v0[i] = m_bodies[i].vel;
    }

    const State a1 = accelerations(p0);

    State p2, v2tmp;
    for (int i = 0; i < kBodyCount; ++i) {
        p2[i] = p0[i] + v0[i] * (h / 2.0);
        v2tmp[i] = v0[i] + a1[i] * (h / 2.0);
    }
    const State a2 = accelerations(p2);

    State p3, v3tmp;
    for (int i = 0; i < kBodyCount; ++i) {
        p3[i] = p0[i] + v2tmp[i] * (h / 2.0);
        v3tmp[i] = v0[i] + a2[i] * (h / 2.0);
    }
    const State a3 = accelerations(p3);

    State p4, v4tmp;
    for (int i = 0; i < kBodyCount; ++i) {
        p4[i] = p0[i] + v3tmp[i] * h;
        v4tmp[i] = v0[i] + a3[i] * h;
    }
    const State a4 = accelerations(p4);

    for (int i = 0; i < kBodyCount; ++i) {
        m_bodies[i].pos = p0[i] + (v0[i] + (v2tmp[i] + v3tmp[i]) * 2.0 + v4tmp[i]) * (h / 6.0);
        m_bodies[i].vel = v0[i] + (a1[i] + (a2[i] + a3[i]) * 2.0 + a4[i]) * (h / 6.0);
    }
}

double Simulation::stableStep() const
{
    double minDist = std::numeric_limits<double>::max();
    for (int i = 0; i < kBodyCount; ++i)
        for (int j = i + 1; j < kBodyCount; ++j)
            minDist = std::min(minDist, norm(m_bodies[j].pos - m_bodies[i].pos));
    minDist = std::max(minDist, m_softening);

    double maxSpeed = 1.0e-6;
    for (const auto &b : m_bodies)
        maxSpeed = std::max(maxSpeed, norm(b.vel));

    State pos{};
    for (int i = 0; i < kBodyCount; ++i)
        pos[i] = m_bodies[i].pos;
    double maxAcc = 1.0e-6;
    for (const auto &a : accelerations(pos))
        maxAcc = std::max(maxAcc, norm(a));

    // 「最接近距離の何分の一かを移動する時間」を刻み幅の上限にする。
    const double dtVel = minDist / maxSpeed;
    const double dtAcc = std::sqrt(minDist / maxAcc);
    return 0.02 * std::min(dtVel, dtAcc);
}

void Simulation::advance(double dt)
{
    if (dt <= 0.0)
        return;

    constexpr int kMaxSubSteps = 20000;
    double remaining = dt;
    int steps = 0;
    while (remaining > 0.0 && steps < kMaxSubSteps) {
        const double h = std::min(remaining, stableStep());
        integrateRK4(h);
        remaining -= h;
        m_time += h;
        ++steps;
    }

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
    double u = 0.0;
    for (int i = 0; i < kBodyCount; ++i) {
        for (int j = i + 1; j < kBodyCount; ++j) {
            const double r = std::sqrt(dot(m_bodies[j].pos - m_bodies[i].pos,
                                           m_bodies[j].pos - m_bodies[i].pos)
                                       + m_softening * m_softening);
            u -= m_bodies[i].mass * m_bodies[j].mass / r;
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
