#include "../include/forced_induction.h"

#include "../include/units.h"
#include "../include/constants.h"

#include <cmath>
#include <algorithm>

namespace {
    constexpr double AmbientPressure = units::pressure(1.0, units::atm);
    constexpr double AmbientTemperature = units::celcius(25.0);

    // (gamma - 1) / gamma for air
    constexpr double IsentropicExponent = 0.4 / 1.4;

    // Molar heat capacity of air at constant pressure [J / (mol K)]
    constexpr double Cp = 3.5 * constants::R;

    // Volumetric efficiency assumed when sizing the turbo
    constexpr double ReferenceVolumetricEfficiency = 0.85;

    inline double clamp(double x, double a, double b) {
        return (std::min)((std::max)(x, a), b);
    }

    // First-order approach of x towards target with time constant tau
    inline double approach(double x, double target, double dt, double tau) {
        if (tau <= 0) return target;
        return x + (target - x) * (1.0 - std::exp(-dt / tau));
    }
}

ForcedInduction::ForcedInduction() {
    m_shaftSpeed = 0.0;
    m_boost = 0.0;
    m_driveTorque = 0.0;
    m_load = 0.0;
    m_crankSpeed = 0.0;
    m_venting = false;
    m_blowOffEvent = 0.0;
    m_drive = 0.0;
}

ForcedInduction::~ForcedInduction() {
    /* void */
}

void ForcedInduction::initialize(const Parameters &params) {
    m_params = params;

    m_params.maxBoost = (std::max)(0.0, m_params.maxBoost);
    m_params.fullBoostSpeed = (std::max)(units::rpm(500.0), m_params.fullBoostSpeed);
    m_params.boostExponent = clamp(m_params.boostExponent, 0.1, 4.0);
    m_params.compressorEfficiency = clamp(m_params.compressorEfficiency, 0.3, 1.0);
    m_params.intercoolerEfficiency = clamp(m_params.intercoolerEfficiency, 0.0, 1.0);
    m_params.spoolTime = (std::max)(0.01, m_params.spoolTime);
    m_params.spoolDownTime = (std::max)(0.01, m_params.spoolDownTime);
    m_params.backPressureRatio = clamp(m_params.backPressureRatio, 0.0, 2.0);

    if (m_params.maxBoost <= 0.0) {
        m_params.type = Type::None;
    }

    m_shaftSpeed = 0.0;
    m_boost = 0.0;
    m_driveTorque = 0.0;
    m_venting = false;
    m_blowOffEvent = 0.0;
}

double ForcedInduction::pressureRatio(double boost) const {
    return (AmbientPressure + (std::max)(0.0, boost)) / AmbientPressure;
}

void ForcedInduction::update(
    double dt,
    double crankSpeed,
    double throttle,
    double exhaustFlowRate,
    double intakeFlowRate)
{
    if (!isEnabled() || dt <= 0) return;

    crankSpeed = std::abs(crankSpeed);
    m_crankSpeed = crankSpeed;
    m_load = clamp(1.0 - throttle, 0.0, 1.0);

    // Throttle (almost) closed -> blow-off / bypass valve opens
    const bool throttleClosed = throttle > 0.93;
    const bool venting = m_params.blowOffValve && throttleClosed;

    if (venting && !m_venting && m_boost > 0.15 * m_params.maxBoost) {
        m_blowOffEvent = clamp(m_boost / m_params.maxBoost, 0.0, 1.0);
    }
    m_venting = venting;

    if (m_params.type == Type::Supercharger) {
        const double speedRatio = crankSpeed / m_params.fullBoostSpeed;
        m_shaftSpeed = speedRatio;

        double targetBoost =
            m_params.maxBoost
            * (std::min)(1.0, std::pow(speedRatio, m_params.boostExponent));
        if (venting) targetBoost = 0.0;

        m_boost = approach(m_boost, targetBoost, dt, 0.05);

        // Power needed to compress the air flowing through the blower
        const double n_dot = (std::max)(0.0, intakeFlowRate);
        const double workPerMol =
            Cp * AmbientTemperature
            * (std::pow(pressureRatio(m_boost), IsentropicExponent) - 1.0)
            / m_params.compressorEfficiency;
        const double power = n_dot * workPerMol;

        // Small mechanical drag that grows with blower speed
        const double mechanicalDrag =
            units::torque(0.5, units::ft_lb) * (std::min)(2.0, speedRatio);

        const double torque =
            power / (std::max)(crankSpeed, units::rpm(500.0)) + mechanicalDrag;
        m_driveTorque = approach(m_driveTorque, torque, dt, 0.05);
    }
    else if (m_params.type == Type::Turbocharger) {
        // Exhaust flow (mol/s) the engine would produce at spool_rpm with
        // wide-open throttle if it breathed ambient air.
        const double referenceFlow =
            (AmbientPressure * m_params.displacement)
            / (constants::R * AmbientTemperature)
            * (m_params.fullBoostSpeed / (4 * constants::pi))
            * ReferenceVolumetricEfficiency;

        // Remove the effect of the charge density itself, otherwise boost
        // feeds back on itself and the turbo runs away at low rpm.
        const double chargeDensityRatio =
            pressureRatio(m_boost) * (AmbientTemperature / getOutletTemperature());

        const double drive = (referenceFlow > 0)
            ? (std::max)(0.0, exhaustFlowRate) / (referenceFlow * chargeDensityRatio)
            : 0.0;

        m_drive = drive;

        // Shaft speed rises steeply with exhaust energy; the wastegate caps
        // it at the speed that produces max boost.
        double targetSpeed = std::pow((std::min)(drive, 1.0), 1.5);

        double tau = (targetSpeed > m_shaftSpeed)
            ? m_params.spoolTime
            : m_params.spoolDownTime;

        // Without a blow-off valve the compressor surges and slows faster
        if (throttleClosed && !m_params.blowOffValve) {
            tau *= 0.5;
        }

        m_shaftSpeed = approach(m_shaftSpeed, targetSpeed, dt, tau);

        double targetBoost = m_params.maxBoost * m_shaftSpeed * m_shaftSpeed;
        if (venting) targetBoost = 0.0;

        m_boost = approach(m_boost, targetBoost, dt, 0.03);
        m_driveTorque = 0.0;
    }
}

double ForcedInduction::getOutletPressure() const {
    return AmbientPressure + (isEnabled() ? m_boost : 0.0);
}

double ForcedInduction::getOutletTemperature() const {
    if (!isEnabled()) return AmbientTemperature;

    const double T1 = AmbientTemperature;
    const double T2 =
        T1 * (1.0
            + (std::pow(pressureRatio(m_boost), IsentropicExponent) - 1.0)
            / m_params.compressorEfficiency);

    return T2 - m_params.intercoolerEfficiency * (T2 - T1);
}

double ForcedInduction::getBackPressure() const {
    if (m_params.type != Type::Turbocharger) return 0.0;

    return
        m_params.backPressureRatio
        * m_params.maxBoost
        * m_shaftSpeed * m_shaftSpeed;
}

double ForcedInduction::getWhistleFrequency() const {
    if (m_params.type == Type::Turbocharger) {
        return 1800.0 + 7000.0 * clamp(m_shaftSpeed, 0.0, 1.2);
    }
    else if (m_params.type == Type::Supercharger) {
        return clamp(250.0 + 3500.0 * m_shaftSpeed, 150.0, 9000.0);
    }

    return 0.0;
}

double ForcedInduction::getWhistleAmplitude() const {
    if (m_params.type == Type::Turbocharger) {
        const double s = clamp(m_shaftSpeed, 0.0, 1.2);
        return s * s * (0.35 + 0.65 * m_load);
    }
    else if (m_params.type == Type::Supercharger) {
        const double boostFraction = (m_params.maxBoost > 0)
            ? clamp(m_boost / m_params.maxBoost, 0.0, 1.0)
            : 0.0;
        return clamp(m_shaftSpeed, 0.0, 1.0) * (0.25 + 0.75 * boostFraction);
    }

    return 0.0;
}

double ForcedInduction::consumeBlowOffEvent() {
    const double e = m_blowOffEvent;
    m_blowOffEvent = 0.0;
    return e;
}
