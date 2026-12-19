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

## Liquids

Code: `engine/physics/{Liquid.h,Liquid.cpp,LiquidTables.inc}`, `MediumType::Liquid` in `Medium.{h,cpp}`, wall model in
`engine/materials/src/Resolve.cpp` (`elasticProperties`) and `SurfaceMaterial::HalfSpace` (`ShoeboxRoom.h`).
Tests: `tests/test_liquids.cpp`; plugin checks in `SpaceReverbQualityTest` (section "Ciecze").

### Liquids and their data

| Group | Liquid (id) | c, rho, mu, kappa, cp, gamma | Absorption | Label |
| --- | --- | --- | --- | --- |
| water | `water`, `heavy_water` | CoolProp 8.1 tables along the saturation line (IAPWS-95 / Herrig 2018 for D2O), first-order correction above the vapour pressure (d rho/dp, dc/dp) | Francois & Garrison (1982) pure-water term; D2O scaled with the viscosity ratio | standard (thermo), estimated (absorption) |
| water | `sea_water` | UNESCO 1983: Chen & Millero sound speed, EOS-80 one-atmosphere density, freezing point (Millero 1978) | Francois & Garrison: boric acid + MgSO4 relaxations (salinity, pH 8) + pure water | standard / estimated |
| liquefied gases | `liquid_nitrogen`, `liquid_oxygen`, `liquid_argon`, `liquid_helium`, `liquid_hydrogen`, `lng_methane`, `lpg_propane`, `liquid_carbon_dioxide`, `liquid_ammonia` | CoolProp 8.1 reference equations of state (tables, same correction) | classical: shear viscosity + heat conduction + bulk viscosity taken equal to shear viscosity (estimate) | standard / estimated |
| acids | `sulfuric_acid_85` | c = 1470 m/s, rho = 1800 kg/m^3, mu ~ 25 mPa s (Hopkins et al., PRL 95, 254301, 2005), constant | classical with these values (estimate) | estimated |
| acids | `acetic_acid` | c = 1173 m/s at 19.6 C (Engineering ToolBox table), rho = 1049, mu = 1.22 mPa s (CRC values), constant | classical (estimate) | estimated |

Tables: `tools/reference/liquid_tables.py` (32 temperatures from 0.5 K above the triple point, He from 2.25 K above
the lambda point, to the temperature where the vapour pressure is 1 MPa or 0.97 Tc). Interpolation + the pressure
correction reproduce CoolProp evaluated directly at (T, p) within 0.5 % (c) and 0.3 % (rho) (test).

Temperature outside the range is clamped (`liquid.temperature_clamped`, out-of-range label); a pressure below the
vapour pressure is raised to it, i.e. a closed vessel (`liquid.pressure_raised`). Humidity does not apply.

### Walls in a liquid

Air-measured absorption tables describe pores, panel vibration and roughness at air impedance; they say nothing about a
wall under a liquid (the equivalent-impedance re-referencing used for gases would give nonsense: a concrete wall with
alpha = 0.02 in air has an equivalent impedance far *below* water's rho c). For liquids each wall is an **elastic
half-space** with typical density and longitudinal/shear wave speeds of its material family (estimates;
`elasticProperties`). Reflection of a plane wave from a liquid-solid interface (Brekhovskikh & Godin, Acoustics of
Layered Media I, ch. 4):

    R = (Z_L cos^2 2t_s + Z_S sin^2 2t_s - Z) / (Z_L cos^2 2t_s + Z_S sin^2 2t_s + Z),  alpha(theta) = 1 - |R|^2

with Snell angles in the wall (complex beyond the critical angles). Energy carried into the wall as longitudinal and
shear waves is lost; beyond both critical angles the reflection is total. The band value `absorption` is the Paris
average; the image sources and the ray tracer use `alpha(theta)` per reflection. Porous / soft materials are taken as
liquid-filled and transparent: the concrete behind them reflects. Scattering is unchanged (roughness model with the
liquid's wavenumber).

**Free surface** (`MediumState::freeSurface`): the ceiling slot becomes the liquid-gas interface (air, 413 rayl, fluid
half-space): alpha ~ 1e-3, reflected pressure inverted (`SurfaceMaterial::reflectionSign = -1`, used by both image-source
methods), and the shoebox modes become quarter-wave modes in z (`RoomMode::zHalf`, cos((n+1/2) pi z / Lz)).

### IR length

With strongly angle-dependent walls the diffuse-field decay estimates (Eyring, axial bound) can be much too short:
energy at angles of total reflection decays only through scattering. `simulate` therefore traces again (up to twice)
when the histogram has not decayed by 60 dB, using the decay rate measured at its end (`tailDecayT60`). Before this,
such tails were cut silently at the first trace length (this also applied to some gas rooms).

### Liquid layer (partly filled room, audit 2026-12)

Code: `engine/acoustics/{include/space/acoustics/LiquidLayer.h, src/LiquidLayer.cpp}`, `SceneDesc::liquidLayer`
(scene JSON key `liquidLayer`: `enabled`, `depthM`, `liquid`, `temperatureC`, `salinityPsu`, `pH`), plugin parameter
`liquid_depth` ("Poziom cieczy", % of the room height; 100 % = the whole room is liquid, as before). Tests:
`tests/test_liquid_layer.cpp`. Rectangular rooms only (other shapes: the layer is ignored with a warning).

The liquid fills the room from the floor to depth h; the gas of the room is above it. The surface is a fluid-fluid
interface (Brekhovskikh & Godin, ch. 1; Kinsler et al., Fundamentals of Acoustics, ch. 6):

    sin t1 / c1 = sin t2 / c2,   R = (Z2 cos t1 - Z1 cos t2) / (Z2 cos t1 + Z1 cos t2),   T_energy = 1 - R^2

Air (413 rayl) / water (1.48 Mrayl): R ~ +0.9994 seen from the air (rigid floor, energy transmission 1.1e-3 =
-29.5 dB at normal incidence, zero beyond the critical angle asin(c_air/c_water) = 13.4 deg), R ~ -0.9994 seen from the
water (pressure release). The transmitted pressure is 2 Z2/(Z1+Z2) of the incident one: x2 air -> water, 5.6e-4
(-65 dB) water -> air.

Three cases, chosen by where the source and the listener are:

* **Both under the surface:** the liquid sub-room (height h) with the surface as an inverted-phase ceiling;
  equal to the full-liquid room with a free surface (test: T30 within 10 %).
* **Both above:** the gas sub-room above the surface, whose floor is the liquid (alpha ~ 0.001, scattering 0.05).
* **Across the surface:** early part = refracted image paths of the x/y wall images (ray parameter solved by
  bisection, travel time from Fermat's principle, ray-tube spreading G = sin t_s / (rho cos t_r d rho / d t_s), pressure
  scaled by T and Z_R / Z_S); late part = two-medium ray tracer: rays of the source's side spawn transmitted copies at
  the surface (probability 0.1, weight T / 0.1, copies do not spawn again), the listener's side is recorded,
  histogram intensities converted to p^2 with Z_R / Z_S; late synthesis uses the listener zone's volume and c. No wave
  (modal) model across the surface; CREATIVE values are not applied. Reciprocity is checked: p_AB / p_BA = rho_B / rho_A
  for equal source strength (test), and water -> air is 20 log(rho_air / rho_water) ~ -58 dB below air -> water.

Why the decay heard under the water from a source in the air is much shorter than the air hall itself: only air rays
within 13.4 deg of the vertical cross the surface. In a hall with smooth walls the long late tail is carried by rays
travelling nearly horizontally between the walls, and those never enter the water; the near-vertical rays that do
enter bounce between the water and the (usually absorbing) ceiling and die quickly. Measured on the "Hala basenowa"
presets (25 x 12 x 6 m, water 2 m): air T30 1 kHz 5.4 s, air -> water 2.3 s, under water 1.9 s.

Not modelled in the layer: surface waves, bubbles (Wood's equation, Minnaert resonance), the evanescent field near
the surface beyond the critical angle, transmission through the floor, side walls that differ between the gas and the
liquid zone (each zone resolves the same materials for its own medium).

### Known limits

* Half-space walls: thin walls (a steel tank with air outside) vibrate as plates at low frequencies; not modelled.
* Wall properties are typical values (+-20 % or more); shear-wave and longitudinal speeds of real concrete, brick and
  wood vary a lot.
* Mode damping uses the angle-averaged (Paris) wall absorption, the geometric part the angle-dependent one: in liquids
  the modal band can decay faster than the mid frequencies.
* Light liquids (He, H2) against stiff walls give almost no wall loss: tails up to the 15 s limit.
* Acids: constant properties (no temperature data used); temperature range limited to 15..30 / 17..30 C.
* Liquid helium II (superfluid, second sound), cavitation, bubbles, stratification are not modelled.
* Source level is not coupled to the medium (same pressure at 1 m as in air).
