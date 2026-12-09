#!/usr/bin/env python3
"""SC01 PCB 2 — module backplane generator.

Reads mech.json and writes every artefact: the 1:1 fit-check sheet, the DXF, the
KiCad board, the placement CSV. Run `python3 gen_backplane.py verify` afterwards to
cross-check the files against mech.json.

Same datum as ../top_PCB: origin bottom-left of the outline, front view, +Y up.
"""

import csv
import hashlib
import json
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
MECH = os.path.join(HERE, "mech.json")
PDF_PATH = os.path.join(HERE, "fitcheck-pcb2-1to1.pdf")
DXF_PATH = os.path.join(HERE, "PCB2-Backplane.dxf")
PCB_PATH = os.path.join(HERE, "PCB2-Backplane.kicad_pcb")
CSV_PATH = os.path.join(HERE, "placement.csv")

MM2PT = 72.0 / 25.4


# --------------------------------------------------------------------------- #
# model
# --------------------------------------------------------------------------- #


def load():
    with open(MECH, "r", encoding="utf-8") as fh:
        return json.load(fh)


def uid(*parts):
    h = hashlib.md5("|".join(str(p) for p in parts).encode("utf-8")).hexdigest()
    return "%s-%s-%s-%s-%s" % (h[:8], h[8:12], h[12:16], h[16:20], h[20:32])


def module_pads(mod, pitch):
    """Local pad list: name, x, y, axis, and its place in the strip."""
    pads = []
    for s, strip in enumerate(mod["strips"]):
        for i, name in enumerate(strip["names"]):
            off = strip["first"] + i * pitch
            p = {"name": name, "strip": s, "pos": i, "strip_len": len(strip["names"])}
            if strip["axis"] == "y":
                p.update({"x": strip["at"], "y": off})
            else:
                p.update({"x": off, "y": strip["at"]})
            pads.append(p)
    return pads


def net_for(mod_name, pin, pl):
    if mod_name == "AS5600":
        c = pl["channel"]
        return {
            "VCC": "3V3",
            "OUT": "ANA%d" % c,
            "GND": "GND",
            "DIR": "GND",
            "SCL": "SCL_C%d" % c,
            "SDA": "SDA_C%d" % c,
            "GPO": "GPO%d" % c,
        }[pin]
    if mod_name == "MPR121":
        g = pl["group"]
        if pin.startswith("E"):
            return "ELE%d_%02d" % (g, int(pin[1:]))
        return {
            "3V3": "3V3",
            "IRQ": "IRQ%d" % g,
            "SCL": "SCL",
            "SDA": "SDA",
            "ADDR": "ADDR%d" % g,
            "GND": "GND",
        }[pin]
    if mod_name == "TCA9548A":
        if len(pin) == 3 and pin[:2] == "SD" and pin[2].isdigit():
            return "SDA_C%d" % int(pin[2])
        if len(pin) == 3 and pin[:2] == "SC" and pin[2].isdigit():
            return "SCL_C%d" % int(pin[2])
        return {
            "VIN": "5V",
            "GND": "GND",
            "SDA": "SDA",
            "SCL": "SCL",
            "RST": "TCA_RST",
            "A0": "GND",
            "A1": "GND",
            "A2": "GND",
        }[pin]
    if mod_name == "PJ366ST":
        return "%s_%s" % (pl["ref"], pin)
    raise KeyError(mod_name)


def connector_pads(con, pitch):
    """Pads run along local +X; the placement rotation turns them."""
    first = -(con["pins"] - 1) * pitch / 2.0
    return [{"name": "PIN%d" % (i + 1), "x": first + i * pitch, "y": 0.0}
            for i in range(con["pins"])]


def build(m):
    pitch = m["pad"]["pitch"]
    mods = {}
    for name, mod in m["modules"].items():
        mods[name] = {
            "name": name,
            "w": mod["w"],
            "h": mod["h"],
            "hole_d": mod.get("hole_d", 0.0),
            "holes": [tuple(h) for h in mod.get("holes", [])],
            "chip_dx": mod.get("chip_dx", 0.0),
            "chip_dy": mod.get("chip_dy", 0.0),
            "chip_mark": mod.get("chip_mark", 0.0),
            "name_dy": mod.get("name_dy", 0.0),
            "body": mod.get("body"),
            "pad_style": mod.get("pad_style"),
            "numeric_pads": mod.get("numeric_pads", True),
            "flat_names": mod.get("flat_names", False),
            "pads": module_pads(mod, pitch),
            "pad_axis": {n: s["axis"] for s in mod["strips"] for n in s["names"]},
        }

    placements = []
    for pl in m["placements"]:
        placements.append(dict(pl))
    enc = m["encoders"]
    for i in range(enc["cols"] * enc["rows"]):
        col = i // enc["rows"]
        row = i % enc["rows"]
        placements.append({
            "ref": enc["refs"][i],
            "module": "AS5600",
            "x": round(enc["x0"] + col * enc["pitch"], 4),
            "y": round(enc["y0"] + row * enc["pitch"], 4),
            "rot": 0.0,
            "channel": i,
        })

    conns = []
    for con in m["connectors"]:
        c = dict(con)
        c["pads"] = connector_pads(c, pitch)
        conns.append(c)

    # nets
    nets = {}
    for pl in placements:
        mod = mods[pl["module"]]
        pl["pads"] = [dict(p, net=net_for(pl["module"], p["name"], pl),
                           style=mod["pad_style"]) for p in mod["pads"]]
        for p in pl["pads"]:
            nets.setdefault(p["net"], 0)
            nets[p["net"]] += 1
    for con in conns:
        if "names" in con:
            for i, p in enumerate(con["pads"]):
                p["net"] = con["names"][i]
        else:
            g = con["group"]
            for i, p in enumerate(con["pads"]):
                p["net"] = "ELE%d_%02d" % (g, i)
        ref_prefix = con["ref"]
        con["nets"] = [p["net"] for p in con["pads"]]
        for p in con["pads"]:
            nets.setdefault(p["net"], 0)
            nets[p["net"]] += 1
        _ = ref_prefix

    # display module body, centred on the window, plus its four screw holes
    dm = m["display"]
    ap = dm["aperture"]
    body = {
        "x": ap["x"] + ap["w"] / 2 - dm["module_body"]["w"] / 2,
        "y": ap["y"] + ap["h"] / 2 - dm["module_body"]["h"] / 2,
        "w": dm["module_body"]["w"],
        "h": dm["module_body"]["h"],
    }
    pat = dm["hole_pattern"]
    hoff = dm.get("hole_offset", [0.0, 0.0])
    cx = ap["x"] + ap["w"] / 2 + hoff[0]
    cy = ap["y"] + ap["h"] / 2 + hoff[1]
    dx, dy = pat["w"] / 2, pat["h"] / 2
    display = {
        "aperture": ap,
        "body": body,
        "hole_d": dm["hole_d"],
        "pattern": pat,
        "holes": [(cx - dx, cy - dy), (cx + dx, cy - dy),
                  (cx - dx, cy + dy), (cx + dx, cy + dy)],
    }

    return {
        "mech": m,
        "board": m["board"],
        "pad": m["pad"],
        "display": display,
        "modules": mods,
        "placements": placements,
        "connectors": conns,
        "nets": sorted(nets),
    }


def abs_pads(pl):
    """Board-space pad positions for a placement (rot 0 or 90)."""
    rot = float(pl.get("rot", 0.0)) % 360
    out = []
    for p in pl["pads"]:
        x, y = p["x"], p["y"]
        if rot == 90:
            x, y = -y, x
        elif rot == 270:
            x, y = y, -x
        elif rot == 180:
            x, y = -x, -y
        st = p.get("style")
        w = h = drill = slot = shape = None
        if st:
            w, h = st["w"], st["h"]
            drill, slot, shape = st["drill"], st.get("slot"), st.get("shape")
            if rot in (90, 270):
                w, h = h, w
        out.append({"name": p["name"], "net": p["net"],
                    "x": pl["x"] + x, "y": pl["y"] + y,
                    "w": w, "h": h, "drill": drill, "slot": slot, "shape": shape})
    return out


def abs_holes(pl, mod):
    rot = float(pl.get("rot", 0.0)) % 360
    out = []
    for hx, hy in mod["holes"]:
        x, y = hx, hy
        if rot == 90:
            x, y = -hy, hx
        elif rot == 180:
            x, y = -hx, -hy
        elif rot == 270:
            x, y = hy, -hx
        out.append((pl["x"] + x, pl["y"] + y))
    return out


# --------------------------------------------------------------------------- #
# checks
# --------------------------------------------------------------------------- #


def validate(model):
    b = model["board"]
    M = model["mech"]
    pad = model["pad"]
    errs = []
    seen = set()
    boxes = []

    for pl in model["placements"]:
        if pl["ref"] in seen:
            errs.append("duplicate ref %s" % pl["ref"])
        seen.add(pl["ref"])
        mod = model["modules"][pl["module"]]
        rot = float(pl.get("rot", 0.0)) % 180
        w, h = (mod["h"], mod["w"]) if rot == 90 else (mod["w"], mod["h"])
        eps = 0.001
        if not (w / 2 - eps < pl["x"] < b["w"] - w / 2 + eps
                and h / 2 - eps < pl["y"] < b["h"] - h / 2 + eps):
            errs.append("%s (%s) falls off the board" % (pl["ref"], pl["module"]))
        boxes.append((pl["ref"], pl["x"] - w / 2, pl["y"] - h / 2, w, h))
        for p in abs_pads(pl):
            if not (1.0 < p["x"] < b["w"] - 1.0 and 1.0 < p["y"] < b["h"] - 1.0):
                errs.append("%s pad %s is off the board" % (pl["ref"], p["name"]))
        for hx, hy in abs_holes(pl, mod):
            if not (2.0 < hx < b["w"] - 2.0 and 2.0 < hy < b["h"] - 2.0):
                errs.append("%s mounting hole at %.2f,%.2f is too close to the edge"
                            % (pl["ref"], hx, hy))
        # pad to own hole spacing
        r = mod["hole_d"] / 2.0 + pad["dia"] / 2.0 + 0.2
        for p in abs_pads(pl):
            for hx, hy in abs_holes(pl, mod):
                if math.hypot(p["x"] - hx, p["y"] - hy) < r:
                    errs.append("%s pad %s too close to its own mounting hole"
                                % (pl["ref"], p["name"]))
        # AS5600 chip must sit on the knob centre of PCB 1
        if pl["module"] == "AS5600":
            cx = pl["x"] + (mod["chip_dy"] if rot == 90 else mod["chip_dx"])
            cy = pl["y"] + (mod["chip_dx"] if rot == 90 else mod["chip_dy"])
            e = M["encoders"]
            xs = [round(e["x0"] + c * e["pitch"], 4) for c in range(e["cols"])]
            ys = [round(e["y0"] + r * e["pitch"], 4) for r in range(e["rows"])]
            if not (min(abs(cx - v) for v in xs) < 0.01 and min(abs(cy - v) for v in ys) < 0.01):
                errs.append("%s chip at %.2f,%.2f is not on a knob centre" % (pl["ref"], cx, cy))

    for i in range(len(boxes)):
        ra, xa, ya, wa, ha = boxes[i]
        for j in range(i + 1, len(boxes)):
            rb, xb, yb, wb, hb = boxes[j]
            if xa < xb + wb and xb < xa + wa and ya < yb + hb and yb < ya + ha:
                errs.append("%s and %s overlap" % (ra, rb))

    for con in model["connectors"]:
        if con["ref"] in seen:
            errs.append("duplicate ref %s" % con["ref"])
        seen.add(con["ref"])
        for p in abs_pads(con):
            if not (1.0 < p["x"] < b["w"] - 1.0 and 1.0 < p["y"] < b["h"] - 1.0):
                errs.append("%s pad %s is off the board" % (con["ref"], p["name"]))
        w = (con["pins"] - 1) * pad["pitch"] + 2.54
        h = 2.54
        if float(con.get("rot", 0.0)) % 180 == 90:
            w, h = h, w
        for ra, xa, ya, wa, ha in boxes:
            if (con["x"] - w / 2 < xa + wa and xa < con["x"] + w / 2
                    and con["y"] - h / 2 < ya + ha and ya < con["y"] + h / 2):
                errs.append("%s overlaps %s" % (con["ref"], ra))

    # connector pads must be clear of module pads and module holes
    allpts = []
    for pl in model["placements"]:
        for p in abs_pads(pl):
            allpts.append((pl["ref"], p["name"], p["x"], p["y"], pad["dia"] / 2))
    for con in model["connectors"]:
        for p in abs_pads(con):
            allpts.append((con["ref"], p["name"], p["x"], p["y"], pad["dia"] / 2))
    for i in range(len(allpts)):
        ra, na, xa, ya, rra = allpts[i]
        for j in range(i + 1, len(allpts)):
            rb, nb, xb, yb, rrb = allpts[j]
            if math.hypot(xa - xb, ya - yb) < rra + rrb + 0.2:
                errs.append("pads %s.%s and %s.%s are too close" % (ra, na, rb, nb))

    # board mounting holes clear of everything
    for hx, hy in b["mount_holes"]:
        for ref, name, px, py, rp in allpts:
            if math.hypot(px - hx, py - hy) < b["mount_hole_d"] / 2 + rp + 0.3:
                errs.append("board hole at %.1f,%.1f hits %s.%s" % (hx, hy, ref, name))
        for ref in model["placements"]:
            mod = model["modules"][ref["module"]]
            for mx, my in abs_holes(ref, mod):
                if math.hypot(mx - hx, my - hy) < mod["hole_d"] / 2 + b["mount_hole_d"] / 2 + 0.3:
                    errs.append("board hole at %.1f,%.1f hits %s mounting hole" % (hx, hy, ref["ref"]))

    # the display module bolts to this board: 4 holes at the body corners
    dsp = model["display"]
    body = dsp["body"]
    for hx, hy in dsp["holes"]:
        rh = dsp["hole_d"] / 2
        if not (rh + 0.5 < hx < b["w"] - rh - 0.5 and rh + 0.5 < hy < b["h"] - rh - 0.5):
            errs.append("display hole at %.1f,%.1f is too close to the board edge" % (hx, hy))
        for ref, name, px, py, rp in allpts:
            if math.hypot(px - hx, py - hy) < rh + rp + 0.3:
                errs.append("display hole at %.1f,%.1f hits %s.%s" % (hx, hy, ref, name))
        for mhx, mhy in b["mount_holes"]:
            if math.hypot(mhx - hx, mhy - hy) < rh + b["mount_hole_d"] / 2 + 0.3:
                errs.append("display hole at %.1f,%.1f hits a board mounting hole" % (hx, hy))
    for ra, xa, ya, wa, ha in boxes:
        if (xa < body["x"] + body["w"] and body["x"] < xa + wa
                and ya < body["y"] + body["h"] and body["y"] < ya + ha):
            errs.append("%s sits under the display module body" % ra)

    # the AS5600 chips must land on PCB 1's magnet holes
    carrier = os.path.join(HERE, "..", "top_PCB", "mech.json")
    if os.path.exists(carrier):
        with open(carrier, "r", encoding="utf-8") as fh:
            c1m = json.load(fh)
        c1 = c1m["encoder"]
        if c1m["display"]["aperture"] != dsp["aperture"]:
            errs.append("display aperture differs from PCB 1")
        if c1m["display"]["module_body"] != model["mech"]["display"]["module_body"]:
            errs.append("display module body differs from PCB 1")
        holes = [(c1["x0"] + c * c1["pitch"], c1["y0"] + r * c1["pitch"])
                 for c in range(c1["cols"]) for r in range(c1["rows"])]
        for pl in model["placements"]:
            if pl["module"] != "AS5600":
                continue
            mod = model["modules"]["AS5600"]
            cx, cy = pl["x"] + mod["chip_dx"], pl["y"] + mod["chip_dy"]
            if not any(abs(cx - hx) < 0.01 and abs(cy - hy) < 0.01 for hx, hy in holes):
                errs.append("%s chip at %.2f,%.2f is not under a PCB 1 magnet hole"
                            % (pl["ref"], cx, cy))

    # an MPR121 board must sit straight above its own 1x12 socket, so the twelve
    # electrode runs are vertical: compare the two pad columns
    for pl in model["placements"]:
        if pl["module"] != "MPR121":
            continue
        con = None
        for c in model["connectors"]:
            if c.get("group") == pl.get("group"):
                con = c
                break
        if con is None:
            errs.append("%s has no socket for group %s" % (pl["ref"], pl.get("group")))
            continue
        e = sorted(p["x"] for p in abs_pads(pl) if p["name"].startswith("E"))
        s = sorted(p["x"] for p in abs_pads(con))
        if len(e) != len(s) or max(abs(a - b) for a, b in zip(e, s)) > 0.01:
            errs.append("%s electrode pins are not straight above the %s socket pins"
                        % (pl["ref"], con["ref"]))
    return errs


# --------------------------------------------------------------------------- #
# PDF
# --------------------------------------------------------------------------- #


class Page:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.ops = []
        self.ox = self.oy = 0.0

    def _p(self, x, y):
        return ((self.ox + x) * MM2PT, (self.oy + y) * MM2PT)

    def line(self, x1, y1, x2, y2, width=0.25, grey=0.0):
        a = self._p(x1, y1)
        b = self._p(x2, y2)
        self.ops.append("%.3f G %.3f w %.3f %.3f m %.3f %.3f l S"
                        % (grey, width * MM2PT, a[0], a[1], b[0], b[1]))

    def rect(self, x, y, w, h, width=0.25, grey=0.0):
        self.line(x, y, x + w, y, width, grey)
        self.line(x + w, y, x + w, y + h, width, grey)
        self.line(x + w, y + h, x, y + h, width, grey)
        self.line(x, y + h, x, y, width, grey)

    def circle(self, cx, cy, r, width=0.25, grey=0.0, steps=72):
        pts = []
        for i in range(steps + 1):
            a = 2 * math.pi * i / steps
            pts.append(self._p(cx + r * math.cos(a), cy + r * math.sin(a)))
        path = "%.3f %.3f m " % pts[0]
        for p in pts[1:]:
            path += "%.3f %.3f l " % p
        self.ops.append("%.3f G %.3f w %sS" % (grey, width * MM2PT, path))

    def arc(self, cx, cy, r, a0, a1, width=0.25, grey=0.0, steps=32):
        pts = []
        for i in range(steps + 1):
            a = math.radians(a0 + (a1 - a0) * i / steps)
            pts.append(self._p(cx + r * math.cos(a), cy + r * math.sin(a)))
        path = "%.3f %.3f m " % pts[0]
        for p in pts[1:]:
            path += "%.3f %.3f l " % p
        self.ops.append("%.3f G %.3f w %sS" % (grey, width * MM2PT, path))

    def text(self, x, y, s, size=2.6, grey=0.0):
        px, py = self._p(x, y)
        safe = s.replace("\\", "\\\\").replace("(", "\\(").replace(")", "\\)")
        self.ops.append("BT %.3f g /F1 %.2f Tf %.3f %.3f Td (%s) Tj ET"
                        % (grey, size * MM2PT, px, py, safe))

    def content(self):
        return "\n".join(self.ops)


def board_page(model):
    b = model["board"]
    # ---- page 1: the board at 1:1 ---------------------------------------- #
    p = Page(420.0, 297.0)
    p.ox, p.oy = 20.0, 12.0
    p.text(2, 6.0, "CALIBRATION: this bar must measure exactly 100.000 mm - print at 100%, no fit-to-page", 2.6)
    p.line(2, 2.0, 102, 2.0, 0.5)
    for i in range(11):
        x = 2 + i * 10
        tall = 3.2 if i % 5 == 0 else 2.0
        p.line(x, 2.0, x, 2.0 + tall, 0.4)
        if i % 5 == 0:
            p.text(x - 1.2, -0.2, str(i * 10), 2.2)
    p.text(2, 12.0, "SC01 PCB 2 - module backplane, 1:1, same datum as PCB 1", 3.2)

    p.ox, p.oy = 115.0, 150.0
    w, h, r = b["w"], b["h"], b["corner_r"]
    p.line(r, 0, w - r, 0, 0.3)
    p.line(w, r, w, h - r, 0.3)
    p.line(w - r, h, r, h, 0.3)
    p.line(0, h - r, 0, r, 0.3)
    p.arc(r, r, r, 180, 270, 0.3)
    p.arc(w - r, r, r, 270, 360, 0.3)
    p.arc(w - r, h - r, r, 0, 90, 0.3)
    p.arc(r, h - r, r, 90, 180, 0.3)
    for cx, cy in ((0, 0), (w, 0), (0, h), (w, h)):
        p.line(cx - 4, cy, cx + 4, cy, 0.12, 0.6)
        p.line(cx, cy - 4, cx, cy + 4, 0.12, 0.6)
    for hx, hy in b["mount_holes"]:
        p.circle(hx, hy, b["mount_hole_d"] / 2, 0.3)

    # the display module: window (cut in PCB 1), body outline, 4 screw holes
    dsp = model["display"]
    body = dsp["body"]
    ap = dsp["aperture"]
    p.rect(body["x"], body["y"], body["w"], body["h"], 0.12, 0.6)
    p.rect(ap["x"], ap["y"], ap["w"], ap["h"], 0.2, 0.5)
    p.text(ap["x"] + 2.0, ap["y"] + ap["h"] - 4.0,
           "DISPLAY WINDOW %.1f x %.1f (cut in PCB 1)" % (ap["w"], ap["h"]), 1.8, 0.5)
    p.text(body["x"] + 7.0, body["y"] + body["h"] + 1.2,
           "display body %.0f x %.0f, 4 holes D%.1f on %.2f x %.2f"
           % (body["w"], body["h"], dsp["hole_d"],
              dsp["pattern"]["w"], dsp["pattern"]["h"]), 1.8, 0.5)
    for hx, hy in dsp["holes"]:
        p.circle(hx, hy, dsp["hole_d"] / 2, 0.3)

    for pl in model["placements"]:
        mod = model["modules"][pl["module"]]
        rot = float(pl.get("rot", 0.0)) % 180
        mw, mh = (mod["h"], mod["w"]) if rot == 90 else (mod["w"], mod["h"])
        p.rect(pl["x"] - mw / 2, pl["y"] - mh / 2, mw, mh, 0.3, 0.35)
        for hx, hy in abs_holes(pl, mod):
            p.circle(hx, hy, mod["hole_d"] / 2, 0.25, 0.4)
        for pad in abs_pads(pl):
            if pad.get("w"):
                p.rect(pad["x"] - pad["w"] / 2, pad["y"] - pad["h"] / 2,
                       pad["w"], pad["h"], 0.15, 0.55)
                if pad.get("slot"):
                    ln = max(pad["drill"], pad["slot"]) - min(pad["drill"], pad["slot"])
                    if pad["w"] >= pad["h"]:
                        p.line(pad["x"] - ln / 2, pad["y"], pad["x"] + ln / 2, pad["y"],
                               min(pad["drill"], pad["slot"]), 0.75)
                    else:
                        p.line(pad["x"], pad["y"] - ln / 2, pad["x"], pad["y"] + ln / 2,
                               min(pad["drill"], pad["slot"]), 0.75)
            else:
                p.circle(pad["x"], pad["y"], model["pad"]["dia"] / 2 + 0.15, 0.15, 0.55)
        label = "%s %s" % (pl["ref"], pl["module"])
        ly = pl["y"] + mod.get("name_dy", -1.0)
        if pl["module"] == "AS5600":
            label += " ch%d" % pl["channel"]
            p.line(pl["x"] - 3, pl["y"], pl["x"] + 3, pl["y"], 0.12, 0.7)
            p.line(pl["x"], pl["y"] - 3, pl["x"], pl["y"] + 3, 0.12, 0.7)
            ly = pl["y"] + mod.get("name_dy", 0.0)
        p.text(pl["x"] - 0.7 * len(label), ly, label, 1.6, 0.2)

    for con in model["connectors"]:
        rot = float(con.get("rot", 0.0)) % 180
        n = con["pins"]
        span = (n - 1) * model["pad"]["pitch"] + 2.54
        if rot == 90:
            p.rect(con["x"] - 1.27, con["y"] - span / 2, 2.54, span, 0.25, 0.5)
        else:
            p.rect(con["x"] - span / 2, con["y"] - 1.27, span, 2.54, 0.25, 0.5)
        for pad in abs_pads(con):
            p.circle(pad["x"], pad["y"], model["pad"]["dia"] / 2 + 0.15, 0.15, 0.6)
        if rot == 90:
            p.text(con["x"] + 3.2, con["y"] - 0.8, "%s 1x%d" % (con["ref"], n), 1.6, 0.2)
        else:
            p.text(con["x"] - span / 2 - 5.2, con["y"] - 0.8, con["ref"], 1.6, 0.2)

    return p


def module_page(model):
    # ---- page 2: the module footprints at 1:1, separated ------------------ #
    p = Page(420.0, 297.0)
    p.ox, p.oy = 15.0, 15.0
    p.text(2, 262, "MODULE CHECK - 1:1 outlines", 3.4)
    p.text(2, 253, "Put each breakout on its outline. If a pad or hole misses, correct the numbers in mech.json."
           " Pad numbers start at the first pad of each strip; the pitch is 2.54 mm."
           " The 3.5 mm jack has its own pads T, R and S, see the line under it.", 2.2, 0.25)
    spots = [("AS5600", 60.0), ("TCA9548A", 145.0), ("MPR121", 255.0), ("PJ366ST", 350.0)]
    for name, ox in spots:
        mod = model["modules"][name]
        p.ox, p.oy = ox, 220.0
        p.rect(-mod["w"] / 2, -mod["h"] / 2, mod["w"], mod["h"], 0.35, 0.3)
        for hx, hy in mod["holes"]:
            p.circle(hx, hy, mod["hole_d"] / 2, 0.3, 0.5)
        st = mod.get("pad_style")
        for i, pad in enumerate(mod["pads"]):
            tag = str(i + 1) if mod.get("numeric_pads", True) else pad["name"]
            if st:
                p.rect(pad["x"] - st["w"] / 2, pad["y"] - st["h"] / 2,
                       st["w"], st["h"], 0.2, 0.4)
                if st.get("slot"):
                    ln = st["drill"] - st["slot"]
                    p.line(pad["x"] - ln / 2, pad["y"], pad["x"] + ln / 2, pad["y"],
                           st["slot"], 0.75)
            else:
                p.circle(pad["x"], pad["y"], model["pad"]["dia"] / 2 + 0.2, 0.2, 0.4)
            if st:
                # keep the name clear of the wide jack pads
                if pad["x"] >= 0:
                    p.text(pad["x"] + st["w"] / 2 + 0.8, pad["y"] - 0.6, tag, 1.6, 0.3)
                else:
                    p.text(pad["x"] - st["w"] / 2 - 0.8 - 0.7 * len(tag), pad["y"] - 0.6,
                           tag, 1.6, 0.3)
            elif pad["x"] < 0:
                p.text(pad["x"] - 1.6 - 0.7 * len(tag), pad["y"] - 0.6, tag, 1.6, 0.3)
            else:
                p.text(pad["x"] + 1.6, pad["y"] - 0.6, tag, 1.6, 0.3)
        p.text(-mod["w"] / 2, mod["h"] / 2 + 5.0,
               "%s   %.1f x %.1f mm   holes %.1f mm"
               % (name, mod["w"], mod["h"], mod["hole_d"]), 2.6)
        if st:
            foot = ("pads %s   %.1f x %.1f mm   slot %.1f x %.1f mm (origin = bushing)"
                    % (" ".join(q["name"] for q in mod["pads"]),
                       st["w"], st["h"], st["drill"], st["slot"]))
        else:
            foot = "%d pads on %.2f mm" % (len(mod["pads"]), model["pad"]["pitch"])
        p.text(-mod["w"] / 2, -mod["h"] / 2 - 6.0, foot, 2.2, 0.2)

    return p


def write_pdf(model, path):
    write_pdf_pages([board_page(model), module_page(model)], path)


def write_pdf_pages(pages, path):
    # ---- write ----------------------------------------------------------- #
    objs = []
    objs.append(b"<< /Type /Catalog /Pages 2 0 R >>")
    kids = " ".join("%d 0 R" % (3 + 2 * i) for i in range(len(pages)))
    objs.append(("<< /Type /Pages /Kids [%s] /Count %d >>" % (kids, len(pages))).encode())
    for i, pg in enumerate(pages):
        objs.append(("<< /Type /Page /Parent 2 0 R /MediaBox [0 0 %.2f %.2f] "
                     "/Resources << /Font << /F1 %d 0 R >> >> /Contents %d 0 R >>"
                     % (pg.w * MM2PT, pg.h * MM2PT, 3 + 2 * len(pages), 4 + 2 * i)).encode())
        body = pg.content().encode("latin-1", "replace")
        objs.append(b"<< /Length %d >>\nstream\n" % len(body) + body + b"\nendstream")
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


# --------------------------------------------------------------------------- #
# DXF
# --------------------------------------------------------------------------- #


class Dxf:
    def __init__(self):
        self.entities = []

    def line(self, layer, x1, y1, x2, y2):
        self.entities.append(
            "0\nLINE\n8\n%s\n10\n%.4f\n20\n%.4f\n30\n0.0\n11\n%.4f\n21\n%.4f\n31\n0.0\n"
            % (layer, x1, y1, x2, y2))

    def circle(self, layer, x, y, r):
        self.entities.append(
            "0\nCIRCLE\n8\n%s\n10\n%.4f\n20\n%.4f\n30\n0.0\n40\n%.4f\n" % (layer, x, y, r))

    def rect(self, layer, x, y, w, h):
        self.line(layer, x, y, x + w, y)
        self.line(layer, x + w, y, x + w, y + h)
        self.line(layer, x + w, y + h, x, y + h)
        self.line(layer, x, y + h, x, y)

    def text(self, layer, x, y, size, s):
        self.entities.append(
            "0\nTEXT\n8\n%s\n10\n%.4f\n20\n%.4f\n30\n0.0\n40\n%.3f\n1\n%s\n"
            % (layer, x, y, size, s))

    def save(self, path):
        layers = ["CUT", "PAD", "REF", "TEXT"]
        out = ["0\nSECTION\n2\nHEADER\n0\nENDSEC\n", "0\nSECTION\n2\nTABLES\n"]
        out.append("0\nTABLE\n2\nLAYER\n70\n%d\n" % len(layers))
        for name in layers:
            out.append("0\nLAYER\n2\n%s\n70\n0\n62\n7\n6\nCONTINUOUS\n" % name)
        out.append("0\nENDTAB\n0\nENDSEC\n")
        out.append("0\nSECTION\n2\nENTITIES\n")
        out.extend(self.entities)
        out.append("0\nENDSEC\n0\nEOF\n")
        with open(path, "w", encoding="ascii") as fh:
            fh.write("".join(out))


def write_dxf(model, path):
    b = model["board"]
    dx = Dxf()
    w, h, r = b["w"], b["h"], b["corner_r"]
    dx.line("CUT", r, 0, w - r, 0)
    dx.line("CUT", w, r, w, h - r)
    dx.line("CUT", w - r, h, r, h)
    dx.line("CUT", 0, h - r, 0, r)
    for cx, cy, a0, a1 in ((r, r, 180, 270), (w - r, r, 270, 360),
                           (w - r, h - r, 0, 90), (r, h - r, 90, 180)):
        steps = 12
        for i in range(steps):
            t0 = math.radians(a0 + (a1 - a0) * i / steps)
            t1 = math.radians(a0 + (a1 - a0) * (i + 1) / steps)
            dx.line("CUT", cx + r * math.cos(t0), cy + r * math.sin(t0),
                    cx + r * math.cos(t1), cy + r * math.sin(t1))
    for hx, hy in b["mount_holes"]:
        dx.circle("CUT", hx, hy, b["mount_hole_d"] / 2)
    dsp = model["display"]
    for hx, hy in dsp["holes"]:
        dx.circle("CUT", hx, hy, dsp["hole_d"] / 2)
    body = dsp["body"]
    dx.rect("REF", body["x"], body["y"], body["w"], body["h"])
    ap = dsp["aperture"]
    dx.rect("REF", ap["x"], ap["y"], ap["w"], ap["h"])
    dx.text("TEXT", ap["x"] + 2.0, ap["y"] + ap["h"] + 1.0, 2.0, "DISPLAY WINDOW (PCB 1)")

    for pl in model["placements"]:
        mod = model["modules"][pl["module"]]
        rot = float(pl.get("rot", 0.0)) % 180
        mw, mh = (mod["h"], mod["w"]) if rot == 90 else (mod["w"], mod["h"])
        dx.rect("REF", pl["x"] - mw / 2, pl["y"] - mh / 2, mw, mh)
        dx.text("TEXT", pl["x"] - mw / 2, pl["y"] + mh / 2 + 1.0, 1.6,
                "%s %s" % (pl["ref"], pl["module"]))
        for hx, hy in abs_holes(pl, mod):
            dx.circle("CUT", hx, hy, mod["hole_d"] / 2)
        for pad in abs_pads(pl):
            if pad.get("w"):
                dx.rect("PAD", pad["x"] - pad["w"] / 2, pad["y"] - pad["h"] / 2,
                        pad["w"], pad["h"])
                if pad.get("slot"):
                    sl = max(pad["drill"], pad["slot"])
                    sw = min(pad["drill"], pad["slot"])
                    if pad["w"] >= pad["h"]:
                        dx.rect("PAD", pad["x"] - sl / 2, pad["y"] - sw / 2, sl, sw)
                    else:
                        dx.rect("PAD", pad["x"] - sw / 2, pad["y"] - sl / 2, sw, sl)
            else:
                dx.circle("PAD", pad["x"], pad["y"], model["pad"]["dia"] / 2)

    for con in model["connectors"]:
        rot = float(con.get("rot", 0.0)) % 180
        span = (con["pins"] - 1) * model["pad"]["pitch"] + 2.54
        if rot == 90:
            dx.rect("REF", con["x"] - 1.27, con["y"] - span / 2, 2.54, span)
        else:
            dx.rect("REF", con["x"] - span / 2, con["y"] - 1.27, span, 2.54)
        dx.text("TEXT", con["x"] - 3.0, con["y"] - (span / 2 + 2.0 if rot == 90 else 2.5), 1.6,
                "%s 1x%d" % (con["ref"], con["pins"]))
        for pad in abs_pads(con):
            dx.circle("PAD", pad["x"], pad["y"], model["pad"]["dia"] / 2)
    dx.save(path)


# --------------------------------------------------------------------------- #
# KiCad PCB
# --------------------------------------------------------------------------- #


def write_kicad(model, path):
    b = model["board"]
    H = b["h"]

    def ky(y):
        return H - y

    nets = model["nets"]
    code = {n: i + 1 for i, n in enumerate(nets)}

    out = []
    a = out.append
    a("(kicad_pcb (version 20241229) (generator \"gen_backplane.py\") (generator_version \"9.0\")")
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
    a("  (setup (pad_to_mask_clearance 0) (allow_soldermask_bridges_in_footprints no))")
    a("  (net 0 \"\")")
    for n in nets:
        a("  (net %d \"%s\")" % (code[n], n))

    def gline(x1, y1, x2, y2):
        a("  (gr_line (start %.4f %.4f) (end %.4f %.4f) (stroke (width 0.1) (type solid)) (layer \"Edge.Cuts\") (uuid \"%s\"))"
          % (x1, ky(y1), x2, ky(y2), uid("line", x1, y1, x2, y2)))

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

    w, h, r = b["w"], b["h"], b["corner_r"]
    gline(r, 0, w - r, 0)
    gline(w, r, w, h - r)
    gline(w - r, h, r, h)
    gline(0, h - r, 0, r)
    garc(r, r, r, 180, 270)
    garc(w - r, r, r, 270, 360)
    garc(w - r, h - r, r, 0, 90)
    garc(r, h - r, r, 90, 180)
    for hx, hy in b["mount_holes"]:
        a("  (gr_circle (center %.4f %.4f) (end %.4f %.4f) (stroke (width 0.1) (type solid)) (fill none) (layer \"Edge.Cuts\") (uuid \"%s\"))"
          % (hx, ky(hy), hx + b["mount_hole_d"] / 2, ky(hy), uid("mount", hx, hy)))
    pad_d = model["pad"]["dia"]
    drill = model["pad"]["drill"]

    def footprint(ref, name, x, y, pads, holes, mw, mh, rot=0.0, numeric=True):
        a("  (footprint \"PCB2:%s\" (layer \"F.Cu\")" % name)
        a("    (uuid \"%s\")" % uid("fp", ref))
        a("    (at %.4f %.4f%s)" % (x, ky(y), (" %.1f" % rot) if rot else ""))
        a("    (attr through_hole)")
        a("    (property \"Reference\" \"%s\" (at 0 %.3f) (layer \"F.Fab\") (uuid \"%s\") "
          "(effects (font (size 1 1) (thickness 0.15)) hide))"
          % (ref, -(mh / 2 + 2.0), uid("prop", ref, "Reference")))
        a("    (property \"Value\" \"%s\" (at 0 %.3f) (layer \"F.Fab\") (uuid \"%s\") "
          "(effects (font (size 1 1) (thickness 0.15)) hide))"
          % (name, mh / 2 + 2.0, uid("prop", ref, "Value")))
        # the body outline is drawn once for all parts, below, at true size
        for i, p in enumerate(pads):
            st = p.get("style")
            pname = str(i + 1) if numeric else p["name"]
            if st:
                a("    (pad \"%s\" thru_hole %s (at %.4f %.4f)"
                  % (pname, st.get("shape", "rect"), p["x"], -p["y"]))
                drill_s = ("(drill oval %.4f %.4f)" % (st["drill"], st["slot"])
                           if st.get("slot") else "(drill %.4f)" % st["drill"])
                a("      (size %.4f %.4f) %s (layers \"*.Cu\" \"*.Mask\")"
                  % (st["w"], st["h"], drill_s))
                if st.get("shape") == "roundrect":
                    a("      (roundrect_rratio 0.25)")
            else:
                a("    (pad \"%d\" thru_hole circle (at %.4f %.4f)" % (i + 1, p["x"], -p["y"]))
                a("      (size %.4f %.4f) (drill %.4f) (layers \"*.Cu\" \"*.Mask\")"
                  % (pad_d, pad_d, drill))
            if p.get("net"):
                a("      (net %d \"%s\")" % (code[p["net"]], p["net"]))
            a("      (uuid \"%s\")" % uid("pad", ref, i))
            a("    )")
        for i, (hx, hy) in enumerate(holes):
            a("    (pad \"\" np_thru_hole circle (at %.4f %.4f)" % (hx, -hy))
            a("      (size %.4f %.4f) (drill %.4f) (layers \"*.Cu\" \"*.Mask\")"
              % (model["modules"][name]["hole_d"], model["modules"][name]["hole_d"],
                 model["modules"][name]["hole_d"]))
            a("      (uuid \"%s\")" % uid("hole", ref, i))
            a("    )")
        a("  )")

    for pl in model["placements"]:
        mod = model["modules"][pl["module"]]
        rot = float(pl.get("rot", 0.0)) % 180
        mw, mh = (mod["h"], mod["w"]) if rot == 90 else (mod["w"], mod["h"])
        footprint(pl["ref"], pl["module"], pl["x"], pl["y"], pl["pads"],
                  abs_holes(pl, mod) and mod["holes"], mw, mh,
                  rot=float(pl.get("rot", 0.0)), numeric=mod["numeric_pads"])

    for con in model["connectors"]:
        rot = float(con.get("rot", 0.0))
        span = (con["pins"] - 1) * model["pad"]["pitch"] + 2.54
        # local box: pads along +X; the placement rotation turns the whole footprint
        footprint(con["ref"], "HDR-1x%d-2.54" % con["pins"], con["x"], con["y"],
                  con["pads"], [], span, 2.54, rot)

    # the WT32-SC01 Plus screen, as one footprint: the body and the window in
    # PCB 1 on the fab layer, the four screw holes as NPTH pads, the casing
    # outline on the silkscreen and a courtyard
    dsp = model["display"]
    db = dsp["body"]
    scx, scy = db["x"] + db["w"] / 2.0, db["y"] + db["h"] / 2.0

    def fp(x, y):
        return x - scx, scy - y

    cl = 0.25
    sx1, sy1 = max(db["x"], cl), max(db["y"], cl)
    sx2, sy2 = min(db["x"] + db["w"], b["w"] - cl), min(db["y"] + db["h"], b["h"] - cl)
    a("  (footprint \"PCB2:SC01Plus\" (layer \"F.Cu\")")
    a("    (uuid \"%s\")" % uid("fp", "D1"))
    a("    (at %.4f %.4f)" % (scx, ky(scy)))
    a("    (attr through_hole)")
    a("    (property \"Reference\" \"D1\" (at 0 %.3f) (layer \"F.Fab\") (uuid \"%s\") "
      "(effects (font (size 1 1) (thickness 0.15)) hide))"
      % (db["h"] / 2 + 2.0, uid("prop", "D1", "Reference")))
    a("    (property \"Value\" \"WT32-SC01 Plus\" (at 0 %.3f) (layer \"F.Fab\") "
      "(uuid \"%s\") (effects (font (size 1 1) (thickness 0.15)) hide))"
      % (-(db["h"] / 2 + 2.0), uid("prop", "D1", "Value")))
    for i, (hx, hy) in enumerate(dsp["holes"]):
        px, py = fp(hx, hy)
        a("    (pad \"\" np_thru_hole circle (at %.4f %.4f)" % (px, py))
        a("      (size %.4f %.4f) (drill %.4f) (layers \"*.Cu\" \"*.Mask\")"
          % (dsp["hole_d"], dsp["hole_d"], dsp["hole_d"]))
        a("      (uuid \"%s\")" % uid("hole", "D1", i))
        a("    )")
    # body and window at true size on the fab layer
    for rect, tag in ((db, "body"), (dsp["aperture"], "window")):
        x1, y1 = fp(rect["x"], rect["y"] + rect["h"])
        x2, y2 = fp(rect["x"] + rect["w"], rect["y"])
        a("    (fp_rect (start %.4f %.4f) (end %.4f %.4f) (stroke (width 0.1) (type solid)) "
          "(fill none) (layer \"F.Fab\") (uuid \"%s\"))"
          % (x1, y1, x2, y2, uid("fab", "D1", tag)))
    # casing outline on the silkscreen, kept clear of the board edge, and the
    # courtyard that goes with it
    x1, y1 = fp(sx1, sy2)
    x2, y2 = fp(sx2, sy1)
    a("    (fp_rect (start %.4f %.4f) (end %.4f %.4f) (stroke (width 0.15) (type solid)) "
      "(fill none) (layer \"F.SilkS\") (uuid \"%s\"))"
      % (x1, y1, x2, y2, uid("silk", "D1", "body")))
    a("    (fp_rect (start %.4f %.4f) (end %.4f %.4f) (stroke (width 0.05) (type solid)) "
      "(fill none) (layer \"F.CrtYd\") (uuid \"%s\"))"
      % (x1, y1, x2, y2, uid("crtyd", "D1")))
    tx, ty = fp(sx1 + 8.0, sy1 + 1.8)
    a("    (fp_text user \"D1 SC01 PLUS\" (at %.4f %.4f) (layer \"F.SilkS\") (uuid \"%s\") "
      "(effects (font (size 1 1) (thickness 0.15))))"
      % (tx, ty, uid("txt", "D1")))
    a("  )")

    # module and socket bodies at true size: exact on F.Fab, on the silkscreen
    # too but kept 0.25 mm inside the board edge
    boxes = []
    for pl in model["placements"]:
        mod = model["modules"][pl["module"]]
        rot = float(pl.get("rot", 0.0)) % 180
        bw, bh = (mod["h"], mod["w"]) if rot == 90 else (mod["w"], mod["h"])
        boxes.append((pl["ref"], pl["x"] - bw / 2, pl["y"] - bh / 2, bw, bh))
    for con in model["connectors"]:
        rot = float(con.get("rot", 0.0)) % 180
        span = (con["pins"] - 1) * model["pad"]["pitch"] + 2.54
        bw, bh = (2.54, span) if rot == 90 else (span, 2.54)
        boxes.append((con["ref"], con["x"] - bw / 2, con["y"] - bh / 2, bw, bh))
    # the jacks have wide pads right at their keep-out edge, so their keep-out goes
    # on the courtyard layer and the silkscreen outline leaves out every edge that
    # would come closer than 0.6 mm to one of those pads
    no_silk = {pl["ref"] for pl in model["placements"]
               if model["modules"][pl["module"]].get("pad_style")}
    place_by_ref = {pl["ref"]: pl for pl in model["placements"]}
    cl = 0.25
    for ref, bx, by, bw, bh in boxes:
        a("  (gr_rect (start %.4f %.4f) (end %.4f %.4f) (stroke (width 0.12) (type solid)) (fill none) (layer \"F.Fab\") (uuid \"%s\"))"
          % (bx, ky(by + bh), bx + bw, ky(by), uid("body", ref)))
        x1, y1 = max(bx, cl), max(by, cl)
        x2, y2 = min(bx + bw, b["w"] - cl), min(by + bh, b["h"] - cl)
        if x2 - x1 > 0.2 and y2 - y1 > 0.2:
            if ref in no_silk:
                # keep-out on the courtyard, and an open silk outline on top of it
                a("  (gr_rect (start %.4f %.4f) (end %.4f %.4f) (stroke (width 0.05) (type solid)) (fill none) (layer \"F.CrtYd\") (uuid \"%s\"))"
                  % (x1, ky(y2), x2, ky(y1), uid("crtyd", ref)))
                pads = abs_pads(place_by_ref[ref])
                edges = ((x1, y2, x2, y2), (x2, y2, x2, y1),
                         (x2, y1, x1, y1), (x1, y1, x1, y2))
                for k, (ex1, ey1, ex2, ey2) in enumerate(edges):
                    near = False
                    for p in pads:
                        hw = (p["w"] or 1.8) / 2.0 + 0.1
                        hh = (p["h"] or 1.8) / 2.0 + 0.1
                        if abs(ex1 - ex2) < 1e-9:            # vertical edge
                            near = near or (abs(p["x"] - ex1) < hw + 0.6
                                            and min(ey1, ey2) - hh < p["y"] < max(ey1, ey2) + hh)
                        else:                               # horizontal edge
                            near = near or (abs(p["y"] - ey1) < hh + 0.6
                                            and min(ex1, ex2) - hw < p["x"] < max(ex1, ex2) + hw)
                    if near:
                        continue
                    a("  (gr_line (start %.4f %.4f) (end %.4f %.4f) (stroke (width 0.15) (type solid)) (layer \"F.SilkS\") (uuid \"%s\"))"
                      % (ex1, ky(ey1), ex2, ky(ey2), uid("silk", ref, k)))
            else:
                a("  (gr_rect (start %.4f %.4f) (end %.4f %.4f) (stroke (width 0.15) (type solid)) (fill none) (layer \"F.SilkS\") (uuid \"%s\"))"
                  % (x1, ky(y2), x2, ky(y1), uid("silk", ref)))

    # silk labels: module name in the middle of the body, pin name beside each pad
    def stext(x, y, s, size=0.8, rot=0.0, tag=""):
        a("  (gr_text \"%s\" (at %.4f %.4f%s) (layer \"F.SilkS\") (uuid \"%s\")"
          % (s, x, ky(y), (" %.1f" % rot) if rot else "", uid("txt", tag)))
        a("    (effects (font (size %.2f %.2f) (thickness %.2f)))" % (size, size, 0.15 * size))
        a("  )")

    for pl in model["placements"]:
        mod = model["modules"][pl["module"]]
        rot = float(pl.get("rot", 0.0)) % 360
        # the module name sits at its own offset (name_dy): on the AS5600 the pin
        # names fill the middle, so the name runs flat in the free band above the
        # top pin row and a + cross marks the chip (and so the magnet) centre
        stext(pl["x"], pl["y"] + mod["name_dy"], "%s %s" % (pl["ref"], pl["module"]), 1.0,
              0.0, pl["ref"])
        if mod["chip_mark"] > 0.0:
            cx = pl["x"] + mod["chip_dx"]
            cy = pl["y"] + mod["chip_dy"]
            k = mod["chip_mark"]
            a("  (gr_line (start %.4f %.4f) (end %.4f %.4f) (stroke (width 0.15) (type solid)) (layer \"F.SilkS\") (uuid \"%s\"))"
              % (cx - k, ky(cy), cx + k, ky(cy), uid("chip", pl["ref"], "x")))
            a("  (gr_line (start %.4f %.4f) (end %.4f %.4f) (stroke (width 0.15) (type solid)) (layer \"F.SilkS\") (uuid \"%s\"))"
              % (cx, ky(cy - k), cx, ky(cy + k), uid("chip", pl["ref"], "y")))
        for i, (local, pad) in enumerate(zip(pl["pads"], abs_pads(pl))):
            lx, ly = local["x"], local["y"]
            if rot == 90:
                lx, ly = -ly, lx
            elif rot == 180:
                lx, ly = -lx, -ly
            elif rot == 270:
                lx, ly = ly, -lx
            if pl["module"] == "AS5600":
                # AS5600: the names stay flat and step across its two short rows
                off = 3.8 if len(local["name"]) >= 4 else 2.2
                stext(pad["x"] - off * (1.0 if lx > 0 else -1.0), pad["y"], local["name"],
                      0.8, 0.0, "%s.%s" % (pl["ref"], local["name"]))
            elif mod.get("flat_names"):
                # the 3.5 mm jack, turned 90 degrees: names sit flat above the pads
                stext(pad["x"], pad["y"] + 2.3, local["name"], 0.8, 0.0,
                      "%s.%s" % (pl["ref"], local["name"]))
            else:
                # every other module: the name runs up the board, 1.6 mm from the
                # pad and toward the middle, so it clears its neighbours
                s = 1.0 if ly > 0 else -1.0
                ty = pad["y"] - s * (1.6 + 0.4 * len(local["name"]))
                stext(pad["x"], ty, local["name"], 0.8, 90.0,
                      "%s.%s" % (pl["ref"], local["name"]))

    for con in model["connectors"]:
        rot = float(con.get("rot", 0.0)) % 360
        names = con.get("names")
        # short silk label: LED_DATA shows as DIN, EXT_IO1..6 as IO1..6
        labels = [n.replace("LED_DATA", "DIN").replace("EXT_", "") for n in names] if names \
            else [str(i + 1) for i in range(len(con["pads"]))]
        if con.get("desc"):
            stext(con["x"], con["y"] - 6.0, "%s %s" % (con["ref"], con["desc"]), 1.0, 0.0,
                  "%s.name" % con["ref"])
        for i, pad in enumerate(abs_pads(con)):
            if con.get("desc"):
                # the SC01 extended IO header: flat row, so the names run up
                stext(pad["x"], pad["y"] + 1.6 + 0.4 * len(labels[i]), labels[i], 0.8, 90.0,
                      "%s.%d" % (con["ref"], i))
                continue
            if rot == 90:
                tx, ty = pad["x"] + 3.4, pad["y"]
            else:
                # a row of three-letter names alternates between two lines
                off = 3.9 if max(len(s) for s in labels) >= 3 and i % 2 else 2.4
                tx, ty = pad["x"], pad["y"] - off
            stext(tx, ty, labels[i], 0.8, 0.0, "%s.%d" % (con["ref"], i))

    a(")")
    with open(path, "w", encoding="utf-8", newline="\n") as fh:
        fh.write("\n".join(out) + "\n")


# --------------------------------------------------------------------------- #
# placement CSV
# --------------------------------------------------------------------------- #


def write_csv(model, path):
    rows = []
    db = model["display"]["body"]
    rows.append(("D1", "WT32-SC01 Plus", "SC01Plus", "front",
                 db["x"] + db["w"] / 2.0, db["y"] + db["h"] / 2.0, "0"))
    for pl in model["placements"]:
        rows.append((pl["ref"], pl["module"], "%s-2.54" % pl["module"],
                     "front", pl["x"], pl["y"], "%g" % float(pl.get("rot", 0.0))))
    for con in model["connectors"]:
        rows.append((con["ref"], "HDR-1x%d" % con["pins"], "HDR-1x%d-2.54" % con["pins"],
                     "front", con["x"], con["y"], "%g" % float(con.get("rot", 0.0))))
    with open(path, "w", encoding="utf-8", newline="") as fh:
        wr = csv.writer(fh)
        wr.writerow(["refdes", "value", "footprint", "side", "x_mm", "y_mm", "rotation_deg"])
        wr.writerow(["# x/y are board space: origin bottom-left of the outline, +Y up (front view)"])
        for r in rows:
            wr.writerow([r[0], r[1], r[2], r[3], "%.3f" % r[4], "%.3f" % r[5], r[6]])


# --------------------------------------------------------------------------- #
# verify
# --------------------------------------------------------------------------- #


def verify(model):
    errs = []
    with open(DXF_PATH, "r", encoding="ascii") as fh:
        dx = fh.read()
    with open(PCB_PATH, "r", encoding="utf-8") as fh:
        pcb = fh.read()

    if dx.count("\nCIRCLE\n") < len(model["placements"]) + len(model["connectors"]):
        errs.append("DXF is missing module pads")
    if "PCB2:AS5600" in pcb and pcb.count("PCB2:AS5600") != 8:
        errs.append("kicad_pcb does not hold 8 AS5600 modules")
    if pcb.count("PCB2:TCA9548A") != 1:
        errs.append("kicad_pcb does not hold the TCA9548A module")
    if pcb.count("PCB2:MPR121") != 4:
        errs.append("kicad_pcb does not hold 4 MPR121 modules")
    njacks = sum(1 for pl in model["placements"] if pl["module"] == "PJ366ST")
    if pcb.count("PCB2:PJ366ST") != njacks:
        errs.append("kicad_pcb does not hold the %d PJ366ST jacks" % njacks)
    if pcb.count("(drill oval 1.6000 0.6000)") != 3 * njacks:
        errs.append("the %d jacks must carry %d oval slots of 1.6 x 0.6 mm"
                    % (njacks, 3 * njacks))
    for n in ("T", "R", "S"):
        if pcb.count('(pad "%s" thru_hole roundrect' % n) != njacks:
            errs.append("kicad_pcb is missing the %s pad of a jack" % n)
    for pl in model["placements"]:
        if pl["module"] != "PJ366ST":
            continue
        pos = {q["name"]: (q["x"], q["y"]) for q in abs_pads(pl)}
        if sorted(pos) != ["R", "S", "T"]:
            errs.append("%s does not carry the T R S pads" % pl["ref"])
            continue
        d1 = math.hypot(pos["T"][0] - pos["R"][0], pos["T"][1] - pos["R"][1])
        d2 = math.hypot(pos["R"][0] - pos["S"][0], pos["R"][1] - pos["S"][1])
        if abs(d1 - 8.30) > 0.01 or abs(d2 - 3.10) > 0.01:
            errs.append("%s jack pads are %.2f / %.2f mm apart, not 8.30 / 3.10"
                        % (pl["ref"], d1, d2))
    for name in ("HDR-1x12-2.54", "HDR-1x3-2.54", "HDR-1x8-2.54"):
        if pcb.count("PCB2:%s" % name) < 1:
            errs.append("kicad_pcb is missing %s" % name)
    if pcb.count("(layer \"Edge.Cuts\")") < 12:
        errs.append("kicad_pcb edge cuts look incomplete (8 outline + 4 mount holes)")
    if pcb.count("PCB2:SC01Plus") != 1:
        errs.append("kicad_pcb does not hold the SC01Plus display footprint")
    if pcb.count("np_thru_hole") != 4:
        errs.append("the SC01Plus footprint must hold 4 NPTH screw holes")
    if dx.count("CIRCLE\n8\nCUT") < 8:
        errs.append("DXF is missing board or display holes")
    if pcb.count("(layer \"F.SilkS\")") < 218:
        errs.append("kicad_pcb is missing module body outlines or silk labels")
    for pl in model["placements"]:
        if pl["module"] != "AS5600":
            continue
        for axis in ("x", "y"):
            if pcb.count(uid("chip", pl["ref"], axis)) != 1:
                errs.append("kicad_pcb is missing the + mark on the chip centre of %s"
                            % pl["ref"])
    for n in ("5V", "3V3", "GND", "SDA", "SCL", "SCL_C7", "SDA_C7", "ELE3_11", "LED_DATA",
              "EXT_IO1", "EXT_IO6", "J7_T", "J8_S"):
        if "\"%s\"" % n not in pcb:
            errs.append("kicad_pcb is missing the %s net" % n)
    return errs


# --------------------------------------------------------------------------- #
# main
# --------------------------------------------------------------------------- #


def main(argv):
    m = load()
    model = build(m)
    errs = validate(model)
    if errs:
        print("mech.json is not buildable:")
        for e in errs:
            print("  - %s" % e)
        return 1
    if len(argv) > 1 and argv[1] == "verify":
        errs = verify(model)
        if errs:
            for e in errs:
                print("  - %s" % e)
            return 1
        print("verify: DXF and KiCad contents match mech.json")
        return 0

    b = model["board"]
    print("SC01 PCB 2 - module backplane")
    print("  board      %.3f x %.3f mm, R%.1f, %.1f mm, %d layers"
          % (b["w"], b["h"], b["corner_r"], b["thickness"], b["layers"]))
    print("  modules    %d AS5600, 1 TCA9548A, 4 MPR121, %d headers"
          % (sum(1 for p in model["placements"] if p["module"] == "AS5600"),
             len(model["connectors"])))
    for name in ("AS5600", "TCA9548A", "MPR121"):
        mod = model["modules"][name]
        print("    %-9s %.1f x %.1f mm, %d pads, %d holes"
              % (name, mod["w"], mod["h"], len(mod["pads"]), len(mod["holes"])))
    print("  nets       %d" % len(model["nets"]))
    write_pdf(model, PDF_PATH)
    write_dxf(model, DXF_PATH)
    write_kicad(model, PCB_PATH)
    write_csv(model, CSV_PATH)
    for p in (PDF_PATH, DXF_PATH, PCB_PATH, CSV_PATH):
        print("  wrote %s (%d bytes)" % (os.path.basename(p), os.path.getsize(p)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
