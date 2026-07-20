#include "i18n.h"
#include "mainwindow.h"
#include "simulation.h"
#include "simulationview.h"

#include <QMouseEvent>
#include <QSignalSpy>
#include <QTest>
#include <cmath>

namespace {

double norm(const QPointF &v)
{
    return std::hypot(v.x(), v.y());
}

double energyDrift(const Simulation &sim)
{
    const double e0 = sim.referenceEnergy();
    return std::abs((sim.totalEnergy() - e0) / e0);
}

void sendMouse(QWidget *w, QEvent::Type type, const QPointF &pos, Qt::MouseButton button,
               Qt::MouseButtons buttons, Qt::KeyboardModifiers mods = Qt::NoModifier)
{
    QMouseEvent event(type, pos, w->mapToGlobal(pos), button, buttons, mods);
    QCoreApplication::sendEvent(w, &event);
}

} // namespace

class TestSimulation : public QObject
{
    Q_OBJECT

private slots:
    void energyIsConserved_data();
    void energyIsConserved();
    void figureEightIsPeriodic();
    void centerOfMassStaysAtOrigin();
    void ringPresetHonoursBodyCount();
    void addAndRemoveBodies();
    void presetKeysRoundTrip();
    void mouseAddsBodyWithVelocity();
    void mouseMovesBody();
    void mouseRemovesBodyWithRightClick();
    void translationsAreAvailable();
    void languageSwitchRetranslatesUi();
    void cleanup();
};

// 各テストの後で言語をソース言語に戻し、テスト間で影響しないようにする。
void TestSimulation::cleanup()
{
    i18n::install(QStringLiteral("en"));
}

void TestSimulation::energyIsConserved_data()
{
    QTest::addColumn<int>("integrator");
    QTest::addColumn<int>("preset");
    QTest::addColumn<double>("tolerance");

    const int figure8 = int(Simulation::Preset::Figure8);
    const int pythagorean = int(Simulation::Preset::Pythagorean);

    QTest::newRow("rk4/figure8") << int(Simulation::Integrator::RK4) << figure8 << 1.0e-6;
    QTest::newRow("verlet/figure8") << int(Simulation::Integrator::VelocityVerlet) << figure8 << 1.0e-4;
    QTest::newRow("yoshida4/figure8") << int(Simulation::Integrator::Yoshida4) << figure8 << 1.0e-6;
    // 近接遭遇があるぶん許容を緩める。
    QTest::newRow("rk4/pythagorean") << int(Simulation::Integrator::RK4) << pythagorean << 1.0e-3;
    QTest::newRow("verlet/pythagorean") << int(Simulation::Integrator::VelocityVerlet) << pythagorean << 1.0e-2;
    QTest::newRow("yoshida4/pythagorean") << int(Simulation::Integrator::Yoshida4) << pythagorean << 1.0e-3;
}

void TestSimulation::energyIsConserved()
{
    QFETCH(int, integrator);
    QFETCH(int, preset);
    QFETCH(double, tolerance);

    Simulation sim;
    sim.setIntegrator(static_cast<Simulation::Integrator>(integrator));
    sim.setPreset(static_cast<Simulation::Preset>(preset));

    for (int i = 0; i < 600; ++i)
        sim.advance(0.02);

    QVERIFY2(sim.time() > 5.0, qPrintable(QStringLiteral("t = %1").arg(sim.time())));
    QVERIFY2(energyDrift(sim) < tolerance,
             qPrintable(QStringLiteral("|dE/E0| = %1").arg(energyDrift(sim))));
}

void TestSimulation::figureEightIsPeriodic()
{
    // 8 の字解の周期。1 周すると初期配置に戻る。
    constexpr double period = 6.32591398;

    Simulation sim;
    sim.setIntegrator(Simulation::Integrator::Yoshida4);
    sim.setPreset(Simulation::Preset::Figure8);

    QVector<QPointF> start;
    for (const auto &b : sim.bodies())
        start.append(b.pos);

    double elapsed = 0.0;
    while (elapsed < period) {
        const double step = std::min(0.001, period - elapsed);
        sim.advance(step);
        elapsed += step;
    }

    for (int i = 0; i < start.size(); ++i)
        QVERIFY2(norm(sim.bodies()[i].pos - start[i]) < 1.0e-3,
                 qPrintable(QStringLiteral("body %1 drifted by %2")
                                .arg(i)
                                .arg(norm(sim.bodies()[i].pos - start[i]))));
}

void TestSimulation::centerOfMassStaysAtOrigin()
{
    Simulation sim;
    sim.setPreset(Simulation::Preset::Pythagorean);
    for (int i = 0; i < 200; ++i)
        sim.advance(0.02);
    QVERIFY(norm(sim.centerOfMass()) < 1.0e-6);
}

void TestSimulation::ringPresetHonoursBodyCount()
{
    Simulation sim;
    sim.setRequestedBodyCount(25);
    sim.setPreset(Simulation::Preset::Ring);
    QCOMPARE(sim.bodyCount(), 25);

    // 体数が固定のプリセットは要求を無視する。
    sim.setPreset(Simulation::Preset::Figure8);
    QCOMPARE(sim.bodyCount(), 3);

    // 範囲外はクランプされる。
    sim.setRequestedBodyCount(1000);
    QCOMPARE(sim.requestedBodyCount(), 200);
}

void TestSimulation::addAndRemoveBodies()
{
    Simulation sim;
    sim.setPreset(Simulation::Preset::Figure8);
    QCOMPARE(sim.bodyCount(), 3);

    const int index = sim.addBody(QPointF(3.0, 0.0), QPointF(0.0, 0.5), 2.0);
    QCOMPARE(index, 3);
    QCOMPARE(sim.bodyCount(), 4);
    QCOMPARE(sim.bodies()[3].mass, 2.0);
    // 追加直後は基準エネルギーが取り直されている。
    QVERIFY(energyDrift(sim) < 1.0e-12);

    sim.removeBody(3);
    QCOMPARE(sim.bodyCount(), 3);

    // 範囲外は無視される。
    sim.removeBody(99);
    sim.removeBody(-1);
    QCOMPARE(sim.bodyCount(), 3);
}

void TestSimulation::presetKeysRoundTrip()
{
    for (const QString &key : Simulation::presetKeys()) {
        const auto preset = Simulation::presetFromKey(key);
        QVERIFY(preset.has_value());
        QCOMPARE(Simulation::presetKey(*preset), key);
    }
    QVERIFY(!Simulation::presetFromKey(QStringLiteral("nope")).has_value());

    for (const QString &key : Simulation::integratorKeys()) {
        const auto integrator = Simulation::integratorFromKey(key);
        QVERIFY(integrator.has_value());
        QCOMPARE(Simulation::integratorKey(*integrator), key);
    }
    QVERIFY(!Simulation::integratorFromKey(QStringLiteral("nope")).has_value());
}

void TestSimulation::mouseAddsBodyWithVelocity()
{
    Simulation sim;
    sim.setPreset(Simulation::Preset::Figure8);

    SimulationView view(&sim);
    view.resize(600, 600);
    view.setFollowCenterOfMass(false); // 画面座標を安定させる
    view.fitToContents();

    QSignalSpy editingSpy(&view, &SimulationView::editingChanged);

    // Ctrl + ドラッグ: 天体を置いて初速を与える。
    const QPointF press(80.0, 80.0);
    const QPointF release(140.0, 140.0);
    sendMouse(&view, QEvent::MouseButtonPress, press, Qt::LeftButton, Qt::LeftButton,
              Qt::ControlModifier);
    QCOMPARE(sim.bodyCount(), 4);

    sendMouse(&view, QEvent::MouseMove, release, Qt::NoButton, Qt::LeftButton, Qt::ControlModifier);
    sendMouse(&view, QEvent::MouseButtonRelease, release, Qt::LeftButton, Qt::NoButton);

    QVERIFY(norm(sim.bodies()[3].vel) > 0.0);
    // 編集の開始と終了が通知される。
    QCOMPARE(editingSpy.count(), 2);
    QCOMPARE(editingSpy.at(0).at(0).toBool(), true);
    QCOMPARE(editingSpy.at(1).at(0).toBool(), false);
    // 編集後は基準エネルギーが取り直されている。
    QVERIFY(energyDrift(sim) < 1.0e-12);
}

void TestSimulation::mouseMovesBody()
{
    Simulation sim;
    sim.setPreset(Simulation::Preset::Figure8);

    SimulationView view(&sim);
    view.resize(600, 600);
    view.setFollowCenterOfMass(false);
    view.fitToContents();

    // 既知の位置に天体を置き、それをつかんで動かす。
    const QPointF press(100.0, 100.0);
    sendMouse(&view, QEvent::MouseButtonPress, press, Qt::LeftButton, Qt::LeftButton,
              Qt::ControlModifier);
    sendMouse(&view, QEvent::MouseButtonRelease, press, Qt::LeftButton, Qt::NoButton);
    const QPointF placed = sim.bodies()[3].pos;

    // つかんで別の場所へ。
    sendMouse(&view, QEvent::MouseButtonPress, press, Qt::LeftButton, Qt::LeftButton);
    sendMouse(&view, QEvent::MouseMove, QPointF(300.0, 220.0), Qt::NoButton, Qt::LeftButton);
    sendMouse(&view, QEvent::MouseButtonRelease, QPointF(300.0, 220.0), Qt::LeftButton,
              Qt::NoButton);

    QCOMPARE(sim.bodyCount(), 4);
    QVERIFY2(norm(sim.bodies()[3].pos - placed) > 0.5,
             qPrintable(QStringLiteral("moved by %1").arg(norm(sim.bodies()[3].pos - placed))));
}

void TestSimulation::mouseRemovesBodyWithRightClick()
{
    Simulation sim;
    sim.setPreset(Simulation::Preset::Figure8);

    SimulationView view(&sim);
    view.resize(600, 600);
    view.setFollowCenterOfMass(false);
    view.fitToContents();

    const QPointF at(120.0, 420.0);
    sendMouse(&view, QEvent::MouseButtonPress, at, Qt::LeftButton, Qt::LeftButton,
              Qt::ControlModifier);
    sendMouse(&view, QEvent::MouseButtonRelease, at, Qt::LeftButton, Qt::NoButton);
    QCOMPARE(sim.bodyCount(), 4);

    sendMouse(&view, QEvent::MouseButtonPress, at, Qt::RightButton, Qt::RightButton);
    QCOMPARE(sim.bodyCount(), 3);

    // 何もないところで右クリックしても消えない。
    sendMouse(&view, QEvent::MouseButtonPress, QPointF(5.0, 5.0), Qt::RightButton,
              Qt::RightButton);
    QCOMPARE(sim.bodyCount(), 3);
}

void TestSimulation::translationsAreAvailable()
{
    QVERIFY(i18n::supportedLanguages().contains(QStringLiteral("en")));
    QVERIFY(i18n::supportedLanguages().contains(QStringLiteral("ja")));
    QCOMPARE(i18n::nativeName(QStringLiteral("ja")), QStringLiteral("日本語"));

    // システムのロケールが何であれ、対応している言語に落ちること。
    QVERIFY(i18n::supportedLanguages().contains(i18n::systemLanguage()));

    // 空文字はシステム追従。install() は実際に適用した言語を返す。
    QCOMPARE(i18n::install(QString::fromLatin1(i18n::kSystemLanguage)),
             i18n::systemLanguage());
    QCOMPARE(i18n::requestedLanguage(), QString::fromLatin1(i18n::kSystemLanguage));
    QCOMPARE(i18n::install(QStringLiteral("ja")), QStringLiteral("ja"));
    QCOMPARE(i18n::requestedLanguage(), QStringLiteral("ja"));
}

void TestSimulation::languageSwitchRetranslatesUi()
{
    i18n::install(QStringLiteral("en"));
    MainWindow window;
    const QString english = window.windowTitle();
    QCOMPARE(english, QStringLiteral("Three-Body Simulator"));

    // 翻訳を差し替えると LanguageChange が飛び、表示中の UI が訳し直される。
    i18n::install(QStringLiteral("ja"));
    QCoreApplication::sendPostedEvents(&window, QEvent::LanguageChange);
    QCOMPARE(window.windowTitle(), QStringLiteral("三体問題シミュレーション"));

    i18n::install(QStringLiteral("en"));
    QCoreApplication::sendPostedEvents(&window, QEvent::LanguageChange);
    QCOMPARE(window.windowTitle(), english);
}

QTEST_MAIN(TestSimulation)
#include "tst_simulation.moc"
