# Medium model (stage 4): gases, mixtures, humidity

Code: `engine/physics/{Gas,Medium}.{h,cpp}`. Tests: `tests/test_gases.cpp` (reference values from
CoolProp 8.1.0, script `tools/reference/coolprop_reference.py`, plus literature values cited in the tests).

## What the user sets

* **Medium**: Air, Vacuum, or any of helium, hydrogen, nitrogen, oxygen, carbon dioxide, argon, neon,
  krypton, xenon; or a mixture (`MediumType::Mixture`, any number of components, mole fractions; `Air` can
  be a component and is expanded to N2/O2/Ar/CO2).
* **Temperature, pressure.**
* **Relative humidity**: water vapour is added to *every* gas (x_w = RH * p_sat(T) / p, ISO 9613-1 Annex B
  saturation pressure). 0 % = perfectly dry gas. Water matters a lot for CO2 and O2 (see relaxation).

## What the engine computes

| Quantity | Model | Accuracy vs. reference (tests) | Label |
| --- | --- | --- | --- |
| c, rho, Z | ideal-gas heat capacities (exact 5/2 R for noble gases, NASA polynomials) + second virial coefficient (Tsonopoulos; Prausnitz combining rules; quantum-corrected constants for He, H2, Ne); acoustic virial for c | <= 0.1 % (c), <= 0.2 % (rho), 253..323 K, 10..200 kPa, pure gases and mixtures | analytic |
| viscosity | Chapman-Enskog, Lennard-Jones (Bird-Stewart-Lightfoot), Neufeld collision integral; Wilke mixing | <= 3 % | estimated |
| thermal conductivity | exact Chapman-Enskog for monatomic, Chung et al. 1984 for molecules; Mason-Saxena mixing | <= 5 % | estimated |
| classical absorption | Stokes-Kirchhoff: omega^2/(2 rho c^3) (4/3 mu + (gamma-1) kappa/c_p) | follows transport | estimated |
| rotational relaxation | tau = Z_rot * pi mu / (4 p) (Parker), Z_rot at 298 K: N2, H2 fitted to measured bulk viscosity (0.73 mu, ~30 mu; Cramer 2012), O2, CO2, H2O from GRI-Mech 3.0; strength from heat capacities | bulk viscosity within 10-15 % of measurements | estimated |
| O2, N2 vibrational relaxation | relaxation frequencies of ISO 9613-1 (eq. 3-4, functions of water content), strength from Einstein heat capacity with the ISO characteristic temperatures | reproduces ISO 9613-1 air within 15 % (125 Hz..8 kHz) | estimated |
| CO2 vibrational relaxation | single relaxation of all CO2 vibrations through the bending mode; 30 kHz at 20 C/1 atm dry (Shields; Bass & Bauer), 1 % water -> ~2 MHz; temperature dependence and other partners from Millikan-White relative to self-relaxation; strength from c_p(T) | CO2 bulk viscosity within 15 % of 5845e-5 Pa s (Cramer 2012) | estimated |

Absorption of a relaxation process (amplitude, Np/m):
`alpha = eps * pi / c * f^2 * f_r / (f_r^2 + f^2)`, with `eps = gamma_inf / gamma_0 - 1` computed by removing
the relaxing heat capacity. For air this reproduces the ISO 9613-1 relaxation terms analytically (the ISO
constants 0.01275 and 0.1068 are this expression evaluated for air).

**Air** (alone) keeps ISO 9613-1 for absorption (label "standard" inside its range). Everything else uses
the physical model above.

## Validity and labels

* Thermodynamics labelled *analytic* for 200..450 K, p <= 1 MPa, |Z-1| < 5 %, partial pressures below half
  the saturation pressure (Lee-Kesler). Near condensation: *estimated* + note; above the saturation pressure
  (e.g. CO2 at -60 C, 600 kPa): *out-of-range* + note "condensation".
* Below 1 kPa a note warns that wall boundary-layer losses are not modelled.
* Each note has a stable key (`MediumProperties::noteKeys`) for translated UIs; the plugin maps them to
  Polish (`mediumNotePl`).

## Known limits (honest list)

* Absorption is evaluated at octave-band centres; inside one octave the attenuation of a strongly
  absorbing gas (dry CO2: alpha ~ f^2) varies by 4x. A finer frequency grid in the late synthesis is a
  planned improvement.
* Dispersion (frequency-dependent c near a relaxation frequency, ~2-3 % in dry CO2 at 16 kHz) is ignored:
  one equilibrium c is used for all reflection times.
* CO2 relaxation with partners other than CO2 and water, and O2/N2 relaxation with non-air partners, are
  estimates (Millikan-White / air-like efficiency).
* Wall absorption coefficients are still those measured in air; how a material's absorption changes with
  the gas impedance belongs to the materials model (stage 3) and uses `characteristicImpedance`.
* The sound source is a given pressure at 1 m: a loudspeaker would radiate less into a light gas
  (radiated pressure ~ rho); that coupling is not applied.
* Inhomogeneous media (regions with different gases) are not modelled yet; `MediumProperties` per region
  is the planned extension point.
