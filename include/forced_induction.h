#ifndef ATG_ENGINE_SIM_FORCED_INDUCTION_H
#define ATG_ENGINE_SIM_FORCED_INDUCTION_H

// Simple, stable 0D model of a supercharger or turbocharger.
//
// The model raises the pressure (and temperature) of the air that feeds the
// intake plenum. Everything downstream (throttle, plenum, runners, valves,
// combustion) is handled by the existing gas simulation, so more boost
// automatically means more air, more fuel and more torque.
//
// Supercharger: boost follows crank speed, with a parasitic drive torque.
// Turbocharger: boost follows exhaust flow, with spool lag, a wastegate,
//               exhaust back pressure and an optional blow-off valve.

class ForcedInduction {
    public:
        enum class Type {
            None = 0,
            Supercharger = 1,
            Turbocharger = 2
        };

        struct Parameters {
            Type type = Type::None;

            // Max boost above atmospheric pressure [Pa]
            double maxBoost = 0.0;

            // Supercharger: crank speed at which max boost is reached [rad/s]
            // Turbocharger: crank speed at which max boost is reached at
            //               wide-open throttle [rad/s]
            double fullBoostSpeed = 0.0;

            // Supercharger boost curve: 1 = positive displacement (roots/screw),
            // 2 = centrifugal
            double boostExponent = 1.0;

            // Turbocharger time constants [s]
            double spoolTime = 0.5;
            double spoolDownTime = 1.5;

            // Isentropic compressor efficiency [0, 1]
            double compressorEfficiency = 0.7;

            // Intercooler effectiveness [0, 1]
            double intercoolerEfficiency = 0.0;

            // Turbo only: exhaust back pressure as a fraction of boost
            double backPressureRatio = 0.4;

            // Blow-off valve (turbo) / bypass valve (supercharger)
            bool blowOffValve = true;

            // Audio
            double whistleVolume = 1.0;
            double blowOffVolume = 1.0;

            // Engine displacement [m^3], used to scale the turbo
            double displacement = 0.0;
        };

    public:
        ForcedInduction();
        ~ForcedInduction();

        void initialize(const Parameters &params);

        // Call once per simulation step.
        //   crankSpeed      - absolute crank speed [rad/s]
        //   throttle        - intake throttle value (1 = closed, 0 = wide open)
        //   exhaustFlowRate - exhaust leaving the engine [mol/s] (turbo)
        //   intakeFlowRate  - air entering the intake [mol/s] (supercharger drag)
        void update(
            double dt,
            double crankSpeed,
            double throttle,
            double exhaustFlowRate,
            double intakeFlowRate);

        bool isEnabled() const { return m_params.type != Type::None; }
        void setDisplacement(double displacement) { m_params.displacement = displacement; }
        Type getType() const { return m_params.type; }

        // Absolute pressure / temperature of the air delivered to the throttle
        double getOutletPressure() const;
        double getOutletTemperature() const;

        // Current boost above atmospheric pressure [Pa]
        double getBoost() const { return m_boost; }
        double getMaxBoost() const { return m_params.maxBoost; }

        // Exhaust back pressure above atmospheric [Pa] (turbo only)
        double getBackPressure() const;

        // Torque needed to drive a supercharger [N m] (always >= 0)
        double getDriveTorque() const { return m_driveTorque; }

        // Turbo drive (exhaust flow relative to the spool point), for diagnostics
        double getDrive() const { return m_drive; }

        // Normalized shaft speed [0, ~1.1]
        double getShaftSpeed() const { return m_shaftSpeed; }

        // Audio helpers
        double getWhistleFrequency() const;
        double getWhistleAmplitude() const;
        double getWhistleVolume() const { return m_params.whistleVolume; }

        // Returns > 0 exactly once when the blow-off valve opens (strength 0-1)
        double consumeBlowOffEvent();
        double getBlowOffVolume() const { return m_params.blowOffVolume; }

    protected:
        double pressureRatio(double boost) const;

        Parameters m_params;

        double m_shaftSpeed;
        double m_boost;
        double m_driveTorque;
        double m_load;
        double m_crankSpeed;
        bool m_venting;
        double m_blowOffEvent;
        double m_drive;
};

#endif /* ATG_ENGINE_SIM_FORCED_INDUCTION_H */
