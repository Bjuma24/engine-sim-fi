#ifndef ATG_ENGINE_SIM_INTAKE_NODE_H
#define ATG_ENGINE_SIM_INTAKE_NODE_H

#include "object_reference_node.h"

#include "engine_context.h"
#include "function_node.h"

#include "engine_sim.h"

#include <map>
#include <vector>

namespace es_script {

    class IntakeNode : public ObjectReferenceNode<IntakeNode> {
    public:
        IntakeNode() { /* void */ }
        virtual ~IntakeNode() { /* void */ }

        Intake *generate(EngineContext *context) {
            Intake *intake = context->getIntake(this);
            Intake::Parameters parameters = m_parameters;

            ForcedInduction::Parameters &fi = parameters.ForcedInductionParams;
            const int type = static_cast<int>(m_fiType + 0.5);
            fi.type = (type == 1)
                ? ForcedInduction::Type::Supercharger
                : (type == 2)
                    ? ForcedInduction::Type::Turbocharger
                    : ForcedInduction::Type::None;
            fi.maxBoost = m_fiMaxBoost;
            fi.fullBoostSpeed = m_fiFullBoostSpeed;
            fi.boostExponent = m_fiBoostExponent;
            fi.spoolTime = m_fiSpoolTime;
            fi.spoolDownTime = m_fiSpoolDownTime;
            fi.compressorEfficiency = m_fiCompressorEfficiency;
            fi.intercoolerEfficiency = m_fiIntercoolerEfficiency;
            fi.backPressureRatio = m_fiBackPressureRatio;
            fi.blowOffValve = m_fiBlowOffValve > 0.5;
            fi.whistleVolume = m_fiWhistleVolume;
            fi.blowOffVolume = m_fiBlowOffVolume;

            intake->initialize(parameters);

            return intake;
        }

    protected:
        virtual void registerInputs() {
            addInput("plenum_volume", &m_parameters.volume);
            addInput("plenum_cross_section_area", &m_parameters.CrossSectionArea);
            addInput("intake_flow_rate", &m_parameters.InputFlowK);
            addInput("idle_flow_rate", &m_parameters.IdleFlowK);
            addInput("runner_flow_rate", &m_parameters.RunnerFlowRate);
            addInput("molecular_afr", &m_parameters.MolecularAfr);
            addInput("idle_throttle_plate_position", &m_parameters.IdleThrottlePlatePosition);
            addInput("throttle_gamma", &m_throttleGammaUnused);
            addInput("runner_length", &m_parameters.RunnerLength);
            addInput("velocity_decay", &m_parameters.VelocityDecay);

            addInput("fi_type", &m_fiType);
            addInput("fi_max_boost", &m_fiMaxBoost);
            addInput("fi_full_boost_rpm", &m_fiFullBoostSpeed);
            addInput("fi_boost_exponent", &m_fiBoostExponent);
            addInput("fi_spool_time", &m_fiSpoolTime);
            addInput("fi_spool_down_time", &m_fiSpoolDownTime);
            addInput("fi_compressor_efficiency", &m_fiCompressorEfficiency);
            addInput("fi_intercooler_efficiency", &m_fiIntercoolerEfficiency);
            addInput("fi_back_pressure", &m_fiBackPressureRatio);
            addInput("fi_blow_off_valve", &m_fiBlowOffValve);
            addInput("fi_whistle_volume", &m_fiWhistleVolume);
            addInput("fi_blow_off_volume", &m_fiBlowOffVolume);

            ObjectReferenceNode<IntakeNode>::registerInputs();
        }

        virtual void _evaluate() {
            setOutput(this);

            // Read inputs
            readAllInputs();
        }

        double m_throttleGammaUnused = 0.0; // Deprecated; to be removed in a future release
        Intake::Parameters m_parameters;

        // Forced induction (0 = none, 1 = supercharger, 2 = turbocharger)
        double m_fiType = 0.0;
        double m_fiMaxBoost = 0.0;
        double m_fiFullBoostSpeed = 0.0;
        double m_fiBoostExponent = 1.0;
        double m_fiSpoolTime = 0.5;
        double m_fiSpoolDownTime = 1.5;
        double m_fiCompressorEfficiency = 0.7;
        double m_fiIntercoolerEfficiency = 0.0;
        double m_fiBackPressureRatio = 0.4;
        double m_fiBlowOffValve = 1.0;
        double m_fiWhistleVolume = 1.0;
        double m_fiBlowOffVolume = 1.0;
    };

} /* namespace es_script */

#endif /* ATG_ENGINE_SIM_INTAKE_NODE_H */
