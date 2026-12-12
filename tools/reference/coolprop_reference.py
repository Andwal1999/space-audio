"""Generate the reference table used by tests/test_gases.cpp.

Requires: pip install CoolProp==8.1.0
CoolProp implements the reference equations of state (Span-Wagner CO2, Span N2, Ortiz-Vega He, ...) and
the corresponding transport correlations. They are used here only as an independent check of the
engine's own (lighter) models; the engine does not depend on CoolProp.
"""
import CoolProp.CoolProp as CP

GASES = ["Helium", "Hydrogen", "Nitrogen", "Oxygen", "CarbonDioxide", "Argon", "Neon", "Krypton", "Xenon"]
STATES = [(253.15, 101325), (293.15, 101325), (323.15, 101325), (293.15, 200000), (293.15, 10000)]


def prop(key, T, p, g):
    try:
        return CP.PropsSI(key, "T", T, "P", p, g)
    except ValueError:
        return -1  # property model not available for this fluid


for g in GASES:
    for T, p in STATES:
        print(f"    {{Gas::{g}, {T}, {p:.0f}, {prop('A', T, p, g):.4f}, {prop('D', T, p, g):.6g}, "
              f"{prop('V', T, p, g):.5g}, {prop('L', T, p, g):.5g}}},")

for name, fluids, x in [("HeN2", "Helium&Nitrogen", [0.5, 0.5]),
                        ("CO2N2", "CarbonDioxide&Nitrogen", [0.3, 0.7]),
                        ("ArHe", "Argon&Helium", [0.8, 0.2])]:
    st = CP.AbstractState("HEOS", fluids)
    st.set_mole_fractions(x)
    st.update(CP.PT_INPUTS, 101325, 293.15)
    print(name, st.speed_sound(), st.rhomass())
