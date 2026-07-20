#pragma once

#include "simulation.h"

#include <QMainWindow>

class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QSlider;
class QSpinBox;
class QTimer;
class SimulationView;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

    // 起動オプションを反映する。
    void applyStartupOptions(std::optional<Simulation::Preset> preset,
                             std::optional<int> bodyCount,
                             std::optional<Simulation::Integrator> integrator);

private slots:
    void onTick();
    void togglePlay();
    void resetSimulation();
    void onPresetChanged(int index);

private:
    QWidget *buildControlPanel();
    void updateReadout();

    Simulation m_sim;
    SimulationView *m_view = nullptr;
    QTimer *m_timer = nullptr;

    QComboBox *m_presetBox = nullptr;
    QComboBox *m_integratorBox = nullptr;
    QSpinBox *m_countSpin = nullptr;
    QPushButton *m_playButton = nullptr;
    QSlider *m_speedSlider = nullptr;
    QSlider *m_trailSlider = nullptr;
    QCheckBox *m_trailCheck = nullptr;
    QCheckBox *m_velocityCheck = nullptr;
    QCheckBox *m_followCheck = nullptr;
    QLabel *m_readout = nullptr;

    bool m_running = true;
    bool m_editingPause = false; // マウス編集中は時間を止める
    int m_frameCounter = 0;
};
