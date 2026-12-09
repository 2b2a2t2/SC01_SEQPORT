#!/usr/bin/env python3
"""QESSEQ16 carrier PCB 1 (front panel) - generator.

Reads mech.json, the single source of truth, and writes four artefacts:

  fitcheck-1to1.pdf            1:1 print sheet with a 100.000 mm calibration bar
  QESSEQ16-Carrier.dxf         outline, magnet holes, apertures, reference circles
  QESSEQ16-Carrier.kicad_pcb   placed board: Edge.Cuts, footprints, nets
  placement.csv               refdes, side, X/Y from bottom-left, rotation

Usage:
  python3 gen_carrier.py            # validate mech.json, write every artefact
  python3 gen_carrier.py verify     # re-read the artefacts and cross-check them

No third-party modules: the PDF, DXF and KiCad files are written directly.
"""

from __future__ import annotations

import csv
import json
import math
import os
import sys
import uuid

HERE = os.path.dirname(os.path.abspath(__file__))
MECH_PATH = os.path.join(HERE, "mech.json")
PDF_PATH = os.path.join(HERE, "fitcheck-1to1.pdf")
DXF_PATH = os.path.join(HERE, "QESSEQ16-Carrier.dxf")
PCB_PATH = os.path.join(HERE, "QESSEQ16-Carrier.kicad_pcb")
CSV_PATH = os.path.join(HERE, "placement.csv")
PRO_PATH = os.path.join(HERE, "QESSEQ16-Carrier.kicad_pro")

MM2PT = 72.0 / 25.4

# Function indices, in the order the firmware's buttonNames uses them.
FUNCTION_NAMES = (
    ["S%d" % (i + 1) for i in range(16)]           # 0..15  steps
    + ["PREV", "NEXT", "M1", "M2", "M3",           # 16..20 controls
       "F1", "F2", "F3", "F4"]                      # 21..24
    + ["C", "D", "E", "F", "G", "A", "B"]          # 25..31 white keys
    + ["ENC", "SEQ", "KEY", "PLAY", "REC"]           # 32..36 modes + transport
    + ["C#", "D#", "F#", "G#", "A#"]                 # 37..41 black keys
)
NS = uuid.UUID("0f3a2b1c-7c4d-5e6f-8a9b-0c1d2e3f4a5b")


def uid(*parts: object) -> str:
    return str(uuid.uuid5(NS, "/".join(str(p) for p in parts)))


# --------------------------------------------------------------------------- #
# model
# --------------------------------------------------------------------------- #


def load():
    with open(MECH_PATH, "r", encoding="utf-8") as fh:
        return json.load(fh)


def build(m):
    """Turn mech.json into the flat lists every emitter shares."""
    b, e, d = m["board"], m["encoder"], m["display"]

    pads = []
    for row in m["pad_rows"]:
        for i, slot in enumerate(row["slots"]):
            pads.append(
                {
                    "pad": row["base_pad"] + i,
                    "fn": int(slot["fn"]),
                    "row": row["name"],
                    "col": i,
                    "off": float(slot["off"]),
                    "x": round(row["x0"] + float(slot["off"]) * row["pitch"], 4),
                    "y": float(row["y"]),
                    "od": float(row["electrode_d"]),
                }
            )
    pads.sort(key=lambda p: p["pad"])

    knobs = []
    for r in range(e["rows"]):
        for c in range(e["cols"]):
            knobs.append(
                {
                    "idx": r * e["cols"] + c,
                    "x": round(e["x0"] + c * e["pitch"], 4),
                    "y": round(e["y0"] + r * e["pitch"], 4),
                }
            )

    mag_ring = float(m["magnet_pad"]["ring"])
    mag_d = float(e["magnet_hole_d"]) + 2.0 * mag_ring
    magnet_pads = [{"ref": "MK%d" % (k["idx"] + 1), "x": k["x"], "y": k["y"],
                    "net": "MAG%d" % (k["idx"] + 1)} for k in knobs]

    by_fn = {p["fn"]: p for p in pads}
    leds = []
    for fn in range(42):
        p = by_fn[fn]
        leds.append({"idx": fn, "x": p["x"], "y": p["y"], "pad": p["pad"], "kind": "pad"})
    for k in knobs:
        leds.append(
            {
                "idx": 42 + k["idx"],
                "x": round(k["x"] + e["led"]["dx"], 4),
                "y": round(k["y"] + e["led"]["dy"], 4),
                "pad": None,
                "kind": "knob",
            }
        )

    aw, ah = d["aperture"]["w"], d["aperture"]["h"]
    body_w, body_h = d["module_body"]["w"], d["module_body"]["h"]
    body = {
        "x": d["aperture"]["x"] + aw / 2 - body_w / 2,
        "y": d["aperture"]["y"] + ah / 2 - body_h / 2,
        "w": body_w,
        "h": body_h,
    }
    # The display module has no mounting holes in the carrier: it is held by the
    # panel itself. The body outline is still drawn on the sheets as a reference.

    hd = m["headers"]
    headers = []
    for j, cx in enumerate(hd["x"]):
        span = (hd["pins"] - 1) * hd["pitch"]
        first = cx - span / 2
        headers.append(
            {
                "ref": "J%d" % (j + 1),
                "x": cx,
                "y": hd["y"],
                "pins": hd["pins"],
                "first_x": round(first, 4),
                "net_pads": hd["groups"][j],
            }
        )

    return {
        "board": b,
        "encoder": e,
        "display": d,
        "led": m["led"],
        "led_aperture": (m["led"]["aperture"]["w"], m["led"]["aperture"]["h"]),
        "body": body,
        "pads": pads,
        "knobs": knobs,
        "leds": leds,
        "headers": headers,
        "magnet_pads": magnet_pads,
        "magnet_pad_d": mag_d,
        "led_header": m["led_header"],
        "jacks": [{"ref": "J%d" % (i + 7), "x": float(x), "y": float(m["jacks"]["y"])}
                  for i, x in enumerate(m["jacks"]["x"])],
        "jack_hole_d": float(m["jacks"]["hole_d"]),
    }


def led_table(model):
    """kLedForPad[48]: pad -> strip index (== function index).

    Pads 0..41 exist on the panel; 42..47 are MPR121 inputs with no electrode, so
    they keep their own number and initButtons() turns them into -1.
    """
    table = list(range(48))
    for p in model["pads"]:
        table[p["pad"]] = p["fn"]
    return table


# --------------------------------------------------------------------------- #
# validation
# --------------------------------------------------------------------------- #


def validate(m, model):
    errs, notes = [], []
    b, e = m["board"], m["encoder"]

    # The numbers the plan is built on, checked exactly as promised.
    for label, got, want, tol in (
        ("board width", b["w"], 190.0, 1e-9),
        ("board height", b["h"], 110.0, 1e-9),
        ("encoder pitch", e["pitch"], 24.0, 1e-9),
        ("magnet hole diameter", e["magnet_hole_d"], 4.0, 1e-9),
    ):
        if abs(got - want) > tol:
            errs.append("%s is %s, expected %s" % (label, got, want))

    pads = model["pads"]
    if len(pads) != 42:
        errs.append("expected 42 electrodes (16 + 16 + 10), got %d" % len(pads))
    funcs = sorted(p["fn"] for p in pads)
    if funcs != list(range(42)):
        errs.append("function indices must be exactly 0..41 (got %d values)" % len(funcs))
    if len({p["pad"] for p in pads}) != len(pads):
        errs.append("pad indices are not unique")

    seen = {}
    for p in pads:
        if p["pad"] in seen:
            errs.append("pad index %d used twice" % p["pad"])
        seen[p["pad"]] = p

    if len(model["leds"]) != 50:
        errs.append("expected 50 LEDs, got %d" % len(model["leds"]))
    if len({l["idx"] for l in model["leds"]}) != 50:
        errs.append("LED strip indices must be unique 0..49")

    # geometry inside the board
    for p in pads:
        r = p["od"] / 2
        if p["x"] - r < 0 or p["x"] + r > b["w"] or p["y"] - r < 0 or p["y"] + r > b["h"]:
            errs.append("electrode pad %d falls off the board" % p["pad"])
    for row in m["pad_rows"]:
        if row["electrode_d"] >= row["pitch"]:
            errs.append("row %s: electrode diameter %.2f >= pitch %.2f, pads would touch"
                        % (row["name"], row["electrode_d"], row["pitch"]))

    for k in model["knobs"]:
        if not (e["magnet_hole_d"] / 2 < k["x"] < b["w"] - e["magnet_hole_d"] / 2):
            errs.append("knob %d too close to the edge" % k["idx"])

    for hd in model["headers"]:
        lo = hd["first_x"]
        hi = lo + (hd["pins"] - 1) * m["headers"]["pitch"]
        if lo < 2.0 or hi > b["w"] - 2.0:
            errs.append("%s spans %.2f..%.2f, outside the board" % (hd["ref"], lo, hi))

    # the 1x3 LED header: keep its pads on the board and clear of the electrodes
    lh = m["led_header"]
    lh_rot = float(lh.get("rot", 0.0))
    pw, ph = (2.4, 1.7) if lh_rot % 180 == 90 else (1.7, 2.4)
    for i in range(3):
        off = (i - 1) * m["headers"]["pitch"]
        cx, cy = (lh["x"], lh["y"] + off) if lh_rot % 180 == 90 else (lh["x"] + off, lh["y"])
        if (cx - pw / 2 < 1.0 or cx + pw / 2 > b["w"] - 1.0
                or cy - ph / 2 < 1.0 or cy + ph / 2 > b["h"] - 1.0):
            errs.append("J5 pin %d at %.2f,%.2f is too close to the board edge" % (i + 1, cx, cy))
        for p in pads:
            gap = math.hypot(max(abs(cx - p["x"]) - pw / 2, 0.0),
                             max(abs(cy - p["y"]) - ph / 2, 0.0)) - p["od"] / 2
            if gap < 0.2:
                errs.append("J5 pin %d at %.2f,%.2f is %.3f mm from electrode %d, needs 0.2"
                            % (i + 1, cx, cy, gap, p["pad"]))

    # the copper rings around the magnet holes: wide enough to solder to, and clear
    # of the LED apertures, the mount holes and the jack holes
    md = model["magnet_pad_d"] / 2.0
    aw, ah = model["led_aperture"]
    if m["magnet_pad"]["ring"] < 0.3:
        errs.append("magnet pad ring is %.2f mm, needs 0.3 or more" % m["magnet_pad"]["ring"])
    for mp in model["magnet_pads"]:
        if not (md + 0.5 < mp["x"] < b["w"] - md - 0.5
                and md + 0.5 < mp["y"] < b["h"] - md - 0.5):
            errs.append("%s ring at %.2f,%.2f is too close to the board edge"
                        % (mp["ref"], mp["x"], mp["y"]))
        for led in model["leds"]:
            gx = max(abs(mp["x"] - led["x"]) - aw / 2.0, 0.0)
            gy = max(abs(mp["y"] - led["y"]) - ah / 2.0, 0.0)
            if math.hypot(gx, gy) < md + 0.3:
                errs.append("%s ring at %.2f,%.2f hits LED %d"
                            % (mp["ref"], mp["x"], mp["y"], led["idx"]))
        for mh in b["mount_holes"]:
            if math.hypot(mh[0] - mp["x"], mh[1] - mp["y"]) < md + b["mount_hole_d"] / 2.0 + 0.3:
                errs.append("%s ring at %.2f,%.2f hits a board mounting hole"
                            % (mp["ref"], mp["x"], mp["y"]))

    # the five 3.5 mm jack holes: on the board, clear of the pads, the knobs, the
    # display window and the board mounting holes
    jks, jd = model["jacks"], model["jack_hole_d"]
    if len(jks) != m["jacks"]["count"]:
        errs.append("expected %d jack holes, got %d" % (m["jacks"]["count"], len(jks)))
    ap = m["display"]["aperture"]
    acx, acy = ap["x"] + ap["w"] / 2, ap["y"] + ap["h"] / 2
    for j in jks:
        if not (jd / 2 + 1.0 < j["y"] < b["h"] - jd / 2 - 1.0):
            errs.append("%s hole at y %.2f is too close to the board edge" % (j["ref"], j["y"]))
        if not (jd / 2 + 1.0 < j["x"] < b["w"] - jd / 2 - 1.0):
            errs.append("%s hole at x %.2f is too close to the board edge" % (j["ref"], j["x"]))
        for p in pads:
            if math.hypot(p["x"] - j["x"], p["y"] - j["y"]) < jd / 2 + p["od"] / 2 + 0.5:
                errs.append("%s hole at %.2f,%.2f hits electrode %d"
                            % (j["ref"], j["x"], j["y"], p["pad"]))
        for k in model["knobs"]:
            if math.hypot(k["x"] - j["x"], k["y"] - j["y"]) < jd / 2 + e["knob_d"] / 2 + 0.5:
                errs.append("%s hole at %.2f,%.2f hits knob %d"
                            % (j["ref"], j["x"], j["y"], k["idx"] + 1))
        for mh in b["mount_holes"]:
            if math.hypot(mh[0] - j["x"], mh[1] - j["y"]) < jd / 2 + b["mount_hole_d"] / 2 + 0.5:
                errs.append("%s hole at %.2f,%.2f hits a board mounting hole"
                            % (j["ref"], j["x"], j["y"]))
        if (abs(j["x"] - acx) < ap["w"] / 2 + jd / 2
                and abs(j["y"] - acy) < ap["h"] / 2 + jd / 2):
            errs.append("%s hole at %.2f,%.2f cuts into the display window"
                        % (j["ref"], j["x"], j["y"]))

    # the piano must stay a piano: the offset row sits over seams of the row below
    by_row = {}
    for p in pads:
        by_row.setdefault(p["row"], []).append(p)
    for name, row in by_row.items():
        offs = sorted(p["off"] for p in row)
        for a, bb in zip(offs, offs[1:]):
            if bb - a < 0.99:
                errs.append("row %s has two electrodes closer than one pitch (%.2f vs %.2f)"
                            % (name, a, bb))

    # physical warnings, not failures. Back-side parts are what the module behind
    # the board can actually collide with, so check those against its body.
    body = model["body"]
    aw, ah = model["led_aperture"]
    clashing = []
    for led in model["leds"]:
        if (
            led["x"] + aw / 2 > body["x"]
            and led["x"] - aw / 2 < body["x"] + body["w"]
            and led["y"] + ah / 2 > body["y"]
            and led["y"] - ah / 2 < body["y"] + body["h"]
        ):
            clashing.append(led["idx"])
    if clashing:
        notes.append(
            "%d LED bodies sit under the display module body (y %.2f..%.2f): %s"
            % (len(clashing), body["y"], body["y"] + body["h"], clashing)
        )

    knobs_lo = min(k["y"] for k in model["knobs"]) - e["knob_d"] / 2
    pads_hi = max(p["y"] + p["od"] / 2 for p in pads)
    if knobs_lo < pads_hi:
        notes.append("knob skirt reaches y %.2f, pad block tops out at %.2f" % (knobs_lo, pads_hi))

    return errs, notes


# --------------------------------------------------------------------------- #
# DXF (R12: LINE / CIRCLE / TEXT only, imports anywhere)
# --------------------------------------------------------------------------- #


def dxf_num(v):
    return ("%.4f" % v).rstrip("0").rstrip(".") if v else "0"


class Dxf:
    def __init__(self):
        self.ents = []

    def line(self, layer, x1, y1, x2, y2):
        self.ents.append(
            "0\nLINE\n8\n%s\n10\n%s\n20\n%s\n11\n%s\n21\n%s\n"
            % (layer, dxf_num(x1), dxf_num(y1), dxf_num(x2), dxf_num(y2))
        )

    def circle(self, layer, cx, cy, r):
        self.ents.append(
            "0\nCIRCLE\n8\n%s\n10\n%s\n20\n%s\n40\n%s\n"
            % (layer, dxf_num(cx), dxf_num(cy), dxf_num(r))
        )

    def rect(self, layer, x, y, w, h):
        for a, b in (
            ((x, y), (x + w, y)),
            ((x + w, y), (x + w, y + h)),
            ((x + w, y + h), (x, y + h)),
            ((x, y + h), (x, y)),
        ):
            self.line(layer, a[0], a[1], b[0], b[1])

    def arc(self, layer, cx, cy, r, a0, a1, steps=24):
        pts = []
        for i in range(steps + 1):
            a = math.radians(a0 + (a1 - a0) * i / steps)
            pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
        for i in range(steps):
            self.line(layer, pts[i][0], pts[i][1], pts[i + 1][0], pts[i + 1][1])

    def text(self, layer, x, y, h, s):
        self.ents.append(
            "0\nTEXT\n8\n%s\n10\n%s\n20\n%s\n40\n%s\n1\n%s\n"
            % (layer, dxf_num(x), dxf_num(y), dxf_num(h), s)
        )

    def render(self):
        head = (
            "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1009\n"
            "9\n$INSUNITS\n70\n4\n0\nENDSEC\n"
            "0\nSECTION\n2\nTABLES\n0\nTABLE\n2\nLAYER\n70\n4\n"
            "0\nLAYER\n2\nEDGE\n70\n0\n62\n7\n6\nCONTINUOUS\n"
            "0\nLAYER\n2\nCUT\n70\n0\n62\n1\n6\nCONTINUOUS\n"
            "0\nLAYER\n2\nREF\n70\n0\n62\n8\n6\nCONTINUOUS\n"
            "0\nLAYER\n2\nTEXT\n70\n0\n62\n3\n6\nCONTINUOUS\n"
            "0\nENDTAB\n0\nENDSEC\n"
            "0\nSECTION\n2\nENTITIES\n"
        )
        return head + "".join(self.ents) + "0\nENDSEC\n0\nEOF\n"


def write_dxf(model, path):
    b, d, e = model["board"], model["display"], model["encoder"]
    w, h, r = b["w"], b["h"], b["corner_r"]
    dx = Dxf()

    # outline, with rounded corners
    dx.line("EDGE", r, 0, w - r, 0)
    dx.line("EDGE", w, r, w, h - r)
    dx.line("EDGE", w - r, h, r, h)
    dx.line("EDGE", 0, h - r, 0, r)
    dx.arc("EDGE", r, r, r, 180, 270)
    dx.arc("EDGE", w - r, r, r, 270, 360)
    dx.arc("EDGE", w - r, h - r, r, 0, 90)
    dx.arc("EDGE", r, h - r, r, 90, 180)

    # magnet bolt holes
    for k in model["knobs"]:
        dx.circle("CUT", k["x"], k["y"], e["magnet_hole_d"] / 2)
        dx.circle("REF", k["x"], k["y"], model["magnet_pad_d"] / 2)
        dx.circle("REF", k["x"], k["y"], e["knob_d"] / 2)

    # display
    ap = d["aperture"]
    dx.rect("CUT", ap["x"], ap["y"], ap["w"], ap["h"])
    dx.rect("REF", model["body"]["x"], model["body"]["y"], model["body"]["w"], model["body"]["h"])

    # mounting holes
    for mh in b["mount_holes"]:
        dx.circle("CUT", mh[0], mh[1], b["mount_hole_d"] / 2)

    # the five 3.5 mm jack holes
    for j in model["jacks"]:
        dx.circle("CUT", j["x"], j["y"], model["jack_hole_d"] / 2)
        dx.text("TEXT", j["x"] - 2.4, j["y"] + model["jack_hole_d"] / 2 + 0.8, 1.6, j["ref"])

    # electrodes, LED apertures and their light source
    for p in model["pads"]:
        dx.circle("REF", p["x"], p["y"], p["od"] / 2)
    aw, ah = model["led_aperture"]
    for led in model["leds"]:
        dx.rect("CUT", led["x"] - aw / 2, led["y"] - ah / 2, aw, ah)
        dx.text("TEXT", led["x"] - 1.0, led["y"] + ah / 2 + 0.6, 1.2, str(led["idx"]))

    # headers (back side) as centre lines plus pin ticks
    for hd in model["headers"]:
        span = (hd["pins"] - 1) * 2.54
        dx.line("REF", hd["first_x"], hd["y"] - 1.27, hd["first_x"] + span, hd["y"] - 1.27)
        dx.line("REF", hd["first_x"], hd["y"] + 1.27, hd["first_x"] + span, hd["y"] + 1.27)
        dx.text("TEXT", hd["first_x"], hd["y"] + 2.0, 1.6, "%s pads %d-%d" % (hd["ref"], hd["net_pads"][0], hd["net_pads"][1]))
    lh = model["led_header"]
    lh_len = 2 * 2.54 + 2.54          # three pins plus one pad's worth at each end
    if float(lh.get("rot", 0.0)) % 180 == 90:
        dx.rect("REF", lh["x"] - 1.27, lh["y"] - lh_len / 2, 2.54, lh_len)
        # label on the board side of the header, wherever the header sits
        j5_tx = lh["x"] + 3.0 if lh["x"] < b["w"] / 2 else lh["x"] - 16.0
        dx.text("TEXT", j5_tx, lh["y"] - 0.8, 1.6, "J5 pin1 low")
    else:
        dx.rect("REF", lh["x"] - lh_len / 2, lh["y"] - 1.27, lh_len, 2.54)
        dx.text("TEXT", lh["x"] - 2.0, lh["y"] + 2.0, 1.6, "J5 +5V/DIN/GND")

    dx.text("TEXT", 4, h - 8, 3.0, "QESSEQ16 CARRIER PCB 1 - FRONT (user side) - 1:1 mm")
    with open(path, "w", encoding="ascii") as fh:
        fh.write(dx.render())


# --------------------------------------------------------------------------- #
# PDF fit-check sheet
# --------------------------------------------------------------------------- #


class Pdf:
    def __init__(self, w_mm, h_mm):
        self.w = w_mm * MM2PT
        self.h = h_mm * MM2PT
        self.ops = []
        self.ox = 0.0
        self.oy = 0.0

    def _p(self, x, y):
        return (self.ox + x) * MM2PT, (self.oy + y) * MM2PT

    def line(self, x1, y1, x2, y2, width=0.15, grey=0.0):
        a = self._p(x1, y1)
        c = self._p(x2, y2)
        self.ops.append(
            "%.3f %.3f %.3f RG %.3f w %.3f %.3f m %.3f %.3f l S" % (grey, grey, grey, width, a[0], a[1], c[0], c[1])
        )

    def rect(self, x, y, w, h, width=0.15, grey=0.0):
        self.line(x, y, x + w, y, width, grey)
        self.line(x + w, y, x + w, y + h, width, grey)
        self.line(x + w, y + h, x, y + h, width, grey)
        self.line(x, y + h, x, y, width, grey)

    def circle(self, cx, cy, r, width=0.15, grey=0.0, steps=64):
        pts = []
        for i in range(steps + 1):
            a = 2 * math.pi * i / steps
            pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
        for i in range(steps):
            self.line(pts[i][0], pts[i][1], pts[i + 1][0], pts[i + 1][1], width, grey)

    def arc(self, cx, cy, r, a0, a1, width=0.15, grey=0.0, steps=24):
        pts = []
        for i in range(steps + 1):
            a = math.radians(a0 + (a1 - a0) * i / steps)
            pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
        for i in range(steps):
            self.line(pts[i][0], pts[i][1], pts[i + 1][0], pts[i + 1][1], width, grey)

    def text(self, x, y, s, size=2.6, grey=0.0):
        px, py = self._p(x, y)
        safe = s.replace("\\", "\\\\").replace("(", "\\(").replace(")", "\\)")
        self.ops.append(
            "BT %.3f g /F1 %.2f Tf %.3f %.3f Td (%s) Tj ET"
            % (grey, size * MM2PT, px, py, safe)
        )

    def render(self):
        return "\n".join(self.ops)


def write_pdf(model, path):
    b, d, e = model["board"], model["display"], model["encoder"]
    page_w, page_h = 290.0, 205.0
    p = Pdf(page_w, page_h)
    p.oy = 22.0
    p.ox = 12.0

    ap_w = model["led_aperture"][0]
    ap_h = model["led_aperture"][1]

    # calibration bar first: if prints disagree with this, nothing below is 1:1
    p.ox, p.oy = 12.0, 8.0
    p.text(2, 6.0, "CALIBRATION: this bar must measure exactly 100.000 mm - print at 100%, no fit-to-page", 2.6)
    p.line(2, 2.0, 102, 2.0, 0.5)
    for i in range(11):
        x = 2 + i * 10
        tall = 3.2 if i % 5 == 0 else 2.0
        p.line(x, 2.0, x, 2.0 + tall, 0.4)
        if i % 5 == 0:
            p.text(x - 1.2, -0.2, str(i * 10), 2.2)
    p.line(2, 6.0, 2, 1.0, 0.3)
    p.line(102, 6.0, 102, 1.0, 0.3)

    # board, 1:1
    p.ox, p.oy = 12.0, 22.0
    w, h, r = b["w"], b["h"], b["corner_r"]
    p.line(r, 0, w - r, 0, 0.3)
    p.line(w, r, w, h - r, 0.3)
    p.line(w - r, h, r, h, 0.3)
    p.line(0, h - r, 0, r, 0.3)
    p.arc(r, r, r, 180, 270, 0.3)
    p.arc(w - r, r, r, 270, 360, 0.3)
    p.arc(w - r, h - r, r, 0, 90, 0.3)
    p.arc(r, h - r, r, 90, 180, 0.3)

    # datum crosshairs
    for cx, cy in ((0, 0), (w, 0), (0, h), (w, h)):
        p.line(cx - 4, cy, cx + 4, cy, 0.12, 0.6)
        p.line(cx, cy - 4, cx, cy + 4, 0.12, 0.6)

    # electrodes
    for pad in model["pads"]:
        p.circle(pad["x"], pad["y"], pad["od"] / 2, 0.25)
        name = FUNCTION_NAMES[pad["fn"]]
        p.text(pad["x"] - 0.55 * len(name), pad["y"] - 0.7, name, 2.0, 0.1)

    # LED apertures and indices
    for led in model["leds"]:
        p.rect(led["x"] - ap_w / 2, led["y"] - ap_h / 2, ap_w, ap_h, 0.12, 0.45)
        p.text(led["x"] + ap_w / 2 + 0.3, led["y"] - 0.6, "L%d" % led["idx"], 1.7, 0.15)

    # knobs
    for k in model["knobs"]:
        p.circle(k["x"], k["y"], e["magnet_hole_d"] / 2, 0.35)
        p.circle(k["x"], k["y"], model["magnet_pad_d"] / 2, 0.12, 0.55)
        p.circle(k["x"], k["y"], e["knob_d"] / 2, 0.12, 0.55)
        p.text(k["x"] - 3.0, k["y"] + e["knob_d"] / 2 + 1.2, "K%d" % (k["idx"] + 1), 2.0, 0.3)

    # display
    ap = d["aperture"]
    p.rect(ap["x"], ap["y"], ap["w"], ap["h"], 0.35)
    p.text(ap["x"] + 2, ap["y"] + ap["h"] / 2, "DISPLAY 74.0 x 49.5", 2.4, 0.25)
    p.rect(model["body"]["x"], model["body"]["y"], model["body"]["w"], model["body"]["h"], 0.12, 0.6)
    p.text(model["body"]["x"] + 2, model["body"]["y"] + model["body"]["h"] - 3.0,
           "module body 92 x 60 (behind board)", 1.8, 0.55)

    # mounting holes
    for mh in b["mount_holes"]:
        p.circle(mh[0], mh[1], b["mount_hole_d"] / 2, 0.3)

    # the five 3.5 mm jack holes
    for j in model["jacks"]:
        p.circle(j["x"], j["y"], model["jack_hole_d"] / 2, 0.3)
        p.text(j["x"] - 2.6, j["y"] + model["jack_hole_d"] / 2 + 0.9,
               "%s D%.1f" % (j["ref"], model["jack_hole_d"]), 1.6, 0.1)

    # headers (back side, dashed by drawing them in grey)
    for hd in model["headers"]:
        span = (hd["pins"] - 1) * 2.54
        p.rect(hd["first_x"] - 1.27, hd["y"] - 1.27, span + 2.54, 2.54, 0.12, 0.5)
        p.text(hd["first_x"], hd["y"] + 1.7, "%s pads %d-%d" % (hd["ref"], hd["net_pads"][0], hd["net_pads"][1]), 1.3, 0.4)
    lh = model["led_header"]
    lh_len = 2 * 2.54 + 2.54
    if float(lh.get("rot", 0.0)) % 180 == 90:
        p.rect(lh["x"] - 1.27, lh["y"] - lh_len / 2, 2.54, lh_len, 0.12, 0.5)
        j5_tx = lh["x"] + 3.0 if lh["x"] < b["w"] / 2 else lh["x"] - 16.0
        p.text(j5_tx, lh["y"] - 0.8, "J5 pin1 low", 1.3, 0.4)
    else:
        p.rect(lh["x"] - lh_len / 2, lh["y"] - 1.27, lh_len, 2.54, 0.12, 0.5)
        p.text(lh["x"] - 1.0, lh["y"] + 1.7, "J5 5V/DIN/GND", 1.3, 0.4)

    # legend + table, to the right of the board
    p.ox, p.oy = 12.0, 22.0
    tx, ty = w + 12, h - 4
    p.text(tx, ty, "QESSEQ16 CARRIER PCB 1", 5.0)
    p.text(tx, ty - 6, "Front panel: touch pads + reverse-mounted LEDs", 2.6, 0.3)
    p.text(tx, ty - 10, "1:1 print - check the bar, then lay it on the device", 2.6, 0.3)

    rows = [
        ("Board", "%.3f x %.3f mm, R%.1f, %.1f mm" % (b["w"], b["h"], r, b["thickness"])),
        ("Solder mask", "front %s, back %s, silk %s"
         % (b.get("mask", {}).get("front", "-"), b.get("mask", {}).get("back", "-"),
            b.get("silk", {}).get("front", "-"))),
        ("Encoders", "%d x %d @ %.3f mm pitch" % (e["cols"], e["rows"], e["pitch"])),
        ("Magnet holes", "8 x D%.3f + D%.1f copper ring" % (e["magnet_hole_d"],
                                                          model["magnet_pad_d"])),
        ("Jack holes", "%d x D%.1f NPTH (PJ366ST)" % (len(model["jacks"]), model["jack_hole_d"])),
        ("Display", "window %.1f x %.1f mm" % (ap["w"], ap["h"])),
        ("Electrodes", "%d rings, mask open" % len(model["pads"])),
        ("LEDs", "50 x SK6812MINI-E (C5149201)"),
        ("Headers", "4 x 1x12 + 1 x 1x3 @ 2.54"),
    ]
    y = ty - 18
    for k, v in rows:
        p.text(tx, y, k, 2.6, 0.0)
        p.text(tx + 30, y, v, 2.6, 0.35)
        y -= 5.0

    y -= 2
    p.text(tx, y, "PAD ROWS (correct a number in mech.json, then re-run)", 2.6)
    y -= 5
    p.text(tx, y, "row   y      n   pitch   D", 2.3, 0.3)
    y -= 4
    for row in model_pad_rows(model):
        p.text(tx, y, row, 2.3, 0.35)
        y -= 4

    y -= 4
    p.text(tx, y, "ELECTRODE MAP  pad / function", 2.6)
    y -= 4.5
    for c in range(3):
        for r in range(14):
            idx = c * 14 + r
            if idx >= len(model["pads"]):
                break
            pad = model["pads"][idx]
            p.text(tx + c * 28, y - r * 3.4,
                   "%2d  %s" % (pad["pad"], FUNCTION_NAMES[pad["fn"]]), 2.2, 0.35)

    # object assembly
    content = p.render()
    stream = content.encode("ascii")
    objs = []
    objs.append(b"<< /Type /Catalog /Pages 2 0 R >>")
    objs.append(b"<< /Type /Pages /Kids [3 0 R] /Count 1 >>")
    objs.append(
        ("<< /Type /Page /Parent 2 0 R /MediaBox [0 0 %.3f %.3f] /Contents 4 0 R "
         "/Resources << /Font << /F1 5 0 R >> >> >>" % (p.w, p.h)).encode("ascii")
    )
    objs.append(b"<< /Length %d >>\nstream\n" % len(stream) + stream + b"\nendstream")
    objs.append(b"<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>")

    out = bytearray(b"%PDF-1.4\n")
    offsets = []
    for i, body in enumerate(objs, start=1):
        offsets.append(len(out))
        out += b"%d 0 obj\n" % i + body + b"\nendobj\n"
    xref_at = len(out)
    out += b"xref\n0 %d\n" % (len(objs) + 1)
    out += b"0000000000 65535 f \n"
    for off in offsets:
        out += b"%010d 00000 n \n" % off
    out += b"trailer\n<< /Size %d /Root 1 0 R >>\nstartxref\n%d\n%%%%EOF\n" % (len(objs) + 1, xref_at)
    with open(path, "wb") as fh:
        fh.write(bytes(out))


def model_pad_rows(model):
    rows = {}
    for p in model["pads"]:
        rows.setdefault(p["row"], []).append(p)
    out = []
    for name in sorted(rows, key=lambda n: -rows[n][0]["y"]):
        ps = rows[name]
        xs = sorted(p["x"] for p in ps)
        gaps = [b - a for a, b in zip(xs, xs[1:])]
        pitch = min(gaps) if gaps else 0.0
        out.append(
            "%-4s %6.2f  %2d  %6.3f  %.1f" % (name, ps[0]["y"], len(ps), pitch, ps[0]["od"])
        )
    return out


# --------------------------------------------------------------------------- #
# KiCad PCB
# --------------------------------------------------------------------------- #


def write_kicad(model, path):
    b, e, d = model["board"], model["encoder"], model["display"]
    W, H = b["w"], b["h"]
    led_ap = model["led_aperture"]

    def ky(y):
        return H - y

    # nets ------------------------------------------------------------------ #
    net_names = ["5V", "GND", "LED_DIN", "LED_END"]
    for i in range(50):
        net_names.append("LED%d" % i)          # DOUT(i-1) -> DIN(i)
    for pad in model["pads"]:
        net_names.append("E%d" % pad["pad"])
    for mp in model["magnet_pads"]:
        net_names.append(mp["net"])
    net_names = sorted(set(net_names))
    code = {n: i + 1 for i, n in enumerate(net_names)}

    out = []
    a = out.append
    a("(kicad_pcb (version 20241229) (generator \"gen_carrier.py\") (generator_version \"9.0\")")
    a("  (general (thickness %.2f) (legacy_teardrops no))" % b["thickness"])
    a("  (paper \"A3\")")
    a("  (layers")
    for idx, name, kind in (
        (0, "F.Cu", "signal"), (2, "B.Cu", "signal"),
        (5, "F.SilkS", "user \"F.Silkscreen\""), (7, "B.SilkS", "user \"B.Silkscreen\""),
        (1, "F.Mask", "user"), (3, "B.Mask", "user"),
        (13, "F.Paste", "user"), (15, "B.Paste", "user"),
        (25, "Edge.Cuts", "user"), (31, "F.CrtYd", "user \"F.Courtyard\""),
        (29, "B.CrtYd", "user \"B.Courtyard\""), (35, "F.Fab", "user"), (33, "B.Fab", "user"),
    ):
        a("    (%d \"%s\" %s)" % (idx, name, kind))
    a("  )")
    # stackup: 2 copper layers and the solder mask / silk colours per side, so the
    # KiCad 3D view shows the board as it is ordered (front mask black)
    mk = b.get("mask", {})
    sk = b.get("silk", {})
    cu = 0.035
    die = round(b["thickness"] - 2 * cu, 3)
    a("  (setup (pad_to_mask_clearance 0) (allow_soldermask_bridges_in_footprints no)")
    a("    (stackup")
    a('      (layer "F.SilkS" (type "Top Silk Screen") (color "%s"))' % sk.get("front", "White"))
    a('      (layer "F.Paste" (type "Top Solder Paste"))')
    a('      (layer "F.Mask" (type "Top Solder Mask") (color "%s"))' % mk.get("front", "Black"))
    a('      (layer "F.Cu" (type "copper") (thickness %.3f))' % cu)
    a('      (layer "dielectric 1" (type "core") (thickness %.3f) (material "FR4")'
      ' (epsilon_r 4.5) (loss_tangent 0.02))' % die)
    a('      (layer "B.Cu" (type "copper") (thickness %.3f))' % cu)
    a('      (layer "B.Mask" (type "Bottom Solder Mask") (color "%s"))' % mk.get("back", "Green"))
    a('      (layer "B.Paste" (type "Bottom Solder Paste"))')
    a('      (layer "B.SilkS" (type "Bottom Silk Screen") (color "%s"))' % sk.get("back", "White"))
    a('      (copper_finish "ENIG")')
    a("      (dielectric_constraints no)")
    a("    )")
    a("  )")

    a("  (net 0 \"\")")
    for n in net_names:
        a("  (net %d \"%s\")" % (code[n], n))

    # outline --------------------------------------------------------------- #
    def gline(x1, y1, x2, y2, layer="Edge.Cuts"):
        a("  (gr_line (start %.4f %.4f) (end %.4f %.4f) (stroke (width 0.1) (type solid)) (layer \"%s\") (uuid \"%s\"))"
          % (x1, ky(y1), x2, ky(y2), layer, uid("line", x1, y1, x2, y2)))

    def garc(cx, cy, r, a0, a1):
        mx = cx + r * math.cos(math.radians((a0 + a1) / 2))
        my = cy + r * math.sin(math.radians((a0 + a1) / 2))
        sx = cx + r * math.cos(math.radians(a0))
        sy = cy + r * math.sin(math.radians(a0))
        ex = cx + r * math.cos(math.radians(a1))
        ey = cy + r * math.sin(math.radians(a1))
        a("  (gr_arc (start %.4f %.4f) (mid %.4f %.4f) (end %.4f %.4f) "
          "(stroke (width 0.1) (type solid)) (layer \"Edge.Cuts\") (uuid \"%s\"))"
          % (sx, ky(sy), mx, ky(my), ex, ky(ey), uid("arc", cx, cy, a0)))

    def grect(x, y, w, h, layer="Edge.Cuts", width=0.1):
        a("  (gr_rect (start %.4f %.4f) (end %.4f %.4f) (stroke (width %.2f) (type solid)) (fill none) (layer \"%s\") (uuid \"%s\"))"
          % (x, ky(y), x + w, ky(y + h), width, layer, uid("rect", x, y, w, h)))

    r = b["corner_r"]
    gline(r, 0, W - r, 0)
    gline(W, r, W, H - r)
    gline(W - r, H, r, H)
    gline(0, H - r, 0, r)
    garc(r, r, r, 180, 270)
    garc(W - r, r, r, 270, 360)
    garc(W - r, H - r, r, 0, 90)
    garc(r, H - r, r, 90, 180)

    # cut-outs -------------------------------------------------------------- #
    # the magnet holes are not cut-outs: they are the drill of the MAGPAD footprint,
    # which also carries the copper ring (see below)
    _ = model["magnet_pads"]
    for mh in b["mount_holes"]:
        a("  (gr_circle (center %.4f %.4f) (end %.4f %.4f) (stroke (width 0.1) (type solid)) (fill none) (layer \"Edge.Cuts\") (uuid \"%s\"))"
          % (mh[0], ky(mh[1]), mh[0] + b["mount_hole_d"] / 2, ky(mh[1]), uid("mount", mh[0], mh[1])))
    for j in model["jacks"]:
        a("  (gr_circle (center %.4f %.4f) (end %.4f %.4f) (stroke (width 0.1) (type solid)) (fill none) (layer \"Edge.Cuts\") (uuid \"%s\"))"
          % (j["x"], ky(j["y"]), j["x"] + model["jack_hole_d"] / 2, ky(j["y"]), uid("jack", j["ref"])))
    grect(d["aperture"]["x"], d["aperture"]["y"], d["aperture"]["w"], d["aperture"]["h"])
    for led in model["leds"]:
        grect(led["x"] - led_ap[0] / 2, led["y"] - led_ap[1] / 2, led_ap[0], led_ap[1], width=0.05)

    # footprints ------------------------------------------------------------ #
    def footprint(ref, name, layer, x, y, pads, texts=(), attr="smd", rot=0.0):
        a("  (footprint \"QESSEQ16:%s\" (layer \"%s\")" % (name, layer))
        a("    (uuid \"%s\")" % uid("fp", ref))
        a("    (at %.4f %.4f%s)" % (x, ky(y), (" %.1f" % rot) if rot else ""))
        a("    (attr %s)" % attr)
        back = layer == "B.Cu"
        for prop, val, py, hidden in texts:
            eff = "(effects (font (size 1 1) (thickness 0.15))"
            if back:
                eff += " (justify mirror)"
            if hidden:
                eff += " hide"
            eff += ")"
            a("    (property \"%s\" \"%s\" (at 0 %.3f) (layer \"%s\") (uuid \"%s\") %s"
              % (prop, val, py, "B.SilkS" if back else "F.SilkS", uid("prop", ref, prop), eff))
            a("    )")
        for p in pads:
            # pad offsets are local; board +Y is up, KiCad local +Y is down
            a("    (pad \"%s\" %s %s (at %.4f %.4f)" % (p["num"], p["type"], p["shape"], p["x"], -p["y"]))
            # KiCad wants two numbers here even for a circular pad
            a("      (size %.4f %.4f)" % (p["size"], p.get("size2") or p["size"]))
            if p.get("drill"):
                a("      (drill %.4f)" % p["drill"])
            a("      (layers %s)" % " ".join('"%s"' % l for l in p["layers"]))
            if p["shape"] == "roundrect":
                a("      (roundrect_rratio 0.25)")
            if p.get("net"):
                a("      (net %d \"%s\")" % (code[p["net"]], p["net"]))
            a("      (uuid \"%s\")" % uid("pad", ref, p["num"]))
            a("    )")
        a("  )")

    # electrodes: one big mask-free front pad; the LED cut-out turns it into a ring
    for pad in model["pads"]:
        footprint(
            "E%d" % (pad["pad"] + 1),
            "ELECTRODE-D%.1f" % pad["od"],
            "F.Cu",
            pad["x"],
            pad["y"],
            [{"num": "1", "type": "smd", "shape": "circle", "x": 0.0, "y": 0.0,
              "size": pad["od"], "layers": ["F.Cu", "F.Mask"], "net": "E%d" % pad["pad"]}],
            texts=(("Reference", "E%d" % (pad["pad"] + 1), 0.0, True),
                   ("Value", "ELECTRODE", 0.0, True)),
        )

    # LEDs: 4 pads on the back, body in the cut-out, light to the front
    pad = model["led"]["pad"]
    for led in model["leds"]:
        idx = led["idx"]
        din = "LED%d" % idx
        dout = "LED%d" % (idx + 1) if idx < 49 else "LED_END"
        pins = [
            ("1", -pad["dx"], +pad["dy"], "GND"),
            ("2", -pad["dx"], -pad["dy"], din),
            ("3", +pad["dx"], -pad["dy"], "5V"),
            ("4", +pad["dx"], +pad["dy"], dout),
        ]
        footprint(
            "D%d" % (led["idx"] + 1),
            "SK6812MINI-E",
            "B.Cu",
            led["x"],
            led["y"],
            [
                {"num": n, "type": "smd", "shape": "rect", "x": dx, "y": dy,
                 "size": pad["w"], "size2": pad["h"],
                 "layers": ["B.Cu", "B.Paste", "B.Mask"],
                 "net": net}
                for (n, dx, dy, net) in pins
            ],
            texts=(("Reference", "D%d" % (led["idx"] + 1), -2.4, False),
                   ("Value", "SK6812MINI-E", 0, True)),
        )

    # a copper ring around every magnet hole, front and back, mask open: a place
    # to sense the magnet mount capacitively later
    for mp in model["magnet_pads"]:
        footprint(
            mp["ref"],
            "MAGPAD-D%.1f" % model["magnet_pad_d"],
            "F.Cu",
            mp["x"],
            mp["y"],
            [{"num": "1", "type": "thru_hole", "shape": "circle", "x": 0.0, "y": 0.0,
              "size": model["magnet_pad_d"], "drill": e["magnet_hole_d"],
              "layers": ["*.Cu", "*.Mask"], "net": mp["net"]}],
            texts=(("Reference", mp["ref"], 0.0, True),
                   ("Value", "MAGPAD", 0.0, True)),
            attr="through_hole",
        )

    # headers: 1xN SMD male, back side
    for hd in model["headers"]:
        pins = []
        for i in range(hd["pins"]):
            x = hd["first_x"] + i * 2.54 - hd["x"]
            padnum = hd["net_pads"][0] + i
            # pads 42..47 have no electrode: the pin stays unconnected here and is
            # grounded on PCB 2, which is where the MPR121 inputs actually live
            net = ("E%d" % padnum) if padnum < len(model["pads"]) else None
            pins.append({"num": "1" if i == 0 else str(i + 1), "type": "smd", "shape": "roundrect",
                         "x": x, "y": 0.0, "size": 1.7, "size2": 2.4,
                         "layers": ["B.Cu", "B.Paste", "B.Mask"], "net": net})
        footprint(hd["ref"], "HDR-1x%d-2.54" % hd["pins"], "B.Cu", hd["x"], hd["y"], pins,
                  texts=(("Reference", hd["ref"], 0, True), ("Value", "1x%d" % hd["pins"], 0, True)))

    lh = model["led_header"]
    lh_nets = ["5V", "LED0", "GND"]   # LED0 = DIN of the first LED
    # J5 is vertical: keep the 2.4 mm pad length across the pin line and the 1.7 mm
    # along it, otherwise adjacent pads end up 0.14 mm apart (KiCad writes pad
    # sizes in board axes, so they are swapped here rather than by the rotation)
    lh_pw, lh_ph = (2.4, 1.7) if float(lh.get("rot", 0.0)) % 180 == 90 else (1.7, 2.4)
    footprint("J5", "HDR-1x3-2.54", "B.Cu", lh["x"], lh["y"],
              [{"num": str(i + 1), "type": "smd", "shape": "roundrect",
                "x": (i - 1) * 2.54, "y": 0.0, "size": lh_pw, "size2": lh_ph,
                "layers": ["B.Cu", "B.Paste", "B.Mask"], "net": lh_nets[i]} for i in range(3)],
              texts=(("Reference", "J5", 0, True), ("Value", "1x3", 0, True)),
              rot=float(lh.get("rot", 0.0)))

    a(")")
    with open(path, "w", encoding="utf-8") as fh:
        fh.write("\n".join(out) + "\n")


# --------------------------------------------------------------------------- #
# placement.csv
# --------------------------------------------------------------------------- #


def write_csv(model, path):
    rows = []
    for pad in model["pads"]:
        rows.append(("E%d" % (pad["pad"] + 1), "TOUCH_ELECTRODE", "ELECTRODE-D%.1f" % pad["od"],
                     "front", pad["x"], pad["y"], 0))
    for led in model["leds"]:
        rows.append(("D%d" % (led["idx"] + 1), "SK6812MINI-E", "SK6812MINI-E",
                     "back", led["x"], led["y"], 0))
    for hd in model["headers"]:
        rows.append((hd["ref"], "HDR-1x%d" % hd["pins"], "HDR-1x%d-2.54" % hd["pins"],
                     "back", hd["x"], hd["y"], 0))
    lh = model["led_header"]
    rows.append(("J5", "HDR-1x3", "HDR-1x3-2.54", "back", lh["x"], lh["y"],
                 "%g" % float(lh.get("rot", 0.0))))
    with open(path, "w", encoding="utf-8", newline="") as fh:
        wr = csv.writer(fh)
        wr.writerow(["refdes", "value", "footprint", "side", "x_mm", "y_mm", "rotation_deg"])
        wr.writerow(["# x/y are board space: origin bottom-left of the outline, +Y up (front view)"])
        for r in rows:
            wr.writerow([r[0], r[1], r[2], r[3], "%.3f" % r[4], "%.3f" % r[5], r[6]])


# --------------------------------------------------------------------------- #
# KiCad project settings
# --------------------------------------------------------------------------- #


def write_project(path):
    """Board rules that match what the LED cut-outs require.

    A reverse-mounted SK6812MINI-E has its pads 0.247 mm from the board cut-out
    its body nests in. That is inside KiCad's default 0.5 mm copper-to-edge rule
    and inside JLCPCB's 0.2 mm process minimum, so the board rule is set to the
    fab minimum rather than suppressed: a real 0.05 mm violation would still fail.
    """
    pro = {
        "board": {
            "design_settings": {
                "rules": {
                    "min_copper_edge_clearance": 0.2,
                    "min_clearance": 0.15,
                    "min_track_width": 0.15,
                    "min_via_diameter": 0.4,
                    "min_through_hole_diameter": 0.3,
                }
            }
        },
        "libraries": {"pinned_footprint_libs": [], "pinned_symbol_libs": []},
        "meta": {"filename": os.path.basename(path), "version": 1},
        "sheets": [["", ""]],
    }
    with open(path, "w", encoding="utf-8") as fh:
        json.dump(pro, fh, indent=2)
        fh.write("\n")


# --------------------------------------------------------------------------- #
# verify
# --------------------------------------------------------------------------- #


def verify():
    m = load()
    model = build(m)
    errs = []

    # DXF: every cut circle must sit exactly where mech.json says
    with open(DXF_PATH, "r", encoding="ascii") as fh:
        text = fh.read()
    circles = []
    for block in text.split("0\nCIRCLE\n")[1:]:
        vals = {}
        lines = block.strip().split("\n")
        for i in range(0, len(lines) - 1, 2):
            vals.setdefault(lines[i], lines[i + 1])
        try:
            circles.append((float(vals["10"]), float(vals["20"]), float(vals["40"])))
        except (KeyError, ValueError):
            errs.append("unreadable CIRCLE in the DXF")

    def has(cx, cy, r):
        for x, y, rr in circles:
            if abs(x - cx) < 1e-3 and abs(y - cy) < 1e-3 and abs(rr - r) < 1e-3:
                return True
        return False

    for k in model["knobs"]:
        if not has(k["x"], k["y"], m["encoder"]["magnet_hole_d"] / 2):
            errs.append("DXF is missing magnet hole K%d at %.3f,%.3f" % (k["idx"] + 1, k["x"], k["y"]))
    for mh in m["board"]["mount_holes"]:
        if not has(mh[0], mh[1], m["board"]["mount_hole_d"] / 2):
            errs.append("DXF is missing a mounting hole at %s" % (mh,))
    for j in model["jacks"]:
        if not has(j["x"], j["y"], model["jack_hole_d"] / 2):
            errs.append("DXF is missing the %s jack hole at %.3f,%.3f"
                        % (j["ref"], j["x"], j["y"]))

    # pitch re-measure straight off the knob list
    xs = sorted({k["x"] for k in model["knobs"]})
    for i in range(len(xs) - 1):
        if abs((xs[i + 1] - xs[i]) - m["encoder"]["pitch"]) > 1e-6:
            errs.append("encoder column pitch is %.4f, expected %.4f" % (xs[i + 1] - xs[i], m["encoder"]["pitch"]))

    # KiCad file: counts and net sanity
    with open(PCB_PATH, "r", encoding="utf-8") as fh:
        pcb = fh.read()
    if pcb.count("QESSEQ16:SK6812MINI-E") != 50:
        errs.append("kicad_pcb does not hold 50 LEDs")
    if pcb.count("QESSEQ16:ELECTRODE") != 42:
        errs.append("kicad_pcb does not hold 42 electrodes")
    if pcb.count("QESSEQ16:HDR-1x12-2.54") != 4:
        errs.append("kicad_pcb does not hold 4 MPR121 headers")
    if pcb.count("QESSEQ16:HDR-1x3-2.54") != 1:
        errs.append("kicad_pcb does not hold the 1x3 LED header")
    if pcb.count("QESSEQ16:MAGPAD-D%.1f" % model["magnet_pad_d"]) != len(model["magnet_pads"]):
        errs.append("kicad_pcb does not hold %d magnet rings" % len(model["magnet_pads"]))
    for mp in model["magnet_pads"]:
        if "\"%s\"" % mp["net"] not in pcb:
            errs.append("kicad_pcb is missing the %s net" % mp["net"])
    if pcb.count("(layer \"Edge.Cuts\")") < 20:
        errs.append("kicad_pcb edge cuts look incomplete")
    for j in model["jacks"]:
        if pcb.count("(center %.4f %.4f)" % (j["x"], m["board"]["h"] - j["y"])) < 1:
            errs.append("kicad_pcb is missing the %s jack hole" % j["ref"])
    for n in ("5V", "GND", "LED_DIN"):
        if "\"%s\"" % n not in pcb:
            errs.append("kicad_pcb is missing the %s net" % n)
    if '(layer "F.Mask" (type "Top Solder Mask") (color "Black"))' not in pcb:
        errs.append("kicad_pcb does not set the black front solder mask")

    return errs


def main():
    m = load()
    model = build(m)
    model["led_aperture"] = (m["led"]["aperture"]["w"], m["led"]["aperture"]["h"])

    if len(sys.argv) > 1 and sys.argv[1] == "verify":
        errs = verify()
        if errs:
            print("VERIFY FAILED")
            for e in errs:
                print("  - " + e)
            return 1
        print("verify: DXF holes and KiCad contents match mech.json")
        return 0

    errs, notes = validate(m, model)
    if errs:
        print("mech.json is not usable:")
        for e in errs:
            print("  - " + e)
        return 1

    write_dxf(model, DXF_PATH)
    write_pdf(model, PDF_PATH)
    write_kicad(model, PCB_PATH)
    write_project(PRO_PATH)
    write_csv(model, CSV_PATH)

    print("QESSEQ16 carrier PCB 1")
    print("  board      %.3f x %.3f mm, R%.1f, %.1f mm, %d layers"
          % (m["board"]["w"], m["board"]["h"], m["board"]["corner_r"],
             m["board"]["thickness"], m["board"]["layers"]))
    print("  encoders   %d x %d @ %.3f mm pitch, magnet holes %.1f mm"
          % (m["encoder"]["cols"], m["encoder"]["rows"], m["encoder"]["pitch"],
             m["encoder"]["magnet_hole_d"]))
    print("  electrodes %d (functions 0..41)  LEDs %d  headers %d"
          % (len(model["pads"]), len(model["leds"]), len(model["headers"]) + 1))
    print("  jack holes %d x D%.1f mm at y %.1f: %s"
          % (len(model["jacks"]), model["jack_hole_d"], m["jacks"]["y"],
             ", ".join("%s %.3f" % (j["ref"], j["x"]) for j in model["jacks"])))
    for row in model_pad_rows(model):
        print("    row " + row)
    print("  kLedForPad[48] = %s" % ", ".join(str(v) for v in led_table(model)))
    for n in notes:
        print("  note: " + n)
    for f in (PDF_PATH, DXF_PATH, PCB_PATH, PRO_PATH, CSV_PATH):
        print("  wrote %s (%d bytes)" % (os.path.basename(f), os.path.getsize(f)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
