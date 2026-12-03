// Headless dyno test (used by CI).
//
// Usage: engine-sim-dyno <script.mr> [rpm ...]
//
// Compiles an engine script, holds the engine at each rpm with the throttle
// wide open, and prints torque, power, manifold pressure and boost.
// Run it from a directory where ../es/ exists (e.g. the build directory).

#include "../include/engine.h"
#include "../include/simulator.h"
#include "../include/units.h"
#include "../include/constants.h"
#include "../include/impulse_response.h"
#include "../include/exhaust_system.h"
#include "../scripting/include/compiler.h"

#include "delta-studio/include/yds_windows_audio_wave_file.h"

#include <cstdio>
#include <cmath>
#include <fstream>
#include <filesystem>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

namespace {
    void printErrorLog() {
        std::ifstream log("error_log.log");
        std::string line;
        while (std::getline(log, line)) {
            std::cout << "    " << line << "\n";
        }
    }

    bool loadImpulseResponses(Simulator *simulator, Engine *engine) {
        for (int i = 0; i < engine->getExhaustSystemCount(); ++i) {
            ImpulseResponse *response = engine->getExhaustSystem(i)->getImpulseResponse();

            ysWindowsAudioWaveFile waveFile;
            if (waveFile.OpenFile(response->getFilename().c_str()) != ysAudioFile::Error::None) {
                std::cout << "  ! could not open impulse response: "
                    << response->getFilename() << "\n";
                return false;
            }

            waveFile.InitializeInternalBuffer(waveFile.GetSampleCount());
            waveFile.FillBuffer(0);
            waveFile.CloseFile();

            simulator->synthesizer().initializeImpulseResponse(
                reinterpret_cast<const int16_t *>(waveFile.GetBuffer()),
                waveFile.GetSampleCount(),
                response->getVolume(),
                i);

            waveFile.DestroyInternalBuffer();
        }

        return true;
    }

    // Runs the simulation for `seconds` of simulated time.
    // Calls `sample` once per frame.
    template <typename F>
    void run(Simulator *simulator, double seconds, F sample) {
        static int16_t audio[44100];
        double simulated = 0.0;
        int idleFrames = 0;

        while (simulated < seconds) {
            simulator->startFrame(1.0 / 60.0);
            const int steps = simulator->getFrameIterationCount();
            while (simulator->simulateStep()) {}
            simulator->endFrame();

            simulated += steps * simulator->getTimestep();
            if (steps > 0) {
                sample();
                idleFrames = 0;
            }
            else {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
                if (++idleFrames > 20000) {
                    std::cout << "  ! simulation stalled\n";
                    return;
                }
            }

            simulator->readAudioOutput(44100, audio);
        }
    }
}

int main(int argc, char **argv) {
    if (argc < 2) {
        std::cout << "usage: engine-sim-dyno <script.mr> [rpm ...]\n";
        return 2;
    }

    std::string script = argv[1];
    int firstRpmArg = 2;

    // --wrap <file>: load <file> through a generated wrapper that imports it
    // by absolute path, the same way the LOAD ENGINE button does.
    if (script == "--wrap" && argc >= 3) {
        const std::string absolute =
            std::filesystem::weakly_canonical(std::filesystem::absolute(argv[2])).generic_string();
        std::ofstream wrapper("../assets/_ci_wrapper.mr", std::ios::out | std::ios::trunc);
        wrapper
            << "import \"engine_sim.mr\"\n"
            << "import \"themes/default.mr\"\n"
            << "import \"" << absolute << "\"\n\n"
            << "use_default_theme()\n"
            << "main()\n";
        wrapper.close();
        std::cout << "  (wrapper imports " << absolute << ")\n";
        script = "../assets/_ci_wrapper.mr";
        firstRpmArg = 3;
    }

    std::vector<double> rpms;
    for (int i = firstRpmArg; i < argc; ++i) rpms.push_back(std::atof(argv[i]));
    if (rpms.empty()) rpms = { 2000, 3000, 4000, 5000, 6000 };

    std::cout << "=== " << script << "\n";

    es_script::Compiler compiler;
    compiler.initialize();
    if (!compiler.compile(script.c_str())) {
        std::cout << "  SCRIPT ERROR:\n";
        printErrorLog();
        compiler.destroy();
        return 1;
    }

    const es_script::Compiler::Output output = compiler.execute();
    compiler.destroy();

    Engine *engine = output.engine;
    if (engine == nullptr || output.vehicle == nullptr || output.transmission == nullptr) {
        std::cout << "  ! script did not set engine/vehicle/transmission\n";
        return 1;
    }

    std::cout << "  engine: " << engine->getName()
        << " | forced induction: " << (engine->hasForcedInduction() ? "yes" : "no")
        << " | max boost: " << engine->getMaxBoostPressure() / units::bar << " bar\n";

    Simulator *simulator = engine->createSimulator(output.vehicle, output.transmission);
    engine->calculateDisplacement();
    simulator->setSimulationFrequency(static_cast<int>(engine->getSimulationFrequency()));

    std::cout << "  displacement: " << engine->getDisplacement() * 1000.0 << " L\n";

    if (!loadImpulseResponses(simulator, engine)) return 1;
    simulator->startAudioRenderingThread();

    engine->getIgnitionModule()->m_enabled = true;
    engine->setSpeedControl(1.0);

    // Crank the engine with the starter first so that it spins in the
    // normal direction (the dyno keeps whatever direction the crank has).
    engine->setSpeedControl(0.2);
    simulator->m_starterMotor.m_enabled = true;
    run(simulator, 1.5, [] {});
    simulator->m_starterMotor.m_enabled = false;
    std::printf("  after starting: %.0f rpm (%s)\n",
        engine->getRpm(), engine->isSpinningCw() ? "normal direction" : "REVERSED");

    engine->setSpeedControl(1.0);
    simulator->m_dyno.m_enabled = true;
    simulator->m_dyno.m_hold = true;

    std::printf("  %7s %10s %10s %10s %10s %10s %10s %10s\n",
        "rpm", "torque Nm", "power hp", "MAP bar", "boost bar", "actual rpm", "air mol/s", "fi drive");

    bool ok = true;
    for (double rpm : rpms) {
        simulator->m_dyno.m_rotationSpeed = units::rpm(rpm);

        // Settle (turbo spool, plenum filling)
        run(simulator, 3.0, [] {});

        double torque = 0, boost = 0, map = 0, speed = 0, air = 0, drive = 0;
        int n = 0;
        run(simulator, 1.0, [&] {
            torque += simulator->getFilteredDynoTorque();
            boost += engine->getBoostPressure();
            map += engine->getManifoldPressure();
            speed += engine->getRpm();
            air += engine->getIntakeFlowRate();
            drive += engine->getIntake(0)->getForcedInduction()->getDrive();
            ++n;
        });

        if (n == 0) { ok = false; break; }
        torque /= n; boost /= n; map /= n; speed /= n; air /= n; drive /= n;

        const double power = torque * units::rpm(rpm);
        std::printf("  %7.0f %10.1f %10.1f %10.2f %10.2f %10.0f %10.3f %10.2f\n",
            rpm,
            torque,
            power / 745.7,
            map / units::bar,
            boost / units::bar,
            speed,
            air,
            drive);

        if (!std::isfinite(torque) || !std::isfinite(map)) ok = false;
    }

    // Lift-off check: close throttle, boost should drop (blow-off / bypass)
    engine->setSpeedControl(0.0);
    double boostAfterLift = 0;
    run(simulator, 0.5, [&] { boostAfterLift = engine->getBoostPressure(); });
    std::printf("  boost 0.5 s after lifting: %.2f bar\n", boostAfterLift / units::bar);

    simulator->endAudioRenderingThread();
    simulator->destroy();

    std::cout << (ok ? "  RESULT: OK\n" : "  RESULT: FAILED (NaN or stall)\n");
    return ok ? 0 : 1;
}
