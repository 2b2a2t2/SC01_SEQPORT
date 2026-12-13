#!/usr/bin/env python3
"""QESSEQ16 carrier PCB 1 (front panel) - generator.

Reads mech.json, the single source of truth, and writes four artefacts:

  fitcheck-1to1.pdf            1:1 print sheet with a 100.000 mm calibration bar
  QESSEQ16-Carrier.dxf         outline, magnet holes, apertures, reference circles
  QESSEQ16-Carrier.kicad_pcb   placed board: Edge.Cuts, footprints, nets
  placement.csv               refdes, side, X/Y from bottom-left, rotation

Usage:
  python3 gen_carrier.py            # validate mech.json, write every artefact
  python3 gen_carrier.py noroute    # same files, no electrode traces (check the pin table)
  python3 gen_carrier.py verify     # re-read the artefacts and cross-check them
  python3 gen_carrier.py plot       # flat 2D plot of In1.Cu into plot-back-copper.png

No third-party modules: the PDF, DXF and KiCad files are written directly.
"""

from __future__ import annotations

import csv
import heapq
import json
import math
import os
import re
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

    # LED support parts: a 100 nF cap above every LED and one series resistor
    # in the data line at J5. Both live on the back side.
    sup = m.get("led_support", {})
    caps = []
    if sup.get("cap"):
        kap = sup["cap"]
        for led in leds:
            o = kap.get("knob", {}) if led["kind"] == "knob" else kap
            caps.append(
                {
                    "ref": "C%d" % (len(caps) + 1),
                    "x": round(led["x"] + float(o.get("dx", 0.0)), 4),
                    "y": round(led["y"] + float(o.get("dy", 0.0)), 4),
                    "led": led["idx"],
                }
            )
    # one via per electrode, on its 6 o'clock edge: the back trace leaves downwards
    ev = m.get("electrode_via", {})
    vias = []
    if ev:
        for p in pads:
            vias.append({"pad": p["pad"], "x": p["x"],
                         "y": round(p["y"] - float(ev["offset"]), 4),
                         "net": "E%d" % p["pad"]})

    res = None
    if sup.get("res"):
        r = sup["res"]
        res = {
            "ref": r.get("ref", "R1"),
            "value": r["value"],
            "x": float(r["x"]),
            "y": float(r["y"]),
            "rot": float(r.get("rot", 0.0)),
            "nets": list(r["nets"]),
        }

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
                "pin_pads": [None] * hd["pins"],
            }
        )

    # pad -> header pin. mech.json names the content of every pin, so the mapping
    # is explicit: pin (j, i) is the pad with rank 12 * j + i. A pin is written as
    #   "S1"      the panel name of the electrode (FUNCTION_NAMES)
    #   "E12"     the electrode reference on the sheets and in placement.csv
    #   12        the same electrode as a bare number
    #   null      a spare pin (no electrode)
    # Without a pin_functions block the electrodes are ranked by x (top row first
    # on a tie), so every header serves the 12 nearest ones.
    names = hd.get("pin_functions")
    if names:
        fn_of = {n: i for i, n in enumerate(FUNCTION_NAMES)}
        rank = {}
        for j, want in enumerate(names):
            for i, name in enumerate(want):
                where = "J%d pin %d" % (j + 1, i + 1)
                if name is None:
                    continue
                if isinstance(name, bool):
                    raise SystemExit("mech.json: %r on %s is not an electrode"
                                     % (name, where))
                if isinstance(name, int):
                    pad = name - 1
                elif isinstance(name, str) and name[:1] in "Ee" and name[1:].isdigit():
                    pad = int(name[1:]) - 1
                elif name in fn_of:
                    pad = by_fn[fn_of[name]]["pad"]
                else:
                    raise SystemExit("mech.json: unknown electrode or function %r on %s"
                                     % (name, where))
                if not 0 <= pad < len(pads):
                    raise SystemExit("mech.json: electrode %r on %s does not exist"
                                     % (name, where))
                if pad in rank:
                    raise SystemExit("mech.json: electrode E%d sits on two header pins"
                                     % (pad + 1))
                rank[pad] = j * hd["pins"] + i
        for p in pads:
            if p["pad"] not in rank:
                raise SystemExit("mech.json: electrode E%d (%s) has no header pin"
                                 % (p["pad"] + 1, FUNCTION_NAMES[p["fn"]]))
    else:
        order = sorted(pads, key=lambda q: (q["x"], -q["y"]))
        rank = {p["pad"]: i for i, p in enumerate(order)}
    for p in pads:
        k = rank[p["pad"]]
        headers[k // 12]["pin_pads"][k % 12] = p["pad"]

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
        "led_support": sup,
        "caps": caps,
        "res": res,
        "electrode_via": ev,
        "vias": vias,
        "route": m.get("electrode_route", {}),
        "headers": headers,
        "pad_rank": rank,
        "magnet_pads": magnet_pads,
        "magnet_pad_d": mag_d,
        "led_header": m["led_header"],
        "jacks": [{"ref": "J%d" % (i + 7), "x": float(x), "y": float(m["jacks"]["y"])}
                  for i, x in enumerate(m["jacks"]["x"])],
        "jack_hole_d": float(m["jacks"]["hole_d"]),
    }


ROUTE_WIDTH = 0.15      # fallback when mech.json has no electrode_route block
ROUTE_GRID = 0.1
ROUTE_PAD = 0.375       # 0.075 half width + 0.2 clearance + one grid cell
ROUTE_HALO = 3          # cells kept clear around a trace: 0.25 mm copper gap


def route_electrodes(m, model):
    """Route each electrode's 6 o'clock via to its J1..J4 pin (traces go on In1).

    Shortest path on a ROUTE_GRID grid. Every obstacle is padded by ROUTE_PAD, and
    every finished trace is padded the same way, so two parallel traces keep at
    least 0.45 mm of copper gap. A trace may run under any electrode: those pads
    are front-side copper and the traces are on the back. Out of bounds are only
    the back-side parts (LED pads and cut-outs, capacitors, header pads) and every
    electrode via, because a trace over a via of another net is a short.
    Nets are routed longest first, because they need the most room.
    """
    W = float(model["board"]["w"])
    H = float(model["board"]["h"])
    rt = model.get("route", {})
    tw = float(rt.get("width", ROUTE_WIDTH))
    g = float(rt.get("grid", ROUTE_GRID))
    pad = float(rt.get("clearance", 0.2)) + tw / 2.0 + g / 2.0
    pitch = float(m["headers"]["pitch"])
    nx = int(math.floor(W / g))
    ny = int(math.floor(H / g))
    N = nx * ny
    base = bytearray(N)

    def cell(ix, iy):
        return iy * nx + ix

    def box(arr, x0, y0, x1, y1, val=1):
        i0 = max(0, int(math.floor(x0 / g)))
        i1 = min(nx - 1, int(math.ceil(x1 / g)))
        j0 = max(0, int(math.floor(y0 / g)))
        j1 = min(ny - 1, int(math.ceil(y1 / g)))
        for iy in range(j0, j1 + 1):
            row = iy * nx
            for ix in range(i0, i1 + 1):
                arr[row + ix] = val

    def disc_cells(cx, cy, r):
        out = []
        rr = r * r
        i0 = max(0, int(math.floor((cx - r) / g)))
        i1 = min(nx - 1, int(math.ceil((cx + r) / g)))
        j0 = max(0, int(math.floor((cy - r) / g)))
        j1 = min(ny - 1, int(math.ceil((cy + r) / g)))
        for iy in range(j0, j1 + 1):
            dy = iy * g - cy
            dy2 = dy * dy
            if dy2 > rr:
                continue
            row = iy * nx
            for ix in range(i0, i1 + 1):
                dx = ix * g - cx
                if dx * dx + dy2 <= rr:
                    out.append(row + ix)
        return out

    def disc(arr, cx, cy, r, val=1):
        for q in disc_cells(cx, cy, r):
            arr[q] = val

    def box_cells(x0, y0, x1, y1):
        out = []
        i0 = max(0, int(math.floor(x0 / g)))
        i1 = min(nx - 1, int(math.ceil(x1 / g)))
        j0 = max(0, int(math.floor(y0 / g)))
        j1 = min(ny - 1, int(math.ceil(y1 / g)))
        for iy in range(j0, j1 + 1):
            row = iy * nx
            for ix in range(i0, i1 + 1):
                out.append(row + ix)
        return out

    # board outline, including the four 3 mm corner arcs
    cr = float(m["board"]["corner_r"])
    corners = ((cr, cr), (W - cr, cr), (cr, H - cr), (W - cr, H - cr))
    for iy in range(ny):
        y = iy * g
        row = iy * nx
        for ix in range(nx):
            x = ix * g
            if x < pad or x > W - pad or y < pad or y > H - pad:
                base[row + ix] = 1
                continue
            for cx, cy in corners:
                if (abs(x - cx) < cr and abs(y - cy) < cr
                        and math.hypot(x - cx, y - cy) > cr - pad):
                    base[row + ix] = 1
                    break

    # Nothing has to go higher than the top electrode row: the display window,
    # the knobs and the jacks all sit above it. Closing the grid there makes the
    # search 2.6 times smaller and keeps it away from copper it never needs.
    box(base, 0.0, 41.5, W, H)

    ap = m["display"]["aperture"]
    box(base, ap["x"] - pad, ap["y"] - pad,
        ap["x"] + ap["w"] + pad, ap["y"] + ap["h"] + pad)

    for j in model["jacks"]:
        disc(base, j["x"], j["y"], model["jack_hole_d"] / 2 + pad)
    for mh in m["board"]["mount_holes"]:
        disc(base, mh[0], mh[1], m["board"]["mount_hole_d"] / 2 + pad)
    for mp in model["magnet_pads"]:
        disc(base, mp["x"], mp["y"], model["magnet_pad_d"] / 2 + pad)

    aw, ah = model["led_aperture"]
    lp = model["led"]["pad"]
    for led in model["leds"]:
        box(base, led["x"] - aw / 2 - pad, led["y"] - ah / 2 - pad,
            led["x"] + aw / 2 + pad, led["y"] + ah / 2 + pad)
        for sy in (1, -1):
            for sx in (1, -1):
                px = led["x"] + sx * lp["dx"]
                py = led["y"] + sy * lp["dy"]
                box(base, px - lp["w"] / 2 - pad, py - lp["h"] / 2 - pad,
                    px + lp["w"] / 2 + pad, py + lp["h"] / 2 + pad)

    sup = model.get("led_support", {})
    cp = sup.get("cap", {}).get("pad", {"w": 0.95, "h": 1.0, "dx": 0.7875})
    rp = sup.get("res", {}).get("pad", cp)
    for c in model["caps"]:
        for sx in (-1, 1):
            px = c["x"] + sx * cp["dx"]
            box(base, px - cp["w"] / 2 - pad, c["y"] - cp["h"] / 2 - pad,
                px + cp["w"] / 2 + pad, c["y"] + cp["h"] / 2 + pad)
    if model["res"]:
        r = model["res"]
        for sx in (-1, 1):
            px = r["x"] + sx * rp["dx"]
            box(base, px - rp["w"] / 2 - pad, r["y"] - rp["h"] / 2 - pad,
                px + rp["w"] / 2 + pad, r["y"] + rp["h"] / 2 + pad)

    pre = bytes(base)      # everything except the headers and the electrodes

    # header pads: remember the cells that belong to one pin only, so the router can
    # open a way into that pad without touching a neighbour or an electrode. The
    # box keeps only the clearance plus half a trace, no extra grid cell: at 2.54
    # pitch that leaves a 0.29 mm slot between two pads, wide enough for the
    # 0.15 mm trace with 0.27 mm to spare on both sides. Every pin is then reached
    # from either side, not only from the one narrow column above it.
    hpad = float(rt.get("clearance", 0.2)) + tw / 2.0
    hdr = {}
    for hj, hd in enumerate(model["headers"]):
        for i in range(hd["pins"]):
            px = hd["first_x"] + i * pitch
            cells = box_cells(px - 0.85 - hpad, hd["y"] - 1.2 - hpad,
                              px + 0.85 + hpad, hd["y"] + 1.2 + hpad)
            hdr[(hj, i)] = [q for q in cells if not pre[q]]
            for q in cells:
                base[q] = 1
    lh = m["led_header"]
    for i in range(len(lh["pins"])):
        py = float(lh["y"]) + (i - 1) * pitch
        box(base, float(lh["x"]) - 1.2 - pad, py - 0.85 - pad,
            float(lh["x"]) + 1.2 + pad, py + 0.85 + pad)

    # Electrodes do not block the router: their copper is on the front and the
    # traces are on the back, so a trace may run under any pad. Block only the
    # electrode vias, since a trace over another net's via pad is a short. Cells
    # that an LED pad, a cut-out or a capacitor already blocks stay blocked.
    ev = m.get("electrode_via", {})
    evia = {}
    vmask = bytearray(N)    # anything a via owns, with its clearance
    if ev:
        vr = float(ev.get("dia", 0.6)) / 2 + pad
        voff = float(ev["offset"])
        for p in model["pads"]:
            cells = disc_cells(p["x"], p["y"] - voff, vr)
            evia[p["pad"]] = [q for q in cells if not base[q]]
            for q in cells:
                vmask[q] = 1
                base[q] = 1

    # way into each pin: the pad copper itself, which is this net's own copper, plus
    # a 0.6 mm column from below the pad to the band above it. The pad opens the
    # side entry through the slot between two pins; the column is what is left of
    # the only other way in, where no via, LED or other pin blocks it.
    way = {}
    for hj, hd in enumerate(model["headers"]):
        for i in range(hd["pins"]):
            px = hd["first_x"] + i * pitch
            own = {q for q in hdr[(hj, i)] if not vmask[q]}
            way[(hj, i)] = sorted(own | {q for q in box_cells(px - 0.3, hd["y"] - 1.9,
                                                             px + 0.3, hd["y"] + 2.1)
                                         if not base[q]})



    # The pin strip: the band of the header pads themselves, where the only room
    # is one 0.6 mm column into one pin. A trace that moves sideways there shuts a
    # pin, so the router pays a lot for it. Below the pads and above them is open
    # board: a trace may come under the pads from a gap between two headers and
    # rise into its pin, or drop in from the top. Those ways stay cheap.
    pinzone = bytearray(N)
    for hd in model["headers"]:
        box(pinzone, hd["first_x"] - 0.6, 0.0,
            hd["first_x"] + (hd["pins"] - 1) * pitch + 0.6, 5.6)

    # right angles only: two 45 deg traces can come closer than a square halo
    # guarantees, and a square grid cannot check the diagonal gap
    moves = ((1, 0), (-1, 0), (0, 1), (0, -1))

    # occ[cell] = how many traces cover it: path cells plus the ROUTE_HALO around
    # them, so a legal board never has a cell above 1 and two traces keep 0.25 mm
    # of copper. A trace is ripped by clearing exactly the cells it covers, so
    # the count always tells the truth, even halfway through a negotiation.
    occ = bytearray(N)
    own = [-1] * N          # which trace (pad + 1) sits on a cell
    routes = {}             # pad + 1 -> record: pad, net, segs, path, cover
    job_of = {}             # pad + 1 -> the job that owns that net

    def astar(stat, s, t, soft=0, hist=None, limit=1500000, tpx=None):
        """Shortest right-angle path from s to t over the cells stat leaves open.

        soft 0 cannot touch another trace. A positive soft is what one cell of
        another trace costs, and hist adds what a cell that has clashed before
        costs, so repeated passes push the traffic toward the empty rows.
        tpx is the x of this net's own header pin. Below y 5.6 the only room is
        the 0.6 mm column into one pin, so a sideways move that far down shuts a
        pin for good. Such a cell costs a lot: a trace runs sideways in the open
        rows and drops into its own column from the top.
        """
        if stat[s] or stat[t] or (soft <= 0 and (occ[s] or occ[t])):
            return None
        far = 1 << 30
        gs = [far] * N
        came = [-1] * N
        gs[s] = 0
        done = bytearray(N)
        tx, ty = t % nx, t // nx
        heap = [(0, 0, s, -1)]
        n = 0
        while heap:
            _, _, cur, cd = heapq.heappop(heap)
            if done[cur]:
                continue
            done[cur] = 1
            n += 1
            if n > limit:
                return None
            if cur == t:
                break
            cx, cy = cur % nx, cur // nx
            cg = gs[cur]
            for di, (dx, dy) in enumerate(moves):
                x2, y2 = cx + dx, cy + dy
                if x2 < 0 or y2 < 0 or x2 >= nx or y2 >= ny:
                    continue
                nb = y2 * nx + x2
                if stat[nb] or done[nb]:
                    continue
                step = 10
                if occ[nb]:
                    if soft <= 0:
                        continue
                    step += soft
                if (tpx is not None and pinzone[nb] and 2.05 <= y2 * g < 4.98
                        and abs(x2 * g - tpx) > 1.2):
                    step += 140
                if hist is not None and hist[nb]:
                    step += 6 * hist[nb]
                if cd >= 0 and di != cd:
                    step += 3
                ng = cg + step
                if ng < gs[nb]:
                    gs[nb] = ng
                    came[nb] = cur
                    h = abs(x2 - tx) + abs(y2 - ty)
                    heapq.heappush(heap, (ng + 10 * h, n, nb, di))
        if t != s and came[t] < 0:
            return None
        path = [t]
        while path[-1] != s:
            path.append(came[path[-1]])
        path.reverse()
        return path

    def merge(pts):
        out = [pts[0]]
        for p in pts[1:]:
            if len(out) >= 2:
                a0, a1 = out[-2], out[-1]
                if (round(p[0] - a1[0], 6) == round(a1[0] - a0[0], 6)
                        and round(p[1] - a1[1], 6) == round(a1[1] - a0[1], 6)):
                    out[-1] = p
                    continue
            out.append(p)
        return out

    jobs = []
    for v in model["vias"]:
        p = int(v["pad"])
        k = model["pad_rank"][p]
        hd = model["headers"][k // 12]
        jobs.append((v, hd["first_x"] + (k % 12) * pitch, hd["y"], k // 12, k % 12))

    job_of.update({int(v["pad"]) + 1: (v, gx, gy, hj, ipin)
                   for v, gx, gy, hj, ipin in jobs})

    def endpoints(job):
        v, gx, gy, hj, ipin = job
        return (cell(int(round(v["x"] / g)), int(round(v["y"] / g))),
                cell(int(round(gx / g)), int(round(gy / g))))

    def stat_for(v, hj, ipin):
        """Board obstacles, minus this net's own via and its own way into the pin."""
        stat = bytearray(base)
        for q in evia.get(int(v["pad"]), ()):
            stat[q] = 0
        for q in way[(hj, ipin)]:
            stat[q] = 0
        return stat

    def cover(path):
        """The cells a finished trace holds: its path cells and the halo around them.

        Once each, so the count holds the number of traces on a cell, not the
        number of ways the halo reached it.
        """
        out = set()
        for q in path:
            iy, ix = q // nx, q % nx
            for ddy in range(-ROUTE_HALO, ROUTE_HALO + 1):
                jy = iy + ddy
                if not (0 <= jy < ny):
                    continue
                row = jy * nx
                for ddx in range(-ROUTE_HALO, ROUTE_HALO + 1):
                    jx = ix + ddx
                    if 0 <= jx < nx:
                        out.add(row + jx)
        return list(out)

    def find(job, soft=0, hist=None):
        """The path this net would take, without keeping it."""
        v, gx, gy, hj, ipin = job
        s, t = endpoints(job)
        return astar(stat_for(v, hj, ipin), s, t, soft, hist, tpx=gx)

    if os.environ.get("ROUTE_SOLO"):
        for job in jobs:
            p = find(job)
            print("solo E%-2d J%d pin %2d  %s"
                  % (int(job[0]["pad"]), job[3] + 1, job[4] + 1,
                     "%d cells" % len(p) if p else "NO PATH"))
        raise SystemExit(0)

    def commit(job, path):
        """Turn a grid path into board segments and hold the cells it covers."""
        v, gx, gy, hj, ipin = job
        tag = int(v["pad"]) + 1
        pts = [(ix * g, iy * g) for iy, ix in ((q // nx, q % nx) for q in path)]
        pts[0] = (v["x"], v["y"])
        pts[-1] = (gx, gy)
        pts = merge(pts)
        rec = {"pad": int(v["pad"]), "net": v["net"],
               "segs": [(pts[i][0], pts[i][1], pts[i + 1][0], pts[i + 1][1])
                        for i in range(len(pts) - 1) if pts[i] != pts[i + 1]],
               "path": path, "cover": cover(path)}
        for q in rec["cover"]:
            if not occ[q]:
                own[q] = tag
            if occ[q] < 255:
                occ[q] += 1
        routes[tag] = rec
        return rec

    def rip(tag):
        rec = routes.pop(tag)
        for q in rec["cover"]:
            if occ[q]:
                occ[q] -= 1
            if own[q] == tag:
                own[q] = -1
        return rec

    def restore(rec):
        tag = int(rec["pad"]) + 1
        for q in rec["cover"]:
            if not occ[q]:
                own[q] = tag
            if occ[q] < 255:
                occ[q] += 1
        routes[tag] = rec

    def route(job, soft=0, hist=None):
        path = find(job, soft, hist)
        if path is None:
            if os.environ.get("ROUTE_DEBUG"):
                v, gx, gy, hj, ipin = job
                st = stat_for(v, hj, ipin)
                s, t = endpoints(job)
                print("    E%-2d J%d pin %2d  start blocked %d  target blocked %d"
                      "  occ %d/%d" % (v["pad"], hj + 1, ipin + 1,
                                       st[s], st[t], occ[s], occ[t]))
            return False
        commit(job, path)
        return True

    def plan(keys, soft=0, hist=None):
        """One greedy pass: every net in this order takes the shortest free path."""
        for tag in list(routes):
            rip(tag)
        return [job for job in keys if not route(job, soft, hist)]

    def span(t):
        return abs(t[0]["x"] - t[1])

    def clear_way(job, variant):
        """Rip up the nets in the way of this one, then put every one of them back.

        The cheapest path with other traces allowed says which nets stand in the
        way. Rip them up, route this net on clean space, then re-route them. If
        one cannot come back, restore the lot exactly as it was: a pass never
        leaves a trace missing or halfway moved.
        """
        path = find(job, soft=80)
        if path is None:
            return False
        s, t = endpoints(job)
        blockers = []
        for q in [s, t] + path:
            tg = own[q]
            if tg >= 0 and tg in routes and tg not in blockers:
                blockers.append(tg)
        if not blockers:
            return route(job)
        if len(blockers) > 6:
            return False                # too tangled here: another order will do
        held = [rip(tg) for tg in blockers]
        rest = [job_of[tg] for tg in blockers]
        order = [job] + rest if variant == 0 else sorted(rest, key=span) + [job]
        if all(route(j) for j in order):
            return True
        for tg in [int(job[0]["pad"]) + 1] + blockers:
            if tg in routes:
                rip(tg)
        for rec in held:
            restore(rec)
        return False

    # Greedy routing depends on the order and this netlist crosses itself, so try
    # several orders, rip up whatever blocks a net that has no path left, and keep
    # the pass that routes the most. A pass that routes all 42 wins outright.
    def chip_of(t):
        return model["pad_rank"][int(t[0]["pad"])] // 12

    def lean(t):              # how far left a net has to go
        return t[0]["x"] - t[1]

    seeds = (sorted(jobs, key=lambda t: span(t)),
             sorted(jobs, key=lambda t: -span(t)),
             sorted(jobs, key=lambda t: -lean(t)),
             sorted(jobs, key=lambda t: lean(t)),
             sorted(jobs, key=lambda t: (-t[0]["y"], t[0]["x"])),
             sorted(jobs, key=lambda t: (t[0]["y"], t[0]["x"])),
             sorted(jobs, key=lambda t: -t[0]["x"]),
             sorted(jobs, key=lambda t: t[0]["x"]),
             sorted(jobs, key=lambda t: -t[1]),
             sorted(jobs, key=lambda t: t[1]),
             sorted(jobs, key=lambda t: (chip_of(t), -span(t))),
             sorted(jobs, key=lambda t: model["pad_rank"][int(t[0]["pad"])]))

    def keep():
        return [dict(r) for r in routes.values()]

    def revert(recs):
        for tag in list(routes):
            rip(tag)
        for rec in recs:
            restore(rec)

    def solve(keys):
        """One order, then rip up whatever blocks a net that has no path left."""
        stuck = plan(keys)
        for rnd in range(10):
            if not stuck:
                break
            still = []
            for job in sorted(stuck, key=lambda j: -span(j)):
                if not clear_way(job, rnd % 2):
                    still.append(job)
            if len(still) == len(stuck):
                break                   # stuck on this order: try the next one
            stuck = still
        return stuck

    best = None             # (unrouted jobs, records) of the best pass so far
    failed = None
    for keys in seeds:
        failed = solve(keys)
        if not failed:
            break
        if best is None or len(failed) < len(best[0]):
            best = (failed, keep())

    if failed:
        revert(best[1])
        failed = best[0]

    # Last resort: when a net has no way left, take the whole neighbourhood
    # between its pad and its pin apart, route that net first, then put the
    # others back in the room that is left. A net that had no path is often free
    # once the six traces around it move a few millimetres.
    def bbox_of(job):
        v, gx, gy, hj, ipin = job
        return (min(v["x"], gx), min(v["y"], gy),
                max(v["x"], gx), max(v["y"], gy))

    def repair(job, margin, most, low=False):
        x0, y0, x1, y1 = bbox_of(job)
        x0, x1 = x0 - margin, x1 + margin
        y1 = y1 + margin
        y0 = 0.0 if low else y0 - margin
        victims = []
        for tag, rec in routes.items():
            for q in rec["path"]:
                if x0 <= (q % nx) * g <= x1 and y0 <= (q // nx) * g <= y1:
                    victims.append(tag)
                    break
        if len(victims) > most:
            return False                 # too much to take apart at once
        others = [job_of[tg] for tg in victims]
        snap = dict(routes)
        for order in ([job] + sorted(others, key=lambda j: -span(j)),
                      [job] + sorted(others, key=lambda j: span(j)),
                      sorted(others, key=lambda j: -span(j)) + [job]):
            for tg in list(routes):
                rip(tg)
            for tag, rec in snap.items():
                restore(rec)
            for tg in victims:
                rip(tg)
            if all(route(j) for j in order):
                return True
        for tg in list(routes):
            rip(tg)
        for tag, rec in snap.items():
            restore(rec)
        return False

    for _ in range(6):
        if not failed:
            break
        still = [j for j in failed
                 if not (repair(j, 1.0, 10) or repair(j, 2.5, 16, True))]
        if len(still) == len(failed):
            break
        failed = still

    # Still shut out: the order of a whole pass is what decides it, so run the
    # pass again with one of those nets first and keep the result if it is better.
    for rnd in range(2):
        if not failed:
            break
        order = seeds[rnd * 2]
        for job in sorted(failed, key=lambda j: -span(j)):
            if not any(j is job for j in failed):
                continue
            held = keep()
            trial = solve([job] + [j for j in order if j is not job])
            if len(trial) < len(failed):
                failed = trial
                if not failed:
                    break
            else:
                revert(held)

    for _ in range(4):
        if not failed:
            break
        still = [j for j in failed
                 if not (repair(j, 1.0, 10) or repair(j, 2.5, 16, True))]
        if len(still) == len(failed):
            break
        failed = still

    # Negotiated congestion. A trace may cross another while the board settles,
    # at a price that grows on every cell two traces share, and a cell that was
    # fought over in an earlier round costs more still. After a few rounds the
    # price alone decides who gets a cell, so the board comes out legal and every
    # net has a path. If it does not settle, the board before this phase stands.
    if failed:
        held = keep()
        hist = bytearray(N)
        price = 0
        hot = set()              # net tags that clashed in the last round
        print("    before negotiation: %d of %d routed"
              % (len(jobs) - len(failed), len(jobs)), flush=True)
        for rnd in range(12):
            price += 300
            fset = {int(j[0]["pad"]) for j in failed}
            # Nets with no path go first. Then the nets that clashed last round:
            # they get their preferred cells this time, so the net that has to
            # yield changes instead of being the same one every round. The rest
            # follow in an order that turns by one place per round.
            head = sorted([j for j in jobs if int(j[0]["pad"]) in fset],
                          key=lambda j: -span(j))
            hotj = sorted([j for j in jobs if int(j[0]["pad"]) + 1 in hot
                           and int(j[0]["pad"]) not in fset], key=lambda j: -span(j))
            rest = sorted([j for j in jobs if int(j[0]["pad"]) not in fset
                           and int(j[0]["pad"]) + 1 not in hot], key=lambda j: -span(j))
            if rest:
                k = rnd % len(rest)
                rest = rest[k:] + rest[:k]
            order = head + hotj + rest
            for job in order:
                tag = int(job[0]["pad"]) + 1
                if tag in routes:
                    rip(tag)
                path = find(job, soft=price, hist=hist)
                if path is None:
                    print("    negotiation round %d: E%d has no path"
                          % (rnd + 1, int(job[0]["pad"])))
                else:
                    commit(job, path)
            clash = [q for rec in routes.values() for q in rec["path"]
                     if occ[q] > 1]
            left = [j for j in jobs if int(j[0]["pad"]) + 1 not in routes]
            hot = {int(rec["pad"]) + 1 for rec in routes.values()
                   if any(occ[q] > 1 for q in rec["path"])}
            print("    negotiation round %d: %d clashes, %d nets left, %d nets hot"
                  % (rnd + 1, len(clash), len(left), len(hot)), flush=True)
            if not clash and not left:
                failed = []
                break
            for q in clash:
                if hist[q] < 60:
                    hist[q] += 1
        else:
            clash = [q for rec in routes.values() for q in rec["path"]
                     if occ[q] > 1]
            if clash:
                xs = [q % nx for q in clash]
                ys = [q // nx for q in clash]
                print("    pinch: %d shared cells, x %.2f..%.2f, y %.2f..%.2f, "
                      "nets %s" % (len(clash), min(xs) * g, max(xs) * g,
                                    min(ys) * g, max(ys) * g,
                                    " ".join("E%d" % (t - 1) for t in sorted(hot))))
            revert(held)         # it never settled: keep the legal board

    if os.environ.get("ROUTE_PNG"):
        import zlib, struct
        w, h = nx, ny
        img = bytearray(b"\xff" * (w * h * 3))

        def put(q, r, g, b):
            i = ((q % nx) + (ny - 1 - q // nx) * nx) * 3
            img[i], img[i + 1], img[i + 2] = r, g, b

        for q, v in enumerate(base):
            if v:
                put(q, 40, 40, 40)
        for rec in routes.values():
            for q in rec["path"]:
                put(q, 30, 120, 255)
        for q, v in enumerate(occ):
            if v > 1:
                put(q, 255, 0, 0)
        for v in model["vias"]:
            put(cell(int(round(v["x"] / g)), int(round(v["y"] / g))), 0, 200, 0)
        for hd in model["headers"]:
            for i in range(hd["pins"]):
                put(cell(int(round((hd["first_x"] + i * pitch) / g)),
                         int(round(hd["y"] / g))), 255, 220, 0)
        raw = bytearray()
        for y in range(h):
            raw.append(0)
            raw += img[y * w * 3:(y + 1) * w * 3]

        def chunk(t, d):
            return (struct.pack(">I", len(d)) + t + d
                    + struct.pack(">I", zlib.crc32(t + d) & 0xffffffff))

        with open(os.environ["ROUTE_PNG"], "wb") as fh:
            fh.write(b"\x89PNG\r\n\x1a\n"
                     + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
                     + chunk(b"IDAT", zlib.compress(bytes(raw), 6))
                     + chunk(b"IEND", b""))

    out = [{"pad": r["pad"], "net": r["net"], "segs": r["segs"]}
           for r in sorted(routes.values(), key=lambda r: r["pad"])]
    left = [job for job in jobs if int(job[0]["pad"]) + 1 not in routes]
    return out, ["E%d" % int(job[0]["pad"]) for job in left]


CONFIG_PATH = os.path.normpath(os.path.join(HERE, "..", "..", "QESSEQ16", "config_PCB.h"))


def config_text(model):
    """Firmware pin table: MPR121 pin -> panel pad and -> function index."""
    n = 12 * len(model["headers"])
    pad_at = [-1] * n
    fn_at = [-1] * n
    for p in model["pads"]:
        k = model["pad_rank"][p["pad"]]
        pad_at[k] = p["pad"]
        fn_at[k] = p["fn"]

    def rows(vals):
        out = []
        for chip in range(n // 12):
            chunk = vals[chip * 12:(chip + 1) * 12]
            body = "".join("%4d," % v for v in chunk)
            out.append("  %s  // J%d, pins 1..12\n" % (body, chip + 1))
        return "".join(out)

    return (
        "// config_PCB.h - carrier PCB 1 (top panel) electrode pin table.\n"
        "//\n"
        "// Generated by Hardware/top_PCB/gen_carrier.py from Hardware/top_PCB/mech.json.\n"
        "// Do not edit by hand: change mech.json and re-run the generator.\n"
        "//\n"
        "// mech.json (headers.pin_functions) fixes which electrode sits on which pin,\n"
        "// so this table only copies the panel fit. Channel n on chip c is pin\n"
        "// c * 12 + n, which indexes every table below.\n"
        "//\n"
        "//   kPcbPinPad[n]      panel pad number (net E<n>, LED D<n+1>), -1 = none\n"
        "//   kPcbPinFunction[n] function index for buttonNames()/group*(), -1 = none\n"
        "//   -1 in a pad row means J4's spare input: ground it on PCB 2.\n"
        "\n"
        "#pragma once\n\n"
        "#include <stdint.h>\n\n"
        "#define PCB_TOUCH_PINS %d\n"
        "#define PCB_TOUCH_USED %d\n\n"
        "// pin -> electrode pad on the panel\n"
        "static const int8_t kPcbPinPad[PCB_TOUCH_PINS] = {\n%s};\n\n"
        "// pin -> function index (what the firmware already calls a button)\n"
        "static const int8_t kPcbPinFunction[PCB_TOUCH_PINS] = {\n%s};\n"
        % (n, len(model["pads"]), rows(pad_at), rows(fn_at)))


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


def validate(m, model, check_route=True):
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
    by_fn = {p["fn"]: p for p in pads}
    # every electrode sits on one pin, and the spare pins are all at the end of J4
    flat = [q for hd in model["headers"] for q in hd["pin_pads"]]
    if sorted(q for q in flat if q is not None) != [q["pad"] for q in pads]:
        errs.append("header pins do not cover every electrode exactly once")
    spare = False
    for q in flat:
        if q is None:
            spare = True
        elif spare:
            errs.append("a used header pin sits after a spare pin (J4 pins 7..12 are the spares)")
            break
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

    leds_by_idx = {l["idx"]: l for l in model["leds"]}

    # LED support: a decoupling cap above every LED, one series resistor at J5
    sup = m.get("led_support", {})
    cp = sup.get("cap", {}).get("pad", {"w": 0.95, "h": 1.0, "dx": 0.7875})
    rp = sup.get("res", {}).get("pad", cp)
    c_reach = math.hypot(cp["dx"] + cp["w"] / 2.0, cp["h"] / 2.0)
    if not sup.get("cap") or not sup.get("res"):
        errs.append("led_support must hold both the per-LED cap and the series resistor")
    if len(model["caps"]) != len(model["leds"]):
        errs.append("expected %d LED caps, got %d" % (len(model["leds"]), len(model["caps"])))
    for c in model["caps"]:
        if not (c_reach + 0.5 < c["x"] < b["w"] - c_reach - 0.5
                and c_reach + 0.5 < c["y"] < b["h"] - c_reach - 0.5):
            errs.append("%s at %.2f,%.2f is too close to the board edge"
                        % (c["ref"], c["x"], c["y"]))
        for led in model["leds"]:
            gx = max(abs(c["x"] - led["x"]) - aw / 2.0 - (cp["dx"] + cp["w"] / 2.0), 0.0)
            gy = max(abs(c["y"] - led["y"]) - ah / 2.0 - cp["h"] / 2.0, 0.0)
            if math.hypot(gx, gy) < 0.2 - 1e-6:
                errs.append("%s at %.2f,%.2f is %.3f mm from the D%d cut-out, needs 0.2"
                            % (c["ref"], c["x"], c["y"], math.hypot(gx, gy), led["idx"] + 1))
        # the touch-pad cap sits behind its own electrode: all of its copper must
        # stay inside the electrode circle, and 0.2 mm clear of the LED cut-out and
        # the LED pads on the same layer
        led = leds_by_idx[c["led"]]
        if led["kind"] == "pad":
            p = by_fn[led["idx"]]
            dy = c["y"] - p["y"]
            far = math.hypot(cp["dx"] + cp["w"] / 2.0, abs(dy) + cp["h"] / 2.0)
            if far > p["od"] / 2.0 - 0.2:
                errs.append("%s at %.2f,%.2f reaches %.2f mm from the %d centre, electrode is %.2f"
                            % (c["ref"], c["x"], c["y"], far, p["pad"], p["od"] / 2.0))
            lp = m["led"]["pad"]
            gx = max((lp["dx"] - lp["w"] / 2.0) - (cp["dx"] + cp["w"] / 2.0), 0.0)
            gy = max(abs(dy) - cp["h"] / 2.0 - (lp["dy"] + lp["h"] / 2.0), 0.0)
            if math.hypot(gx, gy) < 0.2 - 1e-6:
                errs.append("%s at %.2f,%.2f is %.2f mm from the LED pads, needs 0.2"
                            % (c["ref"], c["x"], c["y"], math.hypot(gx, gy)))
        for mp in model["magnet_pads"]:
            if math.hypot(mp["x"] - c["x"], mp["y"] - c["y"]) < md + c_reach + 0.3:
                errs.append("%s at %.2f,%.2f hits the %s ring"
                            % (c["ref"], c["x"], c["y"], mp["ref"]))
        for mh in b["mount_holes"]:
            if math.hypot(mh[0] - c["x"], mh[1] - c["y"]) < c_reach + b["mount_hole_d"] / 2.0 + 0.3:
                errs.append("%s at %.2f,%.2f hits a board mounting hole" % (c["ref"], c["x"], c["y"]))
        for j in jks:
            if math.hypot(j["x"] - c["x"], j["y"] - c["y"]) < c_reach + jd / 2.0 + 0.5:
                errs.append("%s at %.2f,%.2f is too close to %s"
                            % (c["ref"], c["x"], c["y"], j["ref"]))
        for hd in model["headers"]:
            lo = hd["first_x"] - 0.85
            hi = hd["first_x"] + (hd["pins"] - 1) * m["headers"]["pitch"] + 0.85
            if lo - c_reach < c["x"] < hi + c_reach and abs(hd["y"] - c["y"]) < 1.2 + c_reach + 0.3:
                errs.append("%s at %.2f,%.2f touches %s" % (c["ref"], c["x"], c["y"], hd["ref"]))

    res = model["res"]
    if res:
        r_reach = math.hypot(rp["dx"] + rp["w"] / 2.0, rp["h"] / 2.0)
        if res["nets"] != ["LED_DIN", "LED0"]:
            errs.append("%s must sit between LED_DIN (J5 pin 2) and LED0 (DIN of D1)"
                        % res["ref"])
        if not (r_reach + 1.0 < res["x"] < b["w"] - r_reach - 1.0
                and r_reach + 1.0 < res["y"] < b["h"] - r_reach - 1.0):
            errs.append("%s at %.2f,%.2f is too close to the board edge"
                        % (res["ref"], res["x"], res["y"]))
        for p in pads:
            if math.hypot(p["x"] - res["x"], p["y"] - res["y"]) < p["od"] / 2.0 + r_reach + 0.2:
                errs.append("%s at %.2f,%.2f sits on electrode %d"
                            % (res["ref"], res["x"], res["y"], p["pad"]))
        for i in range(3):
            cx, cy = lh["x"], lh["y"] + (i - 1) * m["headers"]["pitch"]
            gx = max(abs(cx - res["x"]) - pw / 2.0, 0.0)
            gy = max(abs(cy - res["y"]) - ph / 2.0, 0.0)
            if math.hypot(gx, gy) < r_reach + 0.3:
                errs.append("%s at %.2f,%.2f is too close to J5 pin %d"
                            % (res["ref"], res["x"], res["y"], i + 1))

    # electrode vias: 6 o'clock, inside the pad copper, clear of the LED cut-out
    ev = m.get("electrode_via", {})
    if ev:
        vr = float(ev["dia"]) / 2.0
        if len(model["vias"]) != len(pads):
            errs.append("expected one via per electrode (%d), got %d"
                        % (len(pads), len(model["vias"])))
        for v in model["vias"]:
            p = seen[v["pad"]]
            gap = float(ev["offset"]) - vr - ah / 2.0
            if gap < 0.3:
                errs.append("via on pad %d is %.2f mm from the LED cut-out, needs 0.3"
                            % (v["pad"], gap))
            if float(ev["offset"]) + vr > p["od"] / 2.0 - 0.2:
                errs.append("via on pad %d pokes out of the electrode copper (%.2f > %.2f)"
                            % (v["pad"], float(ev["offset"]) + vr, p["od"] / 2.0 - 0.2))
            for hd in model["headers"]:
                lo = hd["first_x"] - 0.85
                hi = hd["first_x"] + (hd["pins"] - 1) * m["headers"]["pitch"] + 0.85
                if (lo - vr < v["x"] < hi + vr
                        and abs(hd["y"] - v["y"]) < 1.2 + vr + 0.2):
                    errs.append("via on pad %d is too close to %s" % (v["pad"], hd["ref"]))
            for mh in b["mount_holes"]:
                if math.hypot(mh[0] - v["x"], mh[1] - v["y"]) < vr + b["mount_hole_d"] / 2.0 + 0.3:
                    errs.append("via on pad %d hits a board mounting hole" % v["pad"])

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

    # the top row must sit on the seams of the middle row: a button cannot slide
    # onto a neighbour, and a black key must sit over its own two white keys
    rows_by_name = {r["name"]: r for r in m["pad_rows"]}
    if "T" in rows_by_name and "M" in rows_by_name:
        pitch = float(rows_by_name["M"]["pitch"])
        mid = {round(p["x"], 3): p["fn"] for p in pads if p["row"] == "M"}
        black = {37: (25, 26), 38: (26, 27), 39: (28, 29),
                 40: (29, 30), 41: (30, 31)}
        for p in pads:
            if p["row"] != "T":
                continue
            lo = mid.get(round(p["x"] - pitch / 2.0, 3))
            hi = mid.get(round(p["x"] + pitch / 2.0, 3))
            if lo is None or hi is None:
                errs.append("top-row button %s at x %.2f does not sit over a seam of row M"
                            % (FUNCTION_NAMES[p["fn"]], p["x"]))
            elif p["fn"] in black and (lo, hi) != black[p["fn"]]:
                errs.append("black key %s at x %.2f sits over %s|%s, not over %s|%s"
                            % (FUNCTION_NAMES[p["fn"]], p["x"],
                               FUNCTION_NAMES[lo], FUNCTION_NAMES[hi],
                               FUNCTION_NAMES[black[p["fn"]][0]],
                               FUNCTION_NAMES[black[p["fn"]][1]]))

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

    # every electrode must reach its pin: a net left unrouted is a dead button
    if "routes" in model and check_route:
        if model.get("route_fail"):
            errs.append("routing did not fit %d electrode nets: %s"
                        % (len(model["route_fail"]), " ".join(model["route_fail"])))
        if len(model["routes"]) != len(pads):
            errs.append("expected one trace per electrode (%d), routed %d"
                        % (len(pads), len(model["routes"])))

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
        dx.text("TEXT", hd["first_x"], hd["y"] + 2.0, 1.4, "%s %s" % (
            hd["ref"], " ".join("-" if q is None else str(q) for q in hd["pin_pads"])))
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
    ev = model.get("electrode_via", {})
    for pad in model["pads"]:
        p.circle(pad["x"], pad["y"], pad["od"] / 2, 0.25)
        name = FUNCTION_NAMES[pad["fn"]]
        p.text(pad["x"] - 0.55 * len(name), pad["y"] - 0.7, name, 2.0, 0.1)
        if ev:
            vy = pad["y"] - float(ev["offset"])
            p.circle(pad["x"], vy, float(ev["dia"]) / 2, 0.1, 0.7)
            p.line(pad["x"] - 0.6, vy, pad["x"] + 0.6, vy, 0.08, 0.7)
            p.line(pad["x"], vy - 0.6, pad["x"], vy + 0.6, 0.08, 0.7)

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
        p.text(hd["first_x"], hd["y"] + 1.7, "%s %s" % (
            hd["ref"], " ".join("-" if q is None else str(q) for q in hd["pin_pads"])), 1.0, 0.4)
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
        ("Touch vias", "%d x %.1f/%.1f at 6 o'clock"
         % (len(model["vias"]), float(model["electrode_via"]["dia"]),
            float(model["electrode_via"]["drill"]))) if model["vias"] else ("Touch vias", "0"),
        ("LEDs", "50 x SK6812MINI-E (C5149201)"),
        ("LED caps", "%d x 100 nF 0603, one per LED" % len(model["caps"])),
        ("LED data R", "%s %s 0603 at J5 pin 2"
         % (model["res"]["ref"], model["res"]["value"]) if model["res"] else "0"),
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
        (4, "In1.Cu", "signal"), (6, "In2.Cu", "signal"),
        (5, "F.SilkS", "user \"F.Silkscreen\""), (7, "B.SilkS", "user \"B.Silkscreen\""),
        (1, "F.Mask", "user"), (3, "B.Mask", "user"),
        (13, "F.Paste", "user"), (15, "B.Paste", "user"),
        (25, "Edge.Cuts", "user"), (31, "F.CrtYd", "user \"F.Courtyard\""),
        (29, "B.CrtYd", "user \"B.Courtyard\""), (35, "F.Fab", "user"), (33, "B.Fab", "user"),
    ):
        a("    (%d \"%s\" %s)" % (idx, name, kind))
    a("  )")
    # stackup: 4 copper layers and the solder mask / silk colours per side, so the
    # KiCad 3D view shows the board as it is ordered (front mask black). 1.6 mm
    # total = 4 x 0.035 copper + prepreg 0.1 + core 1.26 + prepreg 0.1
    mk = b.get("mask", {})
    sk = b.get("silk", {})
    cu = 0.035
    die = round(b["thickness"] - 4 * cu - 0.2, 3)
    a("  (setup (pad_to_mask_clearance 0) (allow_soldermask_bridges_in_footprints no)")
    a("    (stackup")
    a('      (layer "F.SilkS" (type "Top Silk Screen") (color "%s"))' % sk.get("front", "White"))
    a('      (layer "F.Paste" (type "Top Solder Paste"))')
    a('      (layer "F.Mask" (type "Top Solder Mask") (color "%s"))' % mk.get("front", "Black"))
    a('      (layer "F.Cu" (type "copper") (thickness %.3f))' % cu)
    a('      (layer "dielectric 1" (type "prepreg") (thickness 0.100) (material "FR4")'
      ' (epsilon_r 4.5) (loss_tangent 0.02))')
    a('      (layer "In1.Cu" (type "copper") (thickness %.3f))' % cu)
    a('      (layer "dielectric 2" (type "core") (thickness %.3f) (material "FR4")'
      ' (epsilon_r 4.5) (loss_tangent 0.02))' % die)
    a('      (layer "In2.Cu" (type "copper") (thickness %.3f))' % cu)
    a('      (layer "dielectric 3" (type "prepreg") (thickness 0.100) (material "FR4")'
      ' (epsilon_r 4.5) (loss_tangent 0.02))')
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
        for t in texts:
            prop, val, py, hidden = t[:4]
            fs = t[4] if len(t) > 4 else 1.0
            eff = "(effects (font (size %g %g) (thickness %g))" % (fs, fs, round(fs * 0.15, 3))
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
            # label under the LED: between the 6 o'clock via (top 2.6 below the LED)
            # and the cut-out (1.5 below), centred at 2.05 with 0.8 mm text, the board
            # minimum; the space above the LED stays free for the 100 nF cap
            texts=(("Reference", "D%d" % (led["idx"] + 1), 2.05, False, 0.8),
                   ("Value", "SK6812MINI-E", 0, True)),
        )

    # LED support: one 100 nF in 0603 above every LED, one 330R in the data line
    sup = model.get("led_support", {})

    def chip(ref, name, x, y, value, nets, pad, rot=0.0, text_y=0.0, hidden=True):
        footprint(
            ref, name, "B.Cu", x, y,
            [{"num": "%d" % (i + 1), "type": "smd", "shape": "rect",
              "x": (-1 if i == 0 else 1) * pad["dx"], "y": 0.0,
              "size": pad["w"], "size2": pad["h"],
              "layers": ["B.Cu", "B.Paste", "B.Mask"], "net": nets[i]} for i in range(2)],
            texts=(("Reference", ref, text_y, hidden), ("Value", value, 0.0, True)),
            rot=rot,
        )

    if sup.get("cap"):
        for c in model["caps"]:
            chip(c["ref"], sup["cap"]["footprint"], c["x"], c["y"], sup["cap"]["value"],
                 ["5V", "GND"], sup["cap"]["pad"])
    if model["res"]:
        r = model["res"]
        chip(r["ref"], sup["res"]["footprint"], r["x"], r["y"], r["value"],
             r["nets"], sup["res"]["pad"], rot=r["rot"], text_y=-1.9, hidden=False)

    # electrode vias: one per touch pad, 6 o'clock, so the trace can run on the back
    ev = model.get("electrode_via", {})
    for v in model["vias"]:
        a("  (via (at %.4f %.4f) (size %.3f) (drill %.3f) (layers \"F.Cu\" \"B.Cu\") (net %d) (uuid \"%s\"))"
          % (v["x"], ky(v["y"]), float(ev["dia"]), float(ev["drill"]),
             code[v["net"]], uid("via", v["pad"])))

    # electrode traces run on In1, so B.Cu stays free for the LED power and the
    # data chain. A drop via 1.6 mm before the J1..J4 pin and a 0.15 mm B.Cu
    # stub join each trace to its pin.
    rw = float(model.get("route", {}).get("width", ROUTE_WIDTH))
    drops = []
    for rt in model.get("routes", []):
        for (x1, y1, x2, y2) in rt["segs"]:
            a("  (segment (start %.4f %.4f) (end %.4f %.4f) (width %.2f) (layer \"In1.Cu\") (net %d) (uuid \"%s\"))"
              % (x1, ky(y1), x2, ky(y2), rw, code[rt["net"]],
                 uid("seg", rt["net"], x1, y1, x2, y2)))
        segs = rt["segs"]
        if not segs:
            continue
        ex, ey = segs[-1][2], segs[-1][3]
        rem = 1.6
        vx, vy = ex, ey
        for (x1, y1, x2, y2) in reversed(segs):
            L = math.hypot(x2 - x1, y2 - y1)
            if L < 1e-9:
                continue
            if L >= rem:
                vx = x2 - (x2 - x1) / L * rem
                vy = y2 - (y2 - y1) / L * rem
                break
            rem -= L
            vx, vy = x1, y1
        drops.append((rt["net"], vx, vy, ex, ey))
    for (net, vx, vy, ex, ey) in drops:
        a("  (via (at %.4f %.4f) (size 0.600) (drill 0.300) (layers \"F.Cu\" \"B.Cu\") (net %d) (uuid \"%s\"))"
          % (vx, ky(vy), code[net], uid("drop", net, vx, vy)))
        a("  (segment (start %.4f %.4f) (end %.4f %.4f) (width %.2f) (layer \"B.Cu\") (net %d) (uuid \"%s\"))"
          % (vx, ky(vy), ex, ky(ey), rw, code[net], uid("stub", net, vx, vy)))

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
            padnum = hd["pin_pads"][i]
            # J4 pins 7..12 have no electrode: they stay unconnected here and are
            # grounded on PCB 2, which is where the MPR121 inputs actually live
            net = None if padnum is None else "E%d" % padnum
            pins.append({"num": "1" if i == 0 else str(i + 1), "type": "smd", "shape": "roundrect",
                         "x": x, "y": 0.0, "size": 1.7, "size2": 2.4,
                         "layers": ["B.Cu", "B.Paste", "B.Mask"], "net": net})
        footprint(hd["ref"], "HDR-1x%d-2.54" % hd["pins"], "B.Cu", hd["x"], hd["y"], pins,
                  texts=(("Reference", hd["ref"], 0, True), ("Value", "1x%d" % hd["pins"], 0, True)))

    lh = model["led_header"]
    lh_nets = ["5V", "LED_DIN", "GND"]   # LED_DIN -> R1 -> LED0 = DIN of the first LED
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
    sup = model.get("led_support", {})
    for c in model["caps"]:
        rows.append((c["ref"], sup["cap"]["value"], sup["cap"]["footprint"],
                     "back", c["x"], c["y"], 0))
    if model["res"]:
        rs = model["res"]
        rows.append((rs["ref"], rs["value"], sup["res"]["footprint"],
                     "back", rs["x"], rs["y"], "%g" % rs["rot"]))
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
# flat 2D plot of B.Cu
# --------------------------------------------------------------------------- #

PLOT_PATH = os.path.join(HERE, "plot-back-copper.png")


def write_png(path, w, h, rgb):
    import struct
    import zlib
    raw = bytearray()
    for y in range(h):
        raw.append(0)                      # filter 0 (none) per row
        raw += rgb[y * w * 3:(y + 1) * w * 3]

    def chunk(tag, data):
        return (struct.pack(">I", len(data)) + tag + data
                + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF))

    with open(path, "wb") as fh:
        fh.write(b"\x89PNG\r\n\x1a\n")
        fh.write(chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)))
        fh.write(chunk(b"IDAT", zlib.compress(bytes(raw), 9)))
        fh.write(chunk(b"IEND", b""))


def plot_back_copper(scale=20):
    """Flat plot of the B.Cu layer: every electrode trace as a plain line.

    The 3D render hides a 0.15 mm trace under the green mask, so this draws the
    routed copper on white: traces, vias, the pads that sit on B.Cu, and the
    board outline. Reads the .kicad_pcb, so it shows the traces as they are.
    """
    m = load()
    with open(PCB_PATH, "r", encoding="utf-8") as fh:
        pcb = fh.read()
    W, H = m["board"]["w"], m["board"]["h"]
    margin = 2.0
    px, py = int((W + 2 * margin) * scale), int((H + 2 * margin) * scale)
    img = bytearray(b"\xff" * (px * py * 3))
    CU, EDGE, WHITE = (43, 108, 176), (200, 200, 200), (255, 255, 255)

    def blend(x, y, col, cov):
        if x < 0 or y < 0 or x >= px or y >= py or cov <= 0.0:
            return
        cov = min(cov, 1.0)
        o = (y * px + x) * 3
        for k in range(3):
            img[o + k] = int(img[o + k] * (1.0 - cov) + col[k] * cov + 0.5)

    def capsule(x1, y1, x2, y2, wide, col):
        r = wide / 2.0 * scale
        ax, ay = (x1 + margin) * scale, (y1 + margin) * scale
        bx, by = (x2 + margin) * scale, (y2 + margin) * scale
        vx, vy = bx - ax, by - ay
        L2 = vx * vx + vy * vy
        x_lo = max(0, int(min(ax, bx) - r - 1))
        x_hi = min(px - 1, int(max(ax, bx) + r + 1))
        y_lo = max(0, int(min(ay, by) - r - 1))
        y_hi = min(py - 1, int(max(ay, by) + r + 1))
        for yy in range(y_lo, y_hi + 1):
            for xx in range(x_lo, x_hi + 1):
                cov = 0.0
                for sy in (0.25, 0.75):
                    for sx in (0.25, 0.75):
                        qx, qy = xx + sx, yy + sy
                        t = 0.0 if L2 == 0 else ((qx - ax) * vx + (qy - ay) * vy) / L2
                        t = 0.0 if t < 0.0 else (1.0 if t > 1.0 else t)
                        dx, dy = qx - (ax + t * vx), qy - (ay + t * vy)
                        if dx * dx + dy * dy <= r * r:
                            cov += 0.25
                if cov:
                    blend(xx, yy, col, cov)

    def box(cx, cy, bw, bh, rot, col):
        a = math.radians(rot)
        ca, sa = math.cos(a), math.sin(a)
        hx, hy = bw / 2.0 * scale, bh / 2.0 * scale
        qx0, qy0 = (cx + margin) * scale, (cy + margin) * scale
        rmax = math.hypot(hx, hy)
        for yy in range(max(0, int(qy0 - rmax)), min(py - 1, int(qy0 + rmax)) + 1):
            for xx in range(max(0, int(qx0 - rmax)), min(px - 1, int(qx0 + rmax)) + 1):
                cov = 0.0
                for sy in (0.25, 0.75):
                    for sx in (0.25, 0.75):
                        dx, dy = xx + sx - qx0, yy + sy - qy0
                        u = dx * ca + dy * sa
                        v = -dx * sa + dy * ca
                        if abs(u) <= hx and abs(v) <= hy:
                            cov += 0.25
                if cov:
                    blend(xx, yy, col, cov)

    def disc(cx, cy, d, col):
        r = d / 2.0 * scale
        qx0, qy0 = (cx + margin) * scale, (cy + margin) * scale
        for yy in range(max(0, int(qy0 - r)), min(py - 1, int(qy0 + r)) + 1):
            for xx in range(max(0, int(qx0 - r)), min(px - 1, int(qx0 + r)) + 1):
                cov = 0.0
                for sy in (0.25, 0.75):
                    for sx in (0.25, 0.75):
                        if (xx + sx - qx0) ** 2 + (yy + sy - qy0) ** 2 <= r * r:
                            cov += 0.25
                if cov:
                    blend(xx, yy, col, cov)

    def ring(cx, cy, r, wide, col):
        w2 = wide / 2.0 * scale
        rp = r * scale
        qx0, qy0 = (cx + margin) * scale, (cy + margin) * scale
        rmax = rp + w2 + 1
        for yy in range(max(0, int(qy0 - rmax)), min(py - 1, int(qy0 + rmax)) + 1):
            for xx in range(max(0, int(qx0 - rmax)), min(px - 1, int(qx0 + rmax)) + 1):
                cov = 0.0
                for sy in (0.25, 0.75):
                    for sx in (0.25, 0.75):
                        dd = math.hypot(xx + sx - qx0, yy + sy - qy0)
                        if abs(dd - rp) <= w2:
                            cov += 0.25
                if cov:
                    blend(xx, yy, col, cov)

    # board frame from mech.json: rounded rectangle, thin grey
    cr = float(m["board"]["corner_r"])
    for (x1, y1, x2, y2) in ((cr, 0, W - cr, 0), (cr, H, W - cr, H),
                             (0, cr, 0, H - cr), (W, cr, W, H - cr)):
        capsule(x1, y1, x2, y2, 0.1, EDGE)
    for ax, ay, a0 in ((cr, cr, 180), (W - cr, cr, 270), (W - cr, H - cr, 0), (cr, H - cr, 90)):
        for i in range(9):
            t0, t1 = math.radians(a0 + i * 10), math.radians(a0 + (i + 1) * 10)
            capsule(ax + cr * math.cos(t0), ay + cr * math.sin(t0),
                    ax + cr * math.cos(t1), ay + cr * math.sin(t1), 0.1, EDGE)

    # cut-outs: circles (a centre, a point on the rim) and rectangles
    for cx, cy, ex, ey in re.findall(
            r'\(gr_circle \(center ([\d.-]+) ([\d.-]+)\) \(end ([\d.-]+) ([\d.-]+)\)[^\n]*Edge\.Cuts', pcb):
        cx, cy, ex, ey = float(cx), float(cy), float(ex), float(ey)
        ring(cx, cy, math.hypot(ex - cx, ey - cy), 0.1, EDGE)
    for x1, y1, x2, y2, wd in re.findall(
            r'\(gr_rect \(start ([\d.-]+) ([\d.-]+)\) \(end ([\d.-]+) ([\d.-]+)\)\s*'
            r'\(stroke \(width ([\d.]+)\)[^\n]*Edge\.Cuts', pcb):
        x1, y1, x2, y2, wd = float(x1), float(y1), float(x2), float(y2), float(wd)
        for (a, b, c, d) in ((x1, y1, x2, y1), (x2, y1, x2, y2),
                             (x2, y2, x1, y2), (x1, y2, x1, y1)):
            capsule(a, b, c, d, wd, EDGE)

    # In1.Cu traces: the 42 electrode runs, flat and clear
    for x1, y1, x2, y2, wd in re.findall(
            r'\(segment\s*\(start ([\d.-]+) ([\d.-]+)\)\s*\(end ([\d.-]+) ([\d.-]+)\)\s*'
            r'\(width ([\d.]+)\)\s*\(layer "In1\.Cu"\)', pcb):
        capsule(float(x1), float(y1), float(x2), float(y2), float(wd), CU)

    # pads and vias that are on B.Cu, then their holes in white
    holes = []
    for blk in re.split(r"\n[ \t]+\(footprint \"", pcb)[1:]:
        org = re.search(r"\(at ([\d.-]+) ([\d.-]+)(?: ([\d.-]+))?\)", blk)
        if not org:
            continue
        ox, oy = float(org.group(1)), float(org.group(2))
        frot = math.radians(float(org.group(3) or 0.0))
        for pad in re.finditer(
                r'\(pad "[^"]*" (\w+) (\w+)\s*\(at ([\d.-]+) ([\d.-]+)(?: ([\d.-]+))?\)\s*'
                r'\(size ([\d.]+) ([\d.]+)\)(?:\s*\(drill ([\d.]+)\))?\s*\(layers ([^)]*)\)', blk):
            shape, dx, dy = pad.group(2), float(pad.group(3)), float(pad.group(4))
            prot = math.radians(float(pad.group(5) or 0.0)) + frot
            bw, bh = float(pad.group(6)), float(pad.group(7))
            drill, layers = pad.group(8), pad.group(9)
            if "B.Cu" not in layers and "*.Cu" not in layers:
                continue
            cx = ox + dx * math.cos(frot) + dy * math.sin(frot)
            cy = oy - dx * math.sin(frot) + dy * math.cos(frot)
            if shape == "circle":
                disc(cx, cy, bw, CU)
            else:
                box(cx, cy, bw, bh, math.degrees(prot), CU)
            if drill:
                holes.append((cx, cy, float(drill)))
    for vx, vy, size, drill in re.findall(
            r'\(via\s*\(at ([\d.-]+) ([\d.-]+)\)\s*\(size ([\d.]+)\)\s*\(drill ([\d.]+)\)', pcb):
        disc(float(vx), float(vy), float(size), CU)
        holes.append((float(vx), float(vy), float(drill)))
    for hx, hy, hd in holes:
        disc(hx, hy, hd, WHITE)

    write_png(PLOT_PATH, px, py, img)
    return px, py


# --------------------------------------------------------------------------- #
# verify
# --------------------------------------------------------------------------- #

def verify():
    m = load()
    model = build(m)
    errs = []

    # firmware pin table: must still match mech.json
    try:
        with open(CONFIG_PATH, "r", encoding="utf-8") as fh:
            if fh.read() != config_text(model):
                errs.append("QESSEQ16/config_PCB.h is stale: re-run gen_carrier.py")
    except FileNotFoundError:
        errs.append("QESSEQ16/config_PCB.h is missing: re-run gen_carrier.py")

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
    if pcb.count("QESSEQ16:C_0603") != len(model["caps"]):
        errs.append("kicad_pcb does not hold %d LED caps" % len(model["caps"]))
    if pcb.count("QESSEQ16:R_0603") != 1:
        errs.append("kicad_pcb does not hold the LED series resistor")
    nvia = len(re.findall(r"\(via\s*\n?\s*\(at ", pcb))
    if nvia < len(model["vias"]):
        errs.append("kicad_pcb does not hold %d electrode vias (found %d vias)"
                    % (len(model["vias"]), nvia))
    def has_pt(pts, x, y, tol=1e-3):
        return any(abs(px - x) <= tol and abs(py - y) <= tol for px, py in pts)

    # KiCad rewrites "9.5000" as "9.5" once it saves the file, so compare numbers
    via_pts = [(float(a), float(b)) for a, b in re.findall(r"\(via\s*\(at ([\d.-]+) ([\d.-]+)\)", pcb)]
    center_pts = [(float(a), float(b)) for a, b in re.findall(r"\(center ([\d.-]+) ([\d.-]+)\)", pcb)]
    ref_pts = {}
    for blk in re.split(r"\n[ \t]+\(footprint \"", pcb)[1:]:
        r = (re.search(r'\(fp_text reference "([^"]+)"', blk)
             or re.search(r'\(property "Reference" "([^"]+)"', blk))
        a = re.search(r"\(at ([\d.-]+) ([\d.-]+)", blk)   # 3 numbers when rotated
        if r and a:
            ref_pts[r.group(1)] = (float(a.group(1)), float(a.group(2)))

    for v in model["vias"]:
        if not has_pt(via_pts, v["x"], m["board"]["h"] - v["y"]):
            errs.append("kicad_pcb is missing the via on pad %d at %.3f,%.3f"
                        % (v["pad"], v["x"], v["y"]))
    segs = re.findall(r"\(segment \(start [^\n]*?\(width ([\d.]+)\) [^\n]*?\(net (\d+)\)", pcb)

    codes = {int(n): name for n, name in re.findall(r'\(net (\d+) "([^"]*)"\)', pcb)}
    rw = float(model.get("route", {}).get("width", ROUTE_WIDTH))
    if segs and any(abs(float(w) - rw) > 1e-6 for w, _ in segs):
        errs.append("electrode traces are not %.2f mm wide" % rw)
    if any(not codes.get(int(n), "").startswith("E") for _, n in segs):
        errs.append("a segment is not on an electrode net")

    for c in model["caps"]:
        if not has_pt([ref_pts.get(c["ref"], (1e9, 1e9))], c["x"], m["board"]["h"] - c["y"]):
            errs.append("kicad_pcb is missing %s at %.3f,%.3f" % (c["ref"], c["x"], c["y"]))
    if pcb.count('"LED_DIN")') != 3:
        errs.append("LED_DIN must be the J5 pin 2 net and R1 pad 1 (found %d)"
                    % pcb.count('"LED_DIN")'))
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
        if not has_pt(center_pts, j["x"], m["board"]["h"] - j["y"]):
            errs.append("kicad_pcb is missing the %s jack hole" % j["ref"])
    for n in ("5V", "GND", "LED_DIN"):
        if "\"%s\"" % n not in pcb:
            errs.append("kicad_pcb is missing the %s net" % n)
    if not re.search(r'\(layer "F\.Mask"\s*\(type "Top Solder Mask"\)\s*\(color "Black"\)', pcb):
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

    if len(sys.argv) > 1 and sys.argv[1] == "plot":
        w, h = plot_back_copper()
        print("plot: %s, %d x %d px, In1.Cu electrode traces" % (os.path.basename(PLOT_PATH), w, h))
        return 0

    # "noroute" writes every file from mech.json but gives the board no electrode
    # traces. Use it to check the pin table and the sheets while the router still
    # has a net to finish: a failed route blocks every other file.
    noroute = len(sys.argv) > 1 and sys.argv[1] == "noroute"
    if noroute:
        model["routes"], model["route_fail"] = [], []
        print("  routing    skipped (noroute): the board gets no electrode traces")
    else:
        routes, failed = route_electrodes(m, model)
        model["routes"], model["route_fail"] = routes, failed
        length = sum(abs(x2 - x1) + abs(y2 - y1)
                     for r in routes for (x1, y1, x2, y2) in r["segs"])
        print("  routing    %d of 42 electrode nets routed on B.Cu, %.1f mm of trace%s"
              % (len(routes), length,
                 "" if not failed else ", failed: " + " ".join(failed)))

    errs, notes = validate(m, model, check_route=not noroute)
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
    with open(CONFIG_PATH, "w", encoding="utf-8") as fh:
        fh.write(config_text(model))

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
