#pragma once

#include "simulation.h"

#include <QMainWindow>

class QCheckBox;
class QComboBox;
class QGroupBox;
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

protected:
    // 言語が切り替わったら表示文字列を作り直す。
    void changeEvent(QEvent *event) override;

private slots:
    void onTick();
    void togglePlay();
    void resetSimulation();
    void onPresetChanged(int index);

protected:
#ifdef Q_OS_WASM
    void resizeEvent(QResizeEvent *event) override;
#endif

private:
#ifdef Q_OS_WASM
    // 画面が狭いときはビューとパネルを縦に積む
    void applyResponsiveLayout();

    class QBoxLayout *m_mainLayout = nullptr;
    QWidget *m_panel = nullptr;
    class QScrollArea *m_panelScroll = nullptr;
#endif
    QWidget *buildControlPanel();
    void retranslateUi();
    void updateSpeedLabel();
    void updateTrailLabel();
    void updateReadout();

    Simulation m_sim;
    SimulationView *m_view = nullptr;
    QTimer *m_timer = nullptr;

    QComboBox *m_presetBox = nullptr;
    QComboBox *m_integratorBox = nullptr;
    QComboBox *m_languageBox = nullptr;
    QSpinBox *m_countSpin = nullptr;
    QPushButton *m_playButton = nullptr;
    QPushButton *m_resetButton = nullptr;
    QPushButton *m_fitButton = nullptr;
    QSlider *m_speedSlider = nullptr;
    QSlider *m_trailSlider = nullptr;
    QCheckBox *m_trailCheck = nullptr;
    QCheckBox *m_velocityCheck = nullptr;
    QCheckBox *m_followCheck = nullptr;
    QGroupBox *m_readoutBox = nullptr;
    QLabel *m_readout = nullptr;

    // 翻訳のたびに文字列を差し替えるラベル群
    QLabel *m_presetLabel = nullptr;
    QLabel *m_countLabel = nullptr;
    QLabel *m_integratorLabel = nullptr;
    QLabel *m_languageLabel = nullptr;
    QLabel *m_speedLabel = nullptr;
    QLabel *m_trailLabel = nullptr;
    QLabel *m_helpLabel = nullptr;

    bool m_running = true;
    bool m_editingPause = false; // マウス編集中は時間を止める
    int m_frameCounter = 0;
};
