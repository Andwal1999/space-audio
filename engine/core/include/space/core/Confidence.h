#pragma once
#include <string_view>

namespace space {

/**
 * Every physical quantity the engine reports carries one of these labels.
 * The UI must show it. See docs/adr/0003-confidence-labels.md.
 */
enum class Confidence {
    Analytic,     ///< closed-form solution of the stated model (e.g. shoebox mode frequencies)
    Standard,     ///< computed with a published standard (e.g. ISO 9613-1 air absorption)
    Computed,     ///< numerical / stochastic simulation result (e.g. ray tracing, RT60 from simulated IR)
    Estimated,    ///< approximate model or literature data with known limits
    OutOfRange    ///< inputs outside the model's validity range; value must not be trusted
};

constexpr std::string_view toString(Confidence c) {
    switch (c) {
        case Confidence::Analytic:   return "analytic";
        case Confidence::Standard:   return "standard";
        case Confidence::Computed:   return "computed";
        case Confidence::Estimated:  return "estimated";
        case Confidence::OutOfRange: return "out-of-range";
    }
    return "unknown";
}

} // namespace space
