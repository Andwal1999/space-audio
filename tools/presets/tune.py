#!/usr/bin/env python3
"""Design helper for the instrument presets: chooses materials, size and creative values so that the
decay times measured in the engine hit the targets of every preset.

Method: an Eyring model (material absorption from data/materials/builtin.json, ISO 9613-1 air
absorption, the creative transforms of engine/acoustics/src/Creative.cpp) predicts T30 per band. The
model is calibrated per preset and band with the T30 measured in the engine (tools/presets/analyse.py),
so only the *change* comes from the model; every result is measured again in the engine afterwards.

  python3 -I tools/presets/tune.py METRICS.json [NAME...]   suggestions for the given presets
"""
import json
import math
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
BANDS = [63, 125, 250, 500, 1000, 2000, 4000, 8000]
MATS = {}
for m in json.load(open(ROOT / "data/materials/builtin.json"))["materials"]:
    a = m["absorption"]
    if "values" in a:
        v = list(a["values"]) + [a["values"][-1]] * (7 - len(a["values"]))
        MATS[m["id"]] = [v[0]] + v[:7]  # 63 Hz = 125 Hz value


def air_m(fc, temp=20.0, rh=50.0, kpa=101.325):
    """ISO 9613-1 intensity attenuation coefficient m [1/m]."""
    T, T0, pr = temp + 273.15, 293.15, kpa / 101.325
    C = -6.8346 * (273.16 / T) ** 1.261 + 4.6151
    h = rh * 10 ** C / pr
    frO = pr * (24 + 4.04e4 * h * (0.02 + h) / (0.391 + h))
    frN = pr * (T / T0) ** -0.5 * (9 + 280 * h * math.exp(-4.170 * ((T / T0) ** (-1 / 3) - 1)))
    f = fc
    a = 8.686 * f * f * (1.84e-11 / pr * (T / T0) ** 0.5 + (T / T0) ** -2.5 * (
        0.01275 * math.exp(-2239.1 / T) / (frO + f * f / frO) + 0.1068 * math.exp(-3352.0 / T) / (frN + f * f / frN)))
    return a / 4.343  # dB/m -> 1/m (intensity)


def predict(v):
    s = v.get("creative_room_scale", 1.0) if v["mode"] == "creative" else 1.0
    L, W, H = v["room_length"] * s, v["room_width"] * s, v["room_height"] * s
    if v["room_shape"] == "cube":
        W = H = L
    walls = v["walls_material"]
    own = lambda k: walls if v[k] == "same" else v[k]
    surf = [(W * H, own("wall_front_material")), (W * H, own("wall_back_material")),
            (L * H, own("wall_left_material")), (L * H, own("wall_right_material")),
            (L * W, v["floor_material"]), (L * W, v["ceiling_material"])]
    S, V = 2 * (L * W + L * H + W * H), L * W * H
    creative = v["mode"] == "creative"
    k = v.get("creative_decay_stretch", 1.0) if creative else 1.0
    out = []
    for b, fc in enumerate(BANDS):
        scale = 1.0
        if creative:
            scale = v["creative_wall_absorption"] * 4 ** (v["creative_absorption_tilt"] * (b - 4) / 4)
        A = 0.0
        for area, mat in surf:
            a = MATS.get(mat, [0.3] * 8)[b]
            a = min(0.999, a * scale)
            a = 1 - (1 - a) ** (1 / k)
            A += area * a
        abar = A / S
        m = air_m(fc, v["temperature"], v["humidity"], v["pressure"]) * (v.get("creative_medium_absorption", 1.0) if creative else 1.0) / k
        out.append(0.161 * V / (-S * math.log(1 - abar) + 4 * m * V))
    return out


def summary(t):
    mid = 0.5 * (t[3] + t[4])
    return mid, t[1] / mid, t[6] / mid


if __name__ == "__main__":
    metrics = json.load(open(sys.argv[1]))
    lib = {p["name"]: p for p in json.load(open(ROOT / "data/presets/instrumenty.json"))["presets"]}
    for key, r in metrics.items():
        name = key.split("_", 1)[1].replace("_", " ")
        if name not in lib:
            continue
        pred = predict(lib[name]["values"])
        meas = [r["t30"][str(b)] if isinstance(next(iter(r["t30"])), str) else r["t30"][b] for b in BANDS]
        print(name, " ".join(f"{m / p:4.2f}" if m else "-" for m, p in zip(meas, pred)))


# ------------------------------------------------------------------------------------------------
# Material search (design time). Candidate sets per kind of room keep the preset's character.
KINDS = {
    "studio": dict(
        walls=["gypsum_board", "wood_lining_12mm", "plaster_lime", "brick_rendered", "wood_16mm"],
        override=["same", "acoustic_panel", "acoustic_diffuser_qrd", "curtain_velvet", "curtain_cotton", "fabric_felt",
                  "foam_melamine_wedge", "acoustic_mineral_wool", "glass_double", "wood_lining_12mm"],
        floor=["wood_16mm", "wood_stage_floor", "carpet_thin", "carpet_tufted", "carpet_cotton"],
        ceiling=["plaster_lime", "gypsum_ceiling", "gypsum_perforated", "acoustic_ceiling_tile", "metal_panel_ceiling",
                 "plaster_acoustic", "wood_lining_12mm", "acoustic_mineral_wool"]),
    "treated": dict(  # short, controlled rooms (tight bass and kick, intimate vocals)
        walls=["acoustic_panel", "acoustic_mineral_wool", "foam_melamine_wedge", "plaster_acoustic", "curtain_cotton",
               "wood_lining_12mm", "gypsum_board"],
        override=["same", "wood_lining_12mm", "gypsum_board", "acoustic_diffuser_qrd", "glass_double", "brick_rendered"],
        floor=["wood_16mm", "carpet_tufted", "carpet_cotton", "carpet_thin"],
        ceiling=["metal_panel_ceiling", "gypsum_perforated", "acoustic_ceiling_tile", "acoustic_mineral_wool", "plaster_acoustic"]),
    "live": dict(
        walls=["brick_rendered", "brick_deep_joints", "plaster_lime", "wood_lining_12mm", "wood_16mm", "concrete_rough", "gypsum_board"],
        override=["same", "glass_double", "wood_lining_12mm", "acoustic_diffuser_qrd", "acoustic_panel", "curtain_velvet", "gypsum_board"],
        floor=["wood_16mm", "wood_stage_floor", "ceramic_tiles", "concrete_smooth", "carpet_thin"],
        ceiling=["plaster_lime", "gypsum_ceiling", "wood_lining_12mm", "plaster_acoustic", "acoustic_ceiling_tile",
                 "gypsum_perforated", "metal_panel_ceiling"]),
    "hall": dict(
        walls=["wood_lining_12mm", "wood_16mm", "plaster_lime", "gypsum_board", "brick_rendered", "stone_limestone"],
        override=["same", "seats_upholstered_empty", "audience_upholstered", "curtain_velvet", "acoustic_diffuser_qrd",
                  "wood_lining_12mm", "plaster_lime"],
        floor=["seats_upholstered_empty", "audience_upholstered", "wood_stage_floor", "wood_16mm", "carpet_thin"],
        ceiling=["plaster_lime", "wood_lining_12mm", "gypsum_ceiling", "gypsum_board", "stone_limestone"]),
    "stone": dict(
        walls=["stone_limestone", "plaster_lime", "brick_rendered", "concrete_rough", "brick_deep_joints"],
        override=["same", "wood_16mm", "wood_lining_12mm", "curtain_velvet", "seats_upholstered_empty", "glass_window"],
        floor=["stone_marble", "wood_16mm", "seats_upholstered_empty", "ceramic_tiles"],
        ceiling=["stone_limestone", "plaster_lime", "wood_lining_12mm"]),
    "plate": dict(  # small, hard, non-parallel rooms used for plate-like dense tails (CREATIVE)
        walls=["gypsum_board", "plaster_lime", "wood_16mm", "glass_window", "metal_smooth", "brick_rendered"],
        override=["same", "wood_lining_12mm", "gypsum_board", "acoustic_diffuser_qrd", "fabric_felt", "curtain_velvet"],
        floor=["ceramic_tiles", "wood_16mm", "stone_marble", "carpet_thin"],
        ceiling=["plaster_lime", "gypsum_ceiling", "gypsum_board", "metal_smooth", "wood_lining_12mm"]),
}
WALL_KEYS = ["wall_front_material", "wall_back_material", "wall_left_material"]


def score(t, tg, s=1.0):
    mid, br, hf = summary(t)
    hump = max(0.0, t[5] / mid - 1.12)  # 2 kHz longer than the middle: harsh, "metallic" tail
    return (4 * math.log(mid / tg["rt"]) ** 2 + 1.5 * math.log(br / tg["br"]) ** 2 + 1.5 * math.log(hf / tg["hf"]) ** 2
            + 0.5 * math.log(s) ** 2 + 2 * hump ** 2)


def search(v0, meas, tg, kind, scales=(0.8, 0.85, 0.9, 0.95, 1.0, 1.05, 1.1, 1.17, 1.25), top=8, min_height=2.5):
    pred0 = predict(v0)
    cal = [m / p if m else 1.0 for m, p in zip(meas, pred0)]
    K = KINDS[kind]
    best = []
    for walls in K["walls"]:
        for ow in WALL_KEYS:
            for over in K["override"]:
                if over == "same" and ow != WALL_KEYS[0]:
                    continue
                for floor in K["floor"]:
                    for ceil in K["ceiling"]:
                        v = dict(v0)
                        v.update({"walls_material": walls, "floor_material": floor, "ceiling_material": ceil,
                                  "wall_front_material": "same", "wall_back_material": "same",
                                  "wall_left_material": "same", "wall_right_material": "same"})
                        v[ow] = over
                        for s in scales:
                            if v0["room_height"] * s < min_height:
                                continue
                            w = dict(v)
                            w["room_length"], w["room_width"], w["room_height"] = v0["room_length"] * s, v0["room_width"] * s, v0["room_height"] * s
                            t = [p * c for p, c in zip(predict(w), cal)]
                            best.append((score(t, tg, s), s, walls, ow, over, floor, ceil, t))
    best.sort(key=lambda x: x[0])
    return best[:top]


def search_creative(v0, meas, tg):
    pred0 = predict(v0)
    cal = [m / p if m else 1.0 for m, p in zip(meas, pred0)]
    out = []
    for i in range(-10, 11):
        tilt = i / 10
        v = dict(v0)
        v["creative_absorption_tilt"] = tilt
        v["creative_decay_stretch"] = 1.0
        t = [p * c for p, c in zip(predict(v), cal)]
        k = min(8.0, max(0.25, tg["rt"] / summary(t)[0]))
        v["creative_decay_stretch"] = k
        t = [p * c for p, c in zip(predict(v), cal)]
        out.append((score(t, tg), tilt, round(k, 2), t))
    out.sort(key=lambda x: x[0])
    return out[:4]
