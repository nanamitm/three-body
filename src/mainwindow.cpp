#include "mainwindow.h"

#include "simulationview.h"

#include <QCheckBox>
#include <QComboBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

namespace {
constexpr int kFrameIntervalMs = 16;
}

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    setWindowTitle(tr("三体問題シミュレーション"));

    m_view = new SimulationView(&m_sim, this);
    connect(m_view, &SimulationView::simulationEdited, this, &MainWindow::updateReadout);
    connect(m_view, &SimulationView::editingChanged, this,
            [this](bool editing) { m_editingPause = editing; });

    auto *central = new QWidget(this);
    auto *layout = new QHBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_view, 1);
    layout->addWidget(buildControlPanel(), 0);
    setCentralWidget(central);

    m_timer = new QTimer(this);
    m_timer->setInterval(kFrameIntervalMs);
    connect(m_timer, &QTimer::timeout, this, &MainWindow::onTick);
    m_timer->start();

    auto *playShortcut = new QShortcut(QKeySequence(Qt::Key_Space), this);
    connect(playShortcut, &QShortcut::activated, this, &MainWindow::togglePlay);
    auto *resetShortcut = new QShortcut(QKeySequence(Qt::Key_R), this);
    connect(resetShortcut, &QShortcut::activated, this, &MainWindow::resetSimulation);

    resize(1180, 780);
    QTimer::singleShot(0, this, [this] { m_view->fitToContents(); });
    updateReadout();
}

QWidget *MainWindow::buildControlPanel()
{
    auto *panel = new QWidget(this);
    panel->setFixedWidth(300);
    auto *v = new QVBoxLayout(panel);
    v->setContentsMargins(14, 14, 14, 14);
    v->setSpacing(10);

    m_presetBox = new QComboBox(panel);
    m_presetBox->addItem(tr("8 の字解（周期解）"), int(Simulation::Preset::Figure8));
    m_presetBox->addItem(tr("ラグランジュ正三角形"), int(Simulation::Preset::Lagrange));
    m_presetBox->addItem(tr("ピタゴラス三体問題"), int(Simulation::Preset::Pythagorean));
    m_presetBox->addItem(tr("連星 + 外側の第三天体"), int(Simulation::Preset::Hierarchical));
    m_presetBox->addItem(tr("中心星 + リング（N 体）"), int(Simulation::Preset::Ring));
    m_presetBox->addItem(tr("ランダム初期条件（N 体）"), int(Simulation::Preset::Random));
    connect(m_presetBox, &QComboBox::currentIndexChanged, this, &MainWindow::onPresetChanged);
    v->addWidget(new QLabel(tr("初期条件"), panel));
    v->addWidget(m_presetBox);

    auto *countRow = new QHBoxLayout;
    countRow->addWidget(new QLabel(tr("天体数"), panel));
    m_countSpin = new QSpinBox(panel);
    m_countSpin->setRange(2, 200);
    m_countSpin->setValue(m_sim.requestedBodyCount());
    m_countSpin->setEnabled(Simulation::presetHasVariableCount(m_sim.preset()));
    connect(m_countSpin, &QSpinBox::valueChanged, this, [this](int n) {
        m_sim.setRequestedBodyCount(n);
        if (Simulation::presetHasVariableCount(m_sim.preset())) {
            m_sim.reset();
            m_view->fitToContents();
            updateReadout();
        }
    });
    countRow->addWidget(m_countSpin, 1);
    v->addLayout(countRow);

    m_integratorBox = new QComboBox(panel);
    m_integratorBox->addItem(tr("Yoshida 4 次（シンプレクティック）"),
                             int(Simulation::Integrator::Yoshida4));
    m_integratorBox->addItem(tr("Velocity Verlet（シンプレクティック）"),
                             int(Simulation::Integrator::VelocityVerlet));
    m_integratorBox->addItem(tr("ルンゲ＝クッタ 4 次"), int(Simulation::Integrator::RK4));
    connect(m_integratorBox, &QComboBox::currentIndexChanged, this, [this](int index) {
        m_sim.setIntegrator(
            static_cast<Simulation::Integrator>(m_integratorBox->itemData(index).toInt()));
    });
    v->addWidget(new QLabel(tr("積分器"), panel));
    v->addWidget(m_integratorBox);

    auto *buttons = new QHBoxLayout;
    m_playButton = new QPushButton(tr("一時停止"), panel);
    connect(m_playButton, &QPushButton::clicked, this, &MainWindow::togglePlay);
    auto *resetButton = new QPushButton(tr("リセット"), panel);
    connect(resetButton, &QPushButton::clicked, this, &MainWindow::resetSimulation);
    buttons->addWidget(m_playButton);
    buttons->addWidget(resetButton);
    v->addLayout(buttons);

    auto *fitButton = new QPushButton(tr("表示を全体に合わせる"), panel);
    connect(fitButton, &QPushButton::clicked, m_view, &SimulationView::fitToContents);
    v->addWidget(fitButton);

    auto *speedLabel = new QLabel(tr("再生速度: 1.00×"), panel);
    m_speedSlider = new QSlider(Qt::Horizontal, panel);
    m_speedSlider->setRange(-200, 200); // 対数スケール: 10^(x/100)
    m_speedSlider->setValue(0);
    connect(m_speedSlider, &QSlider::valueChanged, this, [speedLabel](int value) {
        speedLabel->setText(tr("再生速度: %1×")
                                .arg(std::pow(10.0, value / 100.0), 0, 'f', 2));
    });
    v->addWidget(speedLabel);
    v->addWidget(m_speedSlider);

    auto *trailLabel = new QLabel(tr("軌跡の長さ: 1500"), panel);
    m_trailSlider = new QSlider(Qt::Horizontal, panel);
    m_trailSlider->setRange(0, 5000);
    m_trailSlider->setValue(m_sim.trailLength());
    connect(m_trailSlider, &QSlider::valueChanged, this, [this, trailLabel](int value) {
        m_sim.setTrailLength(value);
        trailLabel->setText(tr("軌跡の長さ: %1").arg(value));
    });
    v->addWidget(trailLabel);
    v->addWidget(m_trailSlider);

    m_trailCheck = new QCheckBox(tr("軌跡を表示"), panel);
    m_trailCheck->setChecked(true);
    connect(m_trailCheck, &QCheckBox::toggled, m_view, &SimulationView::setShowTrails);
    v->addWidget(m_trailCheck);

    m_velocityCheck = new QCheckBox(tr("速度ベクトルを表示"), panel);
    connect(m_velocityCheck, &QCheckBox::toggled, m_view, &SimulationView::setShowVelocities);
    v->addWidget(m_velocityCheck);

    m_followCheck = new QCheckBox(tr("重心を画面中央に固定"), panel);
    m_followCheck->setChecked(true);
    connect(m_followCheck, &QCheckBox::toggled, m_view, &SimulationView::setFollowCenterOfMass);
    v->addWidget(m_followCheck);

    auto *infoBox = new QGroupBox(tr("状態量"), panel);
    auto *infoLayout = new QVBoxLayout(infoBox);
    infoLayout->setContentsMargins(4, 4, 4, 4);
    m_readout = new QLabel;
    m_readout->setTextFormat(Qt::PlainText);
    m_readout->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    QFont mono(QStringLiteral("Consolas"));
    mono.setStyleHint(QFont::Monospace);
    mono.setPointSize(9);
    m_readout->setFont(mono);
    // 天体数が多いとリストが伸びるのでスクロールできるようにする。
    auto *scroll = new QScrollArea(infoBox);
    scroll->setWidget(m_readout);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    infoLayout->addWidget(scroll);
    v->addWidget(infoBox, 1);
    auto *help = new QLabel(tr("視点: ホイールで拡大縮小、背景ドラッグで移動\n"
                               "　　　背景ダブルクリックで表示リセット\n"
                               "編集: 天体をドラッグして移動\n"
                               "　　　Shift + ドラッグで速度を変更\n"
                               "　　　Ctrl + ドラッグで天体を追加\n"
                               "　　　右クリックで天体を削除\n"
                               "Space = 再生・停止、R = リセット"),
                            panel);
    help->setWordWrap(true);
    v->addWidget(help);

    return panel;
}

void MainWindow::applyStartupOptions(std::optional<Simulation::Preset> preset,
                                     std::optional<int> bodyCount,
                                     std::optional<Simulation::Integrator> integrator)
{
    if (integrator) {
        const int index = m_integratorBox->findData(int(*integrator));
        if (index >= 0)
            m_integratorBox->setCurrentIndex(index);
        m_sim.setIntegrator(*integrator);
    }
    if (bodyCount) {
        m_sim.setRequestedBodyCount(*bodyCount);
        QSignalBlocker blocker(m_countSpin);
        m_countSpin->setValue(m_sim.requestedBodyCount());
    }
    if (preset) {
        const int index = m_presetBox->findData(int(*preset));
        if (index >= 0)
            m_presetBox->setCurrentIndex(index); // onPresetChanged 経由で反映される
    } else if (bodyCount && Simulation::presetHasVariableCount(m_sim.preset())) {
        m_sim.reset();
    }
    m_view->fitToContents();
    updateReadout();
}

void MainWindow::onTick()
{
    if (m_running && !m_editingPause) {
        const double speed = std::pow(10.0, m_speedSlider->value() / 100.0);
        m_sim.advance(kFrameIntervalMs / 1000.0 * speed);
    }
    m_view->update();
    if (++m_frameCounter % 4 == 0)
        updateReadout();
}

void MainWindow::togglePlay()
{
    m_running = !m_running;
    m_playButton->setText(m_running ? tr("一時停止") : tr("再生"));
}

void MainWindow::resetSimulation()
{
    m_sim.reset();
    m_view->fitToContents();
    updateReadout();
}

void MainWindow::onPresetChanged(int index)
{
    const auto preset = static_cast<Simulation::Preset>(m_presetBox->itemData(index).toInt());
    m_sim.setPreset(preset);
    m_countSpin->setEnabled(Simulation::presetHasVariableCount(preset));
    m_view->fitToContents();
    updateReadout();
}

void MainWindow::updateReadout()
{
    const double e0 = m_sim.referenceEnergy();
    const double e = m_sim.totalEnergy();
    const double drift = std::abs(e0) > 0.0 ? std::abs((e - e0) / e0) : 0.0;

    QString text;
    text += tr("時刻 t      : %1\n").arg(m_sim.time(), 10, 'f', 3);
    text += tr("天体数 N    : %1\n").arg(m_sim.bodyCount(), 10);
    text += tr("運動 K      : %1\n").arg(m_sim.kineticEnergy(), 10, 'f', 4);
    text += tr("位置 U      : %1\n").arg(m_sim.potentialEnergy(), 10, 'f', 4);
    text += tr("全 E        : %1\n").arg(e, 10, 'f', 4);
    text += tr("誤差 |ΔE/E0|: %1\n").arg(drift, 10, 'e', 2);
    text += tr("角運動量 L  : %1\n\n").arg(m_sim.angularMomentum(), 10, 'f', 4);

    // 天体が多いときに毎フレーム全件を整形すると重いので先頭だけ出す。
    constexpr int kMaxListed = 16;
    const auto &bodies = m_sim.bodies();
    const int listed = std::min<int>(bodies.size(), kMaxListed);
    for (int i = 0; i < listed; ++i) {
        const auto &b = bodies[i];
        text += tr("%1  m=%2\n").arg(b.name).arg(b.mass, 0, 'f', 2);
        text += tr("   r=(%1, %2)\n").arg(b.pos.x(), 8, 'f', 3).arg(b.pos.y(), 8, 'f', 3);
        text += tr("   v=(%1, %2)\n").arg(b.vel.x(), 8, 'f', 3).arg(b.vel.y(), 8, 'f', 3);
    }
    if (bodies.size() > listed)
        text += tr("… 他 %1 体\n").arg(bodies.size() - listed);

    m_readout->setText(text);
}
