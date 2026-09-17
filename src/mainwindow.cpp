#include "mainwindow.h"

#include "i18n.h"
#include "simulationview.h"

#include <QCheckBox>
#include <QComboBox>
#include <QEvent>
#include <QGroupBox>
#include <QBoxLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QResizeEvent>
#include <QScrollArea>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include "appsettings.h"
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
    m_view = new SimulationView(&m_sim, this);
    connect(m_view, &SimulationView::simulationEdited, this, &MainWindow::updateReadout);
    connect(m_view, &SimulationView::editingChanged, this,
            [this](bool editing) { m_editingPause = editing; });

    auto *central = new QWidget(this);
    auto *layout = new QHBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_view, 1);
#ifdef Q_OS_WASM
    // ブラウザの表示領域は狭いことがあるので、パネルはスクロールできるようにし、
    // 幅が足りないときは applyResponsiveLayout() で縦積みに切り替える。
    m_panel = buildControlPanel();
    m_panelScroll = new QScrollArea(this);
    m_panelScroll->setWidget(m_panel);
    m_panelScroll->setWidgetResizable(true);
    m_panelScroll->setFrameShape(QFrame::NoFrame);
    m_panelScroll->viewport()->setAutoFillBackground(false);
    m_panelScroll->setStyleSheet(QStringLiteral("background: transparent;"));
    layout->addWidget(m_panelScroll, 0);
    m_mainLayout = layout;
#else
    layout->addWidget(buildControlPanel(), 0);
#endif
    setCentralWidget(central);

    m_timer = new QTimer(this);
    m_timer->setInterval(kFrameIntervalMs);
    connect(m_timer, &QTimer::timeout, this, &MainWindow::onTick);
    m_timer->start();

    auto *playShortcut = new QShortcut(QKeySequence(Qt::Key_Space), this);
    connect(playShortcut, &QShortcut::activated, this, &MainWindow::togglePlay);
    auto *resetShortcut = new QShortcut(QKeySequence(Qt::Key_R), this);
    connect(resetShortcut, &QShortcut::activated, this, &MainWindow::resetSimulation);

    retranslateUi();
    resize(1180, 780);
    QTimer::singleShot(0, this, [this] { m_view->fitToContents(); });
    updateReadout();
}

#ifdef Q_OS_WASM
// 幅が足りないときはビューを上、操作パネルを下に積み替える。
// 300px 固定のパネルを横に並べたままだと、スマホでは可視域からはみ出す。
void MainWindow::applyResponsiveLayout()
{
    if (!m_mainLayout || !m_panelScroll || !m_panel)
        return;

    const bool narrow = width() < 720;
    m_mainLayout->setDirection(narrow ? QBoxLayout::TopToBottom
                                      : QBoxLayout::LeftToRight);
    if (narrow) {
        m_panel->setFixedWidth(qMax(220, width() - 8));
        m_panelScroll->setMinimumWidth(0);
        m_panelScroll->setMaximumWidth(QWIDGETSIZE_MAX);
        m_panelScroll->setMaximumHeight(qRound(height() * 0.5));
        m_panelScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    } else {
        m_panel->setFixedWidth(300);
        m_panelScroll->setFixedWidth(316);       // スクロールバーの分
        m_panelScroll->setMaximumHeight(QWIDGETSIZE_MAX);
        m_panelScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    }
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    applyResponsiveLayout();
}
#endif

QWidget *MainWindow::buildControlPanel()
{
    auto *panel = new QWidget(this);
    panel->setFixedWidth(300);
    auto *v = new QVBoxLayout(panel);
    v->setContentsMargins(14, 14, 14, 14);
    v->setSpacing(10);

    // 表示文字列は retranslateUi() でまとめて設定する。ここでは並びと
    // 中身（データ）だけを決める。
    m_presetLabel = new QLabel(panel);
    m_presetBox = new QComboBox(panel);
    for (int i = 0; i < 6; ++i)
        m_presetBox->addItem(QString());
    m_presetBox->setItemData(0, int(Simulation::Preset::Figure8));
    m_presetBox->setItemData(1, int(Simulation::Preset::Lagrange));
    m_presetBox->setItemData(2, int(Simulation::Preset::Pythagorean));
    m_presetBox->setItemData(3, int(Simulation::Preset::Hierarchical));
    m_presetBox->setItemData(4, int(Simulation::Preset::Ring));
    m_presetBox->setItemData(5, int(Simulation::Preset::Random));
    connect(m_presetBox, &QComboBox::currentIndexChanged, this, &MainWindow::onPresetChanged);
    v->addWidget(m_presetLabel);
    v->addWidget(m_presetBox);

    auto *countRow = new QHBoxLayout;
    m_countLabel = new QLabel(panel);
    countRow->addWidget(m_countLabel);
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

    m_integratorLabel = new QLabel(panel);
    m_integratorBox = new QComboBox(panel);
    for (int i = 0; i < 3; ++i)
        m_integratorBox->addItem(QString());
    m_integratorBox->setItemData(0, int(Simulation::Integrator::Yoshida4));
    m_integratorBox->setItemData(1, int(Simulation::Integrator::VelocityVerlet));
    m_integratorBox->setItemData(2, int(Simulation::Integrator::RK4));
    connect(m_integratorBox, &QComboBox::currentIndexChanged, this, [this](int index) {
        m_sim.setIntegrator(
            static_cast<Simulation::Integrator>(m_integratorBox->itemData(index).toInt()));
    });
    v->addWidget(m_integratorLabel);
    v->addWidget(m_integratorBox);

    m_languageLabel = new QLabel(panel);
    m_languageBox = new QComboBox(panel);
    m_languageBox->addItem(QString(), QString::fromLatin1(i18n::kSystemLanguage));
    for (const QString &code : i18n::supportedLanguages())
        m_languageBox->addItem(i18n::nativeName(code), code);
    const int current = m_languageBox->findData(i18n::requestedLanguage());
    m_languageBox->setCurrentIndex(current >= 0 ? current : 0);
    connect(m_languageBox, &QComboBox::currentIndexChanged, this, [this](int index) {
        const QString code = m_languageBox->itemData(index).toString();
        i18n::install(code);
        // 言語は次回起動時も引き継ぐ。
        AppSettings().setValue(QStringLiteral("language"), code);
        // 翻訳の入れ替えで LanguageChange が飛び、retranslateUi() が呼ばれる。
    });
    v->addWidget(m_languageLabel);
    v->addWidget(m_languageBox);

    auto *buttons = new QHBoxLayout;
    m_playButton = new QPushButton(panel);
    connect(m_playButton, &QPushButton::clicked, this, &MainWindow::togglePlay);
    m_resetButton = new QPushButton(panel);
    connect(m_resetButton, &QPushButton::clicked, this, &MainWindow::resetSimulation);
    buttons->addWidget(m_playButton);
    buttons->addWidget(m_resetButton);
    v->addLayout(buttons);

    m_fitButton = new QPushButton(panel);
    connect(m_fitButton, &QPushButton::clicked, m_view, &SimulationView::fitToContents);
    v->addWidget(m_fitButton);

    m_speedLabel = new QLabel(panel);
    m_speedSlider = new QSlider(Qt::Horizontal, panel);
    m_speedSlider->setRange(-200, 200); // 対数スケール: 10^(x/100)
    m_speedSlider->setValue(0);
    connect(m_speedSlider, &QSlider::valueChanged, this, [this] { updateSpeedLabel(); });
    v->addWidget(m_speedLabel);
    v->addWidget(m_speedSlider);

    m_trailLabel = new QLabel(panel);
    m_trailSlider = new QSlider(Qt::Horizontal, panel);
    m_trailSlider->setRange(0, 5000);
    m_trailSlider->setValue(m_sim.trailLength());
    connect(m_trailSlider, &QSlider::valueChanged, this, [this](int value) {
        m_sim.setTrailLength(value);
        updateTrailLabel();
    });
    v->addWidget(m_trailLabel);
    v->addWidget(m_trailSlider);

    m_trailCheck = new QCheckBox(panel);
    m_trailCheck->setChecked(true);
    connect(m_trailCheck, &QCheckBox::toggled, m_view, &SimulationView::setShowTrails);
    v->addWidget(m_trailCheck);

    m_velocityCheck = new QCheckBox(panel);
    connect(m_velocityCheck, &QCheckBox::toggled, m_view, &SimulationView::setShowVelocities);
    v->addWidget(m_velocityCheck);

    m_followCheck = new QCheckBox(panel);
    m_followCheck->setChecked(true);
    connect(m_followCheck, &QCheckBox::toggled, m_view, &SimulationView::setFollowCenterOfMass);
    v->addWidget(m_followCheck);

    m_readoutBox = new QGroupBox(panel);
    auto *infoLayout = new QVBoxLayout(m_readoutBox);
    infoLayout->setContentsMargins(4, 4, 4, 4);
    m_readout = new QLabel;
    m_readout->setTextFormat(Qt::PlainText);
    m_readout->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    QFont mono(QStringLiteral("Consolas"));
    mono.setStyleHint(QFont::Monospace);
    mono.setPointSize(9);
    m_readout->setFont(mono);
    // 天体数が多いとリストが伸びるのでスクロールできるようにする。
    auto *scroll = new QScrollArea(m_readoutBox);
    scroll->setWidget(m_readout);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    infoLayout->addWidget(scroll);
    v->addWidget(m_readoutBox, 1);

    m_helpLabel = new QLabel(panel);
    m_helpLabel->setWordWrap(true);
    v->addWidget(m_helpLabel);

    return panel;
}

void MainWindow::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::LanguageChange)
        retranslateUi();
    QMainWindow::changeEvent(event);
}

void MainWindow::retranslateUi()
{
    setWindowTitle(tr("Three-Body Simulator"));

    m_presetLabel->setText(tr("Initial conditions"));
    m_presetBox->setItemText(0, tr("Figure eight (periodic)"));
    m_presetBox->setItemText(1, tr("Lagrange triangle"));
    m_presetBox->setItemText(2, tr("Pythagorean problem"));
    m_presetBox->setItemText(3, tr("Binary + third body"));
    m_presetBox->setItemText(4, tr("Central star + ring (N-body)"));
    m_presetBox->setItemText(5, tr("Random (N-body)"));

    m_countLabel->setText(tr("Bodies"));

    m_integratorLabel->setText(tr("Integrator"));
    m_integratorBox->setItemText(0, tr("Yoshida 4th order (symplectic)"));
    m_integratorBox->setItemText(1, tr("Velocity Verlet (symplectic)"));
    m_integratorBox->setItemText(2, tr("Runge-Kutta 4"));

    m_languageLabel->setText(tr("Language"));
    m_languageBox->setItemText(0, tr("System default"));

    m_playButton->setText(m_running ? tr("Pause") : tr("Play"));
    m_resetButton->setText(tr("Reset"));
    m_fitButton->setText(tr("Fit view to contents"));

    updateSpeedLabel();
    updateTrailLabel();

    m_trailCheck->setText(tr("Show trails"));
    m_velocityCheck->setText(tr("Show velocity vectors"));
    m_followCheck->setText(tr("Lock center of mass"));

    m_readoutBox->setTitle(tr("State"));
    m_helpLabel->setText(tr("View: wheel to zoom, drag the background to pan\n"
                            "      double-click the background to reset the view\n"
                            "Edit: drag a body to move it\n"
                            "      Shift + drag to set its velocity\n"
                            "      Ctrl + drag to add a body\n"
                            "      right-click to delete a body\n"
                            "Space = play/pause, R = reset"));

    updateReadout();
}

void MainWindow::updateSpeedLabel()
{
    const double speed = std::pow(10.0, m_speedSlider->value() / 100.0);
    m_speedLabel->setText(tr("Speed: %1×").arg(speed, 0, 'f', 2));
}

void MainWindow::updateTrailLabel()
{
    m_trailLabel->setText(tr("Trail length: %1").arg(m_trailSlider->value()));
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
    m_playButton->setText(m_running ? tr("Pause") : tr("Play"));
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

    // 等幅フォントで桁を揃えて表示する。訳文でも列がずれないよう、
    // ラベル部分の幅を合わせておくこと。
    QString text;
    text += tr("Time t       : %1\n").arg(m_sim.time(), 10, 'f', 3);
    text += tr("Bodies N     : %1\n").arg(m_sim.bodyCount(), 10);
    text += tr("Kinetic K    : %1\n").arg(m_sim.kineticEnergy(), 10, 'f', 4);
    text += tr("Potential U  : %1\n").arg(m_sim.potentialEnergy(), 10, 'f', 4);
    text += tr("Total E      : %1\n").arg(e, 10, 'f', 4);
    text += tr("Error |ΔE/E₀|: %1\n").arg(drift, 10, 'e', 2);
    text += tr("Angular L    : %1\n\n").arg(m_sim.angularMomentum(), 10, 'f', 4);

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
        text += tr("… and %1 more\n").arg(bodies.size() - listed);

    m_readout->setText(text);
}
