"""Generate firmware/esphome/mars14-demo.yaml - the LCARS menu demo for M.A.R.S. 14.

The demo rebuilds the UI sketches (docs/ui/mockups.html, 480 x 320 landscape) in ESPHome LVGL:
the menus are clickable, a few "show" screens are animated with sample data and the spirit level
uses the real QMI8658 motion sensor on the board.

Run with the ESPHome venv python:  %LOCALAPPDATA%\\esphome-venv\\Scripts\\python.exe tools\\gen_demo.py
"""
import math
import re
from pathlib import Path

import yaml

OUT = Path(__file__).resolve().parent.parent / "firmware" / "esphome" / "mars14-demo.yaml"

# LCARS colours (same as the mockups)
OR, PE, LI, BL, RD = 0xFF9900, 0xFFCC99, 0xCC99CC, 0x9999FF, 0xCC6666
ZW, PANEEL, GROEN, GRIJS = 0x000000, 0x1C1C26, 0x66CC66, 0x555566


class Lambda(str):
    pass


def _cast(code):
    """ESPHome declares widget ids with their own LVGL types (lv_label_t *, lv_button_t *, ...);
    the LVGL 9 C functions want lv_obj_t *, so cast every id() that is passed into an lv_ call."""
    for fn in ("lv_label_set_text", "lv_obj_set_style_bg_color", "lv_obj_get_child", "lv_obj_set_pos",
               "lv_obj_set_style_text_color", "lv_obj_set_style_border_width", "lv_obj_set_style_border_color"):
        code = code.replace(f"{fn}(id(", f"{fn}((lv_obj_t *) id(")
    return code


def _lambda_repr(dumper, data):
    return dumper.represent_scalar("!lambda", _cast(str(data)), style="|")


class Dumper(yaml.SafeDumper):
    pass


Dumper.add_representer(Lambda, _lambda_repr)


class Secret(str):
    """written as  !secret name  (value comes from secrets.yaml, which is not in git)"""


Dumper.add_representer(Secret, lambda dumper, data: dumper.represent_scalar("!secret", str(data)))
Dumper.ignore_aliases = lambda self, data: True   # write shared actions (the key click) out in full, no &id/*id


# C helper for lambdas: Dutch decimal comma in a formatted number
KOMMA = "auto komma = [](char *b) { for (char *p = b; *p; p++) if (*p == '.') *p = ','; };\n"

# C helper: power status from the AXP2101 PMU on the board (I2C 0x34). Gives usb, bat, pct (-1 = unknown) and
# accu_h = rough hours on the battery while streaming. On the battery pct comes from the measured voltage (accu_pct,
# see accu_lambda); on USB from the AXP2101 fuel gauge, which never reaches 100 %, so "charge done" counts as 100 %.
# Measured 18-12-2026: 3 h 33 min of radio streaming from full until the 3.44 V shut-down point.
ACCU_UUR = 3.5
# average voltage under load -> % (same test, time left until the shut-down point). Only valid for this battery and
# its wiring (~0.8-1 ohm in series): measure again after a repair.
ACCU_LEEG_V = 3.44
ACCU_CURVE = [(ACCU_LEEG_V, 0), (3.450, 12), (3.463, 20), (3.480, 30), (3.505, 42), (3.542, 60), (3.565, 70),
              (3.603, 80), (3.633, 90), (3.700, 100)]
AXP_C = f"""auto axp = [](uint8_t reg) -> int {{
  uint8_t v = 0;
  return id(i2c_bus)->write_readv(0x34, &reg, 1, &v, 1) == i2c::ERROR_OK ? v : -1;
}};
int s1 = axp(0x00);                        // PMU status 1: bit 5 = VBUS (USB) good, bit 3 = battery present
bool usb = s1 >= 0 && (s1 & 0x20);
bool bat = s1 >= 0 && (s1 & 0x08);
int s2 = axp(0x01);                        // PMU status 2: bits 6:5 = 01 charging, bits 2:0 = 4 charge done
bool laadt = s2 >= 0 && ((s2 >> 5) & 3) == 1;
int pct = -1;
if (bat && !usb) pct = id(accu_pct);       // on the battery: from the average voltage
else if (bat) {{
  pct = axp(0xA4);                         // on USB: fuel gauge 0..100 %
  if (pct > 100) pct = -1;
  if (s2 >= 0 && (s2 & 7) == 4) pct = 100;
  else if (pct > 99) pct = 99;
}}
float accu_h = pct >= 0 ? pct / 100.0f * {ACCU_UUR}f : 0.0f;
"""
# time left as text in b: whole hours, below 1 hour in steps of 10 minutes
ACCU_TIJD = """auto accu_tijd = [](float h, char *q, size_t n) {
  if (h >= 0.95f) snprintf(q, n, "CA. %.0f U", h);
  else snprintf(q, n, "CA. %d MIN", std::max(10, (int) (h * 6.0f + 0.5f) * 10));
};
"""

# ZUINIG (2.3): sensors measure less often -> less current (also applied at boot when it was on)
ZUINIG_C = """{
  bool z = id(zuinig);
  id(sht_comp)->set_update_interval(z ? 10000 : 2000); id(sht_comp)->stop_poller(); id(sht_comp)->start_poller();
  id(imu)->set_update_interval(z ? 200 : 20); id(imu)->stop_poller(); id(imu)->start_poller();
  id(mlx)->set_rate_now(z ? 1 : 3);          // thermal camera: 1 Hz instead of 4 Hz sub-pages
  id(laser)->set_im_now(z ? 1000 : 60);      // laser: one measurement per second
}
"""
# 3 MEDIA side label: free space on the micro-SD (counted in the background by mars_audio)
SD_TOON = """{
  float v = id(mars)->free_mb_cached();
  char sb[24];
  if (v < 0) snprintf(sb, sizeof(sb), "SD\\nTELLEN"); else snprintf(sb, sizeof(sb), "SD\\n%.1f GB", v / 1024.0f);
  for (char *q = sb; *q; q++) if (*q == '.') *q = ',';
  lv_label_set_text((lv_obj_t *) id(zl_media_2), sb);
}
"""
# 3.1 RECORDER: maximum recording time per memory slot (1 / 5 / 15 min)
DUUR_TOON = """id(mars)->set_max_rec_s(id(rec_max) * 60.0f);
{
  char db_[16];
  snprintf(db_, sizeof(db_), "DUUR\\n%d MIN", id(rec_max));
  lv_label_set_text((lv_obj_t *) id(zl_rec_0), db_);
}
"""


def hexc(c):
    return f"0x{c:06X}"


# fonts for the canvas drawings (mars_teken.h)
MT_FONTS = "".join(f"mt::F{n} = id(f{n})->get_lv_font();\n" for n in (12, 15, 18, 24, 30, 44))
DONKER = 0x2A2A38


def doek(cid, x, y, w, h, **extra):
    """canvas (RGB565, buffer in PSRAM) for the drawings in mars_teken.h"""
    d = {"id": cid, "x": x, "y": y, "width": w, "height": h}
    d.update(extra)
    return {"canvas": d}


# ---------------------------------------------------------------- widget helpers
def blok(x, y, w, h, kleur, r=0, **extra):
    d = {"x": x, "y": y, "width": w, "height": h, "bg_color": hexc(kleur), "radius": r,
         "clickable": False, "scrollable": False}
    d.update(extra)
    return {"obj": d}


def label(tekst, x=0, y=0, font="f15", kleur=0xFFFFFF, align=None, **extra):
    d = {"text": tekst, "text_font": font, "text_color": hexc(kleur)}
    if align:
        d["align"] = align
    d["x"], d["y"] = x, y
    d.update(extra)
    return {"label": d}


PIEP = {"lambda": Lambda("if (id(piep_aan)) id(mars)->beep();")}   # key click on every button that does something
VOL_PAGINAS = ("media", "rec", "toon", "stream")   # pages with a VOLUME side button
VOL_LABELS = "".join(f'lv_label_set_text(id(vol_lbl_{v}), b);\n' for v in VOL_PAGINAS)
VOL_TOON = ("char b[16];\nsnprintf(b, sizeof(b), \"VOL +\\n%d / 10\", id(vol_niv));\n" + VOL_LABELS)
VOL_PLUS = [{"lambda": Lambda("id(vol_niv) = std::min(10, id(vol_niv) + 1);\n"
                              "id(mars)->set_volume_level(id(vol_niv));\n" + VOL_TOON)}]
VOL_MIN = [{"lambda": Lambda("id(vol_niv) = std::max(1, id(vol_niv) - 1);\n"
                             "id(mars)->set_volume_level(id(vol_niv));\n" + VOL_TOON)}]


def knop(x, y, w, h, kleur, kinderen=(), naar=None, r=0, actie=None, **extra):
    d = {"x": x, "y": y, "width": w, "height": h, "bg_color": hexc(kleur), "radius": r,
         "pressed": {"bg_color": "0xFFFFFF"}, "widgets": list(kinderen)}
    if naar:
        d["on_click"] = [PIEP, {"lvgl.page.show": {"id": naar, "animation": "NONE"}}]
    if actie:
        d["on_click"] = [PIEP] + list(actie)
    if not naar and not actie and extra.get("checkable"):
        d["on_click"] = [PIEP]
    d.update(extra)
    return {"button": d}


def pil(x, y, w, h, kleur, tekst, naar=None, font="f15", tkleur=ZW, actie=None, **extra):
    return knop(x, y, w, h, kleur, [label(tekst, 0, 0, font, tkleur, "CENTER")], naar, r=h // 2,
                actie=actie, **extra)


# ---------------------------------------------------------------- LCARS frame
ZIJ_MIN_H = 50   # px: smallest side button that still works well with a fingertip (~8 mm on this 3.5" screen)


def frame(pid, titel, kleur, kleur2, zij):
    """Elbow top-left, header bars, title with clock, and a side column.
    zij = list of (text, colour, weight, target page or None)."""
    w = []
    # elbow: only the outer top-left corner is rounded
    w += [blok(0, 0, 74, 58, kleur, 30), blok(0, 29, 74, 29, kleur), blok(40, 0, 34, 58, kleur)]
    w += [blok(74, 0, 24, 34, kleur), blok(74, 14, 48, 44, ZW, 18)]
    # header bars (the title label masks them on the right)
    w += [blok(98, 0, 150, 14, kleur), blok(252, 0, 228, 14, kleur2)]
    w.append(label(titel, -2, -6, "f30", kleur, "TOP_RIGHT", bg_color=hexc(ZW), bg_opa="COVER",
                   pad_left=8, pad_right=2, id=f"tt_{pid}"))
    # time (large) + Wi-Fi · HA (small) in the elbow, black on the elbow colour (LCARS style); under the title it
    # was cramped against the first content row at y 42
    w.append(label("--:--", 2, 3, "f24", ZW, width=68, text_align="RIGHT", long_mode="CLIP", id=f"clk_{pid}"))
    w.append(label("DEMO", 2, 36, "f12", ZW, width=68, text_align="RIGHT", long_mode="CLIP", id=f"net_{pid}"))
    # side column
    top, bodem, gap = 62, 318, 4
    # an empty filler block (no text, no action) only needs to be a thin coloured band: the buttons get the room
    zij = [(t, k, min(g, 0.3) if not t and not d else g, d) for t, k, g, d in zij]
    totaal = sum(z[2] for z in zij)
    beschikbaar = bodem - top - gap * (len(zij) - 1)
    y = top
    for i, (tekst, k, gew, doel) in enumerate(zij):
        h = round(beschikbaar * gew / totaal) if i < len(zij) - 1 else bodem - y
        # these side labels show a state, so they get an id (text starts with the key)
        zij_ids = {"PIEP": "piep_lbl", "VOL +": f"vol_lbl_{pid}", "LED": "led_lbl", "PIEK\nVAST": "an_hold_lbl",
                   "LOG": "an_lin_lbl"}
        # every other side label gets a generic id zl_<page>_<index> (status labels are filled by the lambdas)
        extra_id = next(({"id": v} for k2, v in zij_ids.items() if tekst.startswith(k2)), {"id": f"zl_{pid}_{i}"})
        kind = [label(tekst, -4, -2, "f12", ZW, "BOTTOM_RIGHT", text_align="RIGHT", **extra_id)] if tekst else []
        if doel and h < ZIJ_MIN_H:          # a finger needs ~9 mm: warn when a side button gets too small
            print(f"LET OP: zijknop {tekst.replace(chr(10), ' ')!r} op {pid} is {h} px hoog (min. {ZIJ_MIN_H}); "
                  f"maximaal 4 zijknoppen, zet de rest als pillen op het scherm")
        if isinstance(doel, list):          # a list of actions instead of a fixed page
            w.append(knop(0, y, 74, h, k, kind, actie=doel))
        elif doel:
            w.append(knop(0, y, 74, h, k, kind, naar=doel))
        else:
            w.append(blok(0, y, 74, h, k, widgets=kind))
        y += h + gap
    return w


def rij(x, y, w, h, kleur, nummer, titel, sub, naar, stip=False):
    """Menu row: number pill + wide button with title and subtitle (like the mockups)."""
    nw = 46 if len(nummer) <= 1 else 56
    actie = naar if isinstance(naar, list) else None   # a list of actions instead of a page
    naar = None if actie else naar
    items = [knop(x, y, nw, h, kleur, [label(nummer, 0, 0, "f30", ZW, "CENTER")], naar=naar,
                  r=min(18, h // 2), actie=actie)]
    if h >= 52:
        kind = [label(titel, -12, 4, "f24", ZW, "TOP_RIGHT"), label(sub, -12, -4, "f12", ZW, "BOTTOM_RIGHT")]
    else:   # low rows (main menu with 5 rows): smaller title, so title and subtitle never overlap
        kind = [label(titel, -12, 3, "f18", ZW, "TOP_RIGHT"), label(sub, -12, -3, "f12", ZW, "BOTTOM_RIGHT")]
    if stip:   # notification dot; a string = its id (hidden until Home Assistant reports something)
        extra = {"id": stip, "hidden": True} if isinstance(stip, str) else {}
        kind.append(blok(-8, 8, 12, 12, RD, 6, align="TOP_RIGHT", border_width=2, border_color=hexc(ZW), **extra))
    items.append(knop(x + nw + 6, y, w - nw - 6, h, kleur, kind, naar=naar, r=min(18, h // 2), actie=actie))
    return items


PAGES = []


def page(pid, widgets, **extra):
    d = {"id": pid, "bg_color": hexc(ZW), "scrollable": False, "widgets": widgets}
    d.update(extra)
    if pid not in ("p_dev", "p_slaap"):   # remember the page we are on (TERUG on the placeholder, waking up)
        d["on_load"] = [{"lambda": Lambda(f"id(huidige) = {len(PAGES)};")}] + d.get("on_load", [])
    PAGES.append(d)


X0, XW = 84, 392          # content area x and width
TERUG = ("TERUG", RD, 1.2, None)


def terug(naar, kleur=RD):
    return ("TERUG", kleur, 1.2, naar)


# ================================================================ 0 HOOFDMENU
SCHERM_AAN = ("auto c = id(backlight).turn_on();\nc.set_brightness(id(helder) / 100.0f);\nc.perform();\n")
SLAAP = [{"lambda": Lambda("auto c = id(backlight).turn_off();\nc.perform();")},
         {"lvgl.page.show": {"id": "p_slaap", "animation": "NONE"}}]
UIT_VENSTER = "lv_obj_t *o = (lv_obj_t *) id(hm_uit);\n"
# Guest mode: main menu row 5 starts MODI (MODI.BIN: games, clock, guard, lab) in one tap; other programs
# via INSTELLINGEN > SOFTWARE. so_van remembers where the SOFTWARE page was opened from (TERUG = exactly one step).
NAAR_GASTEN = lambda van: [{"lambda": Lambda(f"id(so_van) = {van};")},
                           {"lvgl.page.show": {"id": "p_soft", "animation": "NONE"}}]
GAST_STOP = ("auto *a = id(mars);                    // close files and stop sound before the restart\n"
             "if (a->logging()) a->log_stop();\n"
             "if (a->recording()) a->rec_stop();\n"
             "a->radio_stop();\na->tone_stop();\n"
             "id(gast)->deel(id(helder), id(vol_niv));   // the guest takes over brightness and volume\n")
START_MODI = [{"lambda": Lambda(GAST_STOP + "id(so_van) = 1;\nid(gast)->start_naam(\"MODI.BIN\");")},
              {"lvgl.page.show": {"id": "p_soft", "animation": "NONE"}}]   # shows the progress while writing
w = frame("hoofd", "HOOFDMENU", OR, PE,
          [("INSTEL-\nLINGEN", PE, 1, "p_inst"), ("SLAAP", LI, 1, SLAAP), ("BEWAKING", RD, 1.1, "p_alarm"),
           ("UIT-\nZETTEN", BL, 1.0, [{"lambda": Lambda(UIT_VENSTER + "lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN);")}]),
           ("", OR, 0.3, None)])   # plain orange band (the "14/14 ZINTUIGEN" text only made it restless, Ron 01-12)
# battery symbol + percentage (accu_lambda): outline, pole, fill bar
w += [blok(X0, 18, 40, 20, ZW, 4, border_width=2, border_color=hexc(PE), id="hm_bat_rand"),
      blok(X0 + 40, 23, 4, 10, PE, 1, id="hm_bat_pool"),
      blok(X0 + 4, 22, 32, 12, GROEN, 2, id="hm_bat_vul"),
      label("ACCU --", X0 + 52, 20, "f15", PE, id="hm_bat_t")]
w += [pil(X0, 42, 236, 18, GRIJS, "REGISTRATIE UIT", font="f12", tkleur=ZW, id="hm_reg"),   # real status (reg_lambda)
      label("", -4, 44, "f12", PE, "TOP_RIGHT", id="hm_par")]                                  # chosen parameters
rijen = [(OR, "1", "HUISSYSTEMEN", "HOME ASSISTANT · BEDIENEN EN UITLEZEN", "p_huis", "hm_stip"),
         (BL, "2", "SENSORSCAN", "METEN · GRAFIEK · REGISTREREN", "p_param", False),
         (LI, "3", "MEDIA", "RECORDER · TOON · ANALYSER · STREAMING", "p_media", False),
         (GROEN, "4", "MEETINSTRUMENTEN", "WATERPAS · LASER · IR · STEMAPPARAAT", "p_meet", False),
         (PE, "5", "MODI", "SPELLEN · WACHTPOST · WACHTER · LAB", START_MODI, False)]
for i, (k, n, t, s, naar, stip) in enumerate(rijen):
    w += rij(X0, 66 + i * 51, XW, 47, k, n, t, s, naar, stip)
# UITZETTEN: confirmation window over the content; JA lets the AXP2101 switch the power off (register 0x10 bit 0)
UIT_NU = [{"lambda": Lambda(
              "auto *a = id(mars);\n"
              "if (a->logging()) a->log_stop();          // close the registration file properly\n"
              "if (a->recording()) a->rec_stop();\n"
              "a->radio_stop();\na->tone_stop();\n"
              "lv_label_set_text((lv_obj_t *) id(hm_uit_t), \"M.A.R.S. 14 GAAT UIT ...\");")},
          {"delay": "600ms"},
          {"lambda": Lambda(
              "uint8_t r = 0x10, v = 0;\n"
              "id(i2c_bus)->write_readv(0x34, &r, 1, &v, 1);    // PMU common configuration\n"
              "uint8_t buf[2] = {0x10, (uint8_t) (v | 0x01)};  // bit 0: soft power off\n"
              "id(i2c_bus)->write_readv(0x34, buf, 2, nullptr, 0);")}]
w.append(knop(X0, 40, XW, 278, 0x120808, [
    label("M.A.R.S. 14 UITZETTEN?", 0, 18, "f30", RD, "TOP_MID", id="hm_uit_t"),
    label("OP DE ACCU GAAT ALLES UIT: SCHERM, WIFI, SENSOREN EN BEWAKING.", 0, 70, "f15", PE, "TOP_MID"),
    label("WEER AANZETTEN: DE PWR-KNOP KORT INDRUKKEN.", 0, 94, "f15", PE, "TOP_MID"),
    label("ZIT DE USB-KABEL ERIN, DAN LAADT DE ACCU GEWOON DOOR.", 0, 118, "f12", GRIJS, "TOP_MID"),
    pil(30, 170, 180, 70, RD, "JA, UIT", font="f24", actie=UIT_NU),
    pil(232, 170, 130, 70, GRIJS, "ANNULEER", font="f18", tkleur=0xFFFFFF,
        actie=[{"lambda": Lambda(UIT_VENSTER + "lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);")}])],
    r=14, border_width=3, border_color=hexc(RD), id="hm_uit", hidden=True))
page("p_hoofd", w, on_load=[{"lambda": Lambda(UIT_VENSTER + "lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);\n"
                                              "lv_label_set_text((lv_obj_t *) id(hm_uit_t), \"M.A.R.S. 14 UITZETTEN?\");")}])

# ---------------------------------------------------------------- SLAAP: black page, tap = screen on + back
page("p_slaap", [knop(0, 0, 480, 320, ZW, [label("TIK OF DRUK OP DE AAN/UIT-KNOP OM WAKKER TE WORDEN", 0, 0, "f15", 0x222230, "CENTER")],
                      r=0, pressed={"bg_color": hexc(ZW)},
                      actie=[{"lambda": Lambda(SCHERM_AAN + "id(lv)->show_page(id(huidige), LV_SCR_LOAD_ANIM_NONE, 0);")}])])

# ---------------------------------------------------------------- INSTELLINGEN
SLAAPTIJDEN = [0, 1, 2, 5, 10, 30]   # minutes without touch before the screen goes off (0 = never)
INST_TOON = ("char b[24];\n"
             "snprintf(b, sizeof(b), \"%d %%\", id(helder)); lv_label_set_text(id(in_v0), b);\n"
             "if (id(slaap_min) > 0) snprintf(b, sizeof(b), \"%d MIN\", id(slaap_min)); else snprintf(b, sizeof(b), \"NOOIT\");\n"
             "lv_label_set_text(id(in_v1), b);\n"
             "snprintf(b, sizeof(b), \"%d / 10\", id(vol_niv)); lv_label_set_text(id(in_v2), b);\n"
             "lv_label_set_text(id(in_v3), id(piep_aan) ? \"AAN\" : \"UIT\");\n")
inst_rij = [
    ("HELDERHEID", "id(helder) = std::max(10, std::min(100, id(helder) {op} 10));\n" + SCHERM_AAN),
    ("SLAAPTIJD", "static const int v[] = {" + ", ".join(map(str, SLAAPTIJDEN)) + "};\n"
                  f"int i = 0; while (i < {len(SLAAPTIJDEN) - 1} && v[i] < id(slaap_min)) i++;\n"
                  f"i = std::max(0, std::min({len(SLAAPTIJDEN) - 1}, i {{op}} 1)); id(slaap_min) = v[i];\n"),
    ("VOLUME", "id(vol_niv) = std::max(1, std::min(10, id(vol_niv) {op} 1));\nid(mars)->set_volume_level(id(vol_niv));\n"),
    ("TIKGELUID", "id(piep_aan) = !id(piep_aan);\n"),
]
w = frame("inst", "INSTELLINGEN", PE, OR,
          [("WIFI", BL, 1, "p_wifi"), ("SOFT-\nWARE", LI, 1, NAAR_GASTEN(0)), ("", BL, 1, None), terug("p_hoofd")])
for i, (cap, code) in enumerate(inst_rij):
    cy = 46 + i * 48
    min_code = code.replace("{op}", "-").replace("{{op}}", "-")
    plus_code = code.replace("{op}", "+").replace("{{op}}", "+")
    w += [label(cap, X0, cy + 10, "f18", PE),
          pil(X0 + 150, cy + 4, 34, 34, BL, "-", font="f24", actie=[{"lambda": Lambda(min_code + INST_TOON)}]),
          blok(X0 + 192, cy, 140, 42, ZW, 8, border_width=2, border_color=hexc(OR),
               widgets=[label("", 0, 0, "f24", OR, "CENTER", id=f"in_v{i}")]),
          pil(X0 + 340, cy + 4, 34, 34, BL, "+", font="f24", actie=[{"lambda": Lambda(plus_code + INST_TOON)}])]
w += [blok(X0, 242, XW, 48, PANEEL, 8, widgets=[label("", 10, 0, "f15", 0xBBBBCC, "LEFT_MID", id="in_info")]),
      label("BEWAARD NA HERSTART · SLAAP: SCHERM UIT, METEN EN REGISTREREN GAAN DOOR", X0, 296, "f12", PE)]
page("p_inst", w, on_load=[{"lambda": Lambda(INST_TOON)}])

# ---------------------------------------------------------------- WIFI: see networks, join an open one
WF_N = 6
WF_UITLEG = "BEKEND = THUIS OF HOTSPOT TELEFOON · OPEN NETWERK: TOT HERSTART · THUIS = HERSTART"
wf_zoek = [{"lambda": Lambda(
    "lv_label_set_text(id(wf_st), \"ZOEKEN ... (2 S)\");\n"
    "int n = mars_wifi::scan();\n"
    "id(wf_melding) = n < 0 ? \"ZOEKEN MISLUKT\" : n == 0 ? \"GEEN NETWERKEN GEVONDEN\" : \"TIK EEN OPEN NETWERK OM TE VERBINDEN\";\n"
    "id(wf_melding_t) = millis();")}]
wf_test = [{"lambda": Lambda("id(wf_melding) = \"\";\nmars_wifi::test_start();")}]
wf_thuis = [{"lambda": Lambda("App.safe_reboot();   // back to the configured home network (nothing is saved)")}]
w = frame("wifi", "WIFI", BL, PE,
          [("ZOEKEN", PE, 1, wf_zoek), ("INTERNET\nTEST", LI, 1, wf_test), ("THUIS", OR, 1, wf_thuis),
           ("", BL, 0.5, None), terug("p_inst")])
w += [blok(X0, 42, XW, 30, PANEEL, 8, widgets=[label("", 10, 0, "f15", 0xFFFFFF, "LEFT_MID", id="wf_nu")])]
for i in range(WF_N):
    w.append(knop(X0, 78 + i * 34, XW, 30, PANEEL, [label("", 12, 0, "f15", PE, "LEFT_MID", id=f"wf_n{i}"),
                                                     label("", -12, 0, "f15", PE, "RIGHT_MID", id=f"wf_r{i}")],
                  r=15, id=f"wf_k{i}", hidden=True, actie=[{"lambda": Lambda(
                      f"auto &v = mars_wifi::netten();\nif ({i} >= (int) v.size()) return;\n"
                      f"int b = mars_wifi::weg() ? -1 : mars_wifi::bekend_index(v[{i}].ssid);\n"
                      f"if (b >= 0) {{ mars_wifi::verbind_index(b); "   # home network or phone hotspot (YAML)
                      f"id(wf_melding) = \"VERBINDEN MET \" + v[{i}].ssid + \" ...\"; }}\n"
                      f"else if (v[{i}].open) {{ mars_wifi::verbind_open(v[{i}].ssid); "
                      f"id(wf_melding) = \"VERBINDEN MET \" + v[{i}].ssid + \" ...\"; }}\n"
                      "else id(wf_melding) = \"BEVEILIGD: GEBRUIK HET HOTSPOT MARS14-INSTELLEN\";\n"
                      "id(wf_melding_t) = millis();")}]))
w += [label("", X0, 284, "f15", OR, id="wf_st"),
      label(WF_UITLEG, X0, 302, "f12", PE, id="wf_uitleg")]   # after INTERNET TEST: address, gateway, route
page("p_wifi", w)

# ---------------------------------------------------------------- SOFTWARE: guest mode (mars_gast component)
# Lists /APPS/*.BIN on the micro-SD; START writes the chosen program into the other OTA slot (only when that build
# is not already there) and restarts into it. The guest program's TERUG selects M.A.R.S. again (no flashing);
# any reset in the guest also lands back here (bootloader rollback).
SO_N = 6
so_scan = [{"lambda": Lambda("id(gast)->scan();")}]
so_terug = [{"if": {"condition": {"lambda": Lambda("return id(so_van) == 1;")},
                     "then": [{"lvgl.page.show": {"id": "p_hoofd", "animation": "NONE"}}],
                     "else": [{"lvgl.page.show": {"id": "p_inst", "animation": "NONE"}}]}}]
w = frame("soft", "SOFTWARE", LI, BL,
          [("VER-\nNIEUWEN", PE, 1, so_scan), ("", GROEN, 1.4, None), ("", LI, 0.6, None),
           ("TERUG", RD, 1.2, so_terug)])
# tiles 2 x 3: title, explanation, KLAAR (colours + texts from mars_gast: known programs or NAME.TXT); one tap = start
SO_TW, SO_TH = (XW - 8) // 2, 56
for i in range(SO_N):
    w.append(knop(X0 + (i % 2) * (SO_TW + 8), 78 + (i // 2) * (SO_TH + 6), SO_TW, SO_TH, PANEEL,
                  [label("", 12, 5, "f18", ZW, "TOP_LEFT", id=f"so_n{i}"),
                   label("", -10, 8, "f12", ZW, "TOP_RIGHT", id=f"so_r{i}"),
                   label("", 12, -6, "f12", ZW, "BOTTOM_LEFT", id=f"so_u{i}", width=SO_TW - 22, height=16, long_mode="DOT")],
                  r=16, id=f"so_k{i}", hidden=True, border_color="0xFFFFFF", border_width=0,
                  actie=[{"lambda": Lambda(
                      f"auto *g = id(gast);\nif ({i} >= (int) g->apps().size() || !g->apps()[{i}].geldig) {{ g->kies({i}); return; }}\n"
                      + GAST_STOP + f"g->kies({i});\ng->start();")}]))
w += [{"bar": {"id": "so_bar", "x": X0, "y": 262, "width": XW, "height": 12, "min_value": 0, "max_value": 100,
               "value": 0, "bg_color": hexc(PANEEL), "bg_opa": "COVER", "radius": 4, "animated": False,
               "hidden": True, "indicator": {"bg_color": hexc(GROEN), "radius": 4}}},
      label("", X0, 280, "f15", OR, id="so_st", width=XW, long_mode="DOT"),
      label("TIK EEN TEGEL AAN OM TE STARTEN · BESTANDEN IN /APPS OP DE MICRO-SD",
            X0, 302, "f12", PE)]
# no rescan while a program is being written (started from the main menu): scan() itself refuses then
page("p_soft", w, on_load=[{"lambda": Lambda("id(gast)->scan();")}])

# ================================================================ 1 HUISSYSTEMEN (real, via Home Assistant)
# The entity ids live in tools/ha_entiteiten.py (private, your own house) or, when that file is missing, in the
# published example tools/ha_entiteiten_voorbeeld.py.
try:
    from ha_entiteiten import E
except ImportError:
    from ha_entiteiten_voorbeeld import E
# Which Home Assistant entities feed menu 1. Only lights can be switched; the floor heating pump (S14), the gas
# valve and the basement fans are deliberately NOT here. The alarm can be armed, not disarmed (PIN comes later).
HA_LICHT = [  # (tile text, colour, entity, id)
    ("WOONKAMER", OR, E["licht_1"], "ha_l0"),
    ("EXTRA", LI, E["licht_2"], "ha_l1"),
    ("TUIN", BL, E["licht_3"], "ha_l2"),
    ("HAL · NACHT", PE, E["licht_4"], "ha_l3"),
]
HA_SENSOR = {  # id: entity   (numeric states)
    "ha_wk_t": E["kamer_temp"], "ha_wk_doel": E["kamer_doel"],
    "ha_bu_t": E["buiten_temp"], "ha_bu_dp": E["buiten_dauwpunt"],
    "ha_kl_t": E["kelder_temp"],
    "ha_kl_rv": E["kelder_rv"],
    "ha_vl_t": E["vloer_aanvoer"], "ha_p1": E["net_vermogen"],
    "ha_lichtw": E["licht_vermogen"], "ha_cv_t": E["cv_aanvoer"],
    "ha_cv_mod": E["cv_modulatie"], "ha_gas": E["gas_vandaag"],
    "ha_starts": E["branderstarts"], "ha_kl_dp": E["kelder_dauwpunt"],
    "ha_bu_st": E["backup_storingen"], "ha_klussen": E["takenlijst"],
    "ha_updates": E["updates"],   # template sensor in HA (count of update.* that are on)
}
HA_BINAIR = {  # id: entity   (on/off)
    **{lid: ent for _, _, ent, lid in HA_LICHT},
    "ha_alarm": E["alarm_gewapend"], "ha_pomp": E["vloerpomp"],
    "ha_vak": E["vakantie"],
    "ha_rpih": E["server_1"], "ha_rpin": E["server_2"],
    "ha_hab": E["ha_bereikbaar"],
    "ha_v0": E["veilig_0"], "ha_v1": E["veilig_1"],
    "ha_v2": E["veilig_2"], "ha_v3": E["veilig_3"],
    "ha_v4": E["veilig_4"], "ha_v5": E["veilig_5"],
}
HA_TEKST = {"ha_kl_richting": E["kelder_richting"],
            "ha_tv": E["tv"], "ha_itv": E["itv"],
            "ha_bu_laatst": E["backup_laatst"]}
HA_VEILIG = [f"ha_v{i}" for i in range(6)]


def ha_actie(actie, entities):
    # ESPHome wants a string here; HA accepts several entities separated by commas
    ent = ", ".join(entities) if isinstance(entities, list) else entities
    return {"homeassistant.action": {"action": actie, "data": {"entity_id": ent}}}


w = frame("huis", "1 · HUISSYSTEMEN", PE, OR,
          [("HOME\nASSISTANT", PE, 1.2, None), ("", BL, 2.6, None), terug("p_hoofd")])
# notification bar (filled by ha_meld_lambda): green = nominal, orange = something to look at, red = alarm
w += [pil(X0, 42, XW, 20, GROEN, "", font="f12", id="hu_bar", naar="p_tech"),
      label("", X0 + 12, 44, "f12", ZW, id="hu_txt"),
      label("NAAR TECHNIEK >", -16, 44, "f12", ZW, "TOP_RIGHT")]
for i, (k, n, t, s, naar, stip) in enumerate([
        (OR, "1.1", "BEDIENING", "LICHT · ALARM", "p_bed", False),
        (LI, "1.2", "GEBRUIKERSDATA", "TEMPERATUREN · VERMOGENS · KLIMAAT", "p_data", False),
        (PE, "1.3", "TECHNIEK", "UPDATES · BACK-UPS · BEWAKING", "p_tech", "hu_stip"),
        (BL, "1.4", "AFSTANDSBEDIENING", "TV · ITV · VOLUME · ZENDERS", "p_rc", False)]):
    w += rij(X0, 68 + i * 62, XW, 56, k, n, t, s, naar, stip)
page("p_huis", w)

# ---------------------------------------------------------------- 1.1 BEDIENING (real switches)
w = frame("bed", "1.1 · BEDIENING", OR, LI,
          [("LICHT", PE, 1, None), ("ALARM", RD, 1, None), ("", BL, 2.4, None), terug("p_huis")])
BED = [(naam, k, [ha_actie("switch.toggle", ent)]) for naam, k, ent, _ in HA_LICHT]
BED += [("ALARM", RD, [{"if": {"condition": {"lambda": Lambda("return !id(ha_alarm).state;")},
                               "then": [ha_actie("script.turn_on", E["alarm_script"])],
                               "else": [{"lambda": Lambda(
                                   'id(bd_melding) = "ONTWAPENEN KAN (NOG) NIET VANAF M.A.R.S.: GEBRUIK HA OF DE APP";\n'
                                   "id(bd_melding_t) = millis();")}]}}]),
        ("ALLES UIT", GRIJS, [ha_actie("switch.turn_off", [ent for _, _, ent, _ in HA_LICHT])])]
TV_AAN = ('auto aan = [](const std::string &s) { return s != "off" && s != "standby" && s != "unavailable" && !s.empty(); };\n')
BED += [("TV + ITV", BL, [{"if": {"condition": {"lambda": Lambda(
             TV_AAN + "return aan(id(ha_tv).state) || aan(id(ha_itv).state);")},
             "then": [ha_actie("media_player.turn_off", [E["tv"], E["itv"]])],
             "else": [ha_actie("media_player.turn_on", [E["tv"], E["itv"]])]}}]),
        ("ALLEEN TV", PE, [ha_actie("media_player.toggle", E["tv"])]),
        ("AFSTANDS-BEDIENING", LI, [{"lvgl.page.show": {"id": "p_rc", "animation": "NONE"}}])]
for i, (naam, k, actie) in enumerate(BED):
    cx, cy = X0 + (i % 3) * 134, 46 + (i // 3) * 60
    w.append(knop(cx, cy, 124, 54, PANEEL, [label(naam, 8, 5, "f12", k, id=f"bd_n{i}"),
                                            label("--", -8, -1, "f24", k, "BOTTOM_RIGHT", id=f"bd_v{i}")],
                  r=10, border_width=2, border_color=hexc(k), id=f"bd_k{i}", actie=actie))
w += [blok(X0, 228, XW, 62, PANEEL, 10, widgets=[
          label("VERLICHTING", 12, 8, "f12", PE), label("--", 12, -8, "f24", OR, "BOTTOM_LEFT", id="bd_watt"),
          label("", -12, 0, "f12", 0xBBBBCC, "RIGHT_MID", id="bd_info", width=230, long_mode="WRAP",
                text_align="RIGHT")]),
      label("TIK = AAN / UIT · ALLES UIT = DE VIER LAMPEN · ALARM: ALLEEN INSCHAKELEN · TV + ITV SAMEN", X0, 296, "f12", PE)]
page("p_bed", w)

# ---------------------------------------------------------------- 1.4 AFSTANDSBEDIENING (TV + KPN ITV, Android TV Remote in HA)
RC_REMOTE = Lambda(f'return id(rc_doel) ? std::string("{E["itv_remote"]}") : std::string("{E["tv_remote"]}");')
RC_MEDIA = Lambda(f'return id(rc_doel) ? std::string("{E["itv"]}") : std::string("{E["tv"]}");')


def rc(cmd, ent=None):
    """send one key to the chosen box (ent = fixed remote entity, e.g. the TV for volume)"""
    return [{"homeassistant.action": {"action": "remote.send_command",
                                      "data": {"entity_id": ent or RC_REMOTE, "command": cmd}}}]


def pijl(richting):
    pts = {"op": [(2, 12), (13, 2), (24, 12)], "neer": [(2, 2), (13, 12), (24, 2)],
           "links": [(12, 2), (2, 13), (12, 24)], "rechts": [(2, 2), (12, 13), (2, 24)]}[richting]
    wh = (26, 14) if richting in ("op", "neer") else (14, 26)
    return {"line": {"points": [{"x": x, "y": y} for x, y in pts], "width": wh[0], "height": wh[1], "align": "CENTER",
                     "line_width": 4, "line_color": hexc(0xFFFFFF), "line_rounded": True}}


w = frame("rc", "1.4 · AFSTANDSBEDIENING", BL, OR,
          [("TV", PE, 1, [{"lambda": Lambda("id(rc_doel) = 0;")}]),
           ("ITV", LI, 1, [{"lambda": Lambda("id(rc_doel) = 1;")}]),
           ("AAN /\nUIT", RD, 1, [{"homeassistant.action": {"action": "media_player.toggle",
                                                              "data": {"entity_id": RC_MEDIA}}}]),
           ("", BL, 0.6, None), terug("p_bed")])
CXR, CYR = X0 + 78, 140      # centre of the direction pad
w += [knop(CXR - 28, CYR - 28, 56, 56, OR, [label("OK", 0, 0, "f24", ZW, "CENTER")], r=28, actie=rc("DPAD_CENTER")),
      knop(CXR - 28, CYR - 80, 56, 46, DONKER, [pijl("op")], r=10, actie=rc("DPAD_UP")),
      knop(CXR - 28, CYR + 34, 56, 46, DONKER, [pijl("neer")], r=10, actie=rc("DPAD_DOWN")),
      knop(CXR - 80, CYR - 28, 46, 56, DONKER, [pijl("links")], r=10, actie=rc("DPAD_LEFT")),
      knop(CXR + 34, CYR - 28, 46, 56, DONKER, [pijl("rechts")], r=10, actie=rc("DPAD_RIGHT")),
      # volume always on the TV (the ITV box sends its sound to the TV)
      pil(X0 + 172, 60, 76, 46, PE, "VOL +", font="f18", actie=rc("VOLUME_UP", E["tv_remote"])),
      pil(X0 + 172, 114, 76, 40, PANEEL, "STIL", font="f15", tkleur=0xFFFFFF, actie=rc("VOLUME_MUTE", E["tv_remote"])),
      pil(X0 + 172, 162, 76, 46, PE, "VOL −", font="f18", actie=rc("VOLUME_DOWN", E["tv_remote"])),
      pil(X0 + 256, 60, 76, 46, LI, "ZENDER +", font="f15", actie=rc("CHANNEL_UP")),
      pil(X0 + 256, 114, 76, 40, PANEEL, "PLAY / PAUZE", font="f12", tkleur=0xFFFFFF, actie=rc("MEDIA_PLAY_PAUSE")),
      pil(X0 + 256, 162, 76, 46, LI, "ZENDER −", font="f15", actie=rc("CHANNEL_DOWN")),
      pil(X0 + 340, 60, 52, 46, BL, "HOME", font="f12", actie=rc("HOME")),
      pil(X0 + 340, 114, 52, 40, BL, "BACK", font="f12", actie=rc("BACK")),
      pil(X0 + 340, 162, 52, 46, BL, "MENU", font="f12", actie=rc("MENU")),
      label("", X0 + 172, 218, "f15", 0xFFFFFF, id="rc_status", width=220)]
for c in range(10):           # digits for the channel number
    w.append(pil(X0 + c * 39, 250, 36, 40, PANEEL, str(c), font="f18", tkleur=0xFFFFFF, actie=rc(str(c))))
w.append(label("CIJFERS = ZENDERNUMMER · VOLUME GAAT ALTIJD NAAR DE TV", X0, 298, "f12", PE))
page("p_rc", w)

# ---------------------------------------------------------------- 1.2 GEBRUIKERSDATA (real values)
w = frame("data", "1.2 · GEBRUIKERSDATA", LI, PE,
          [("TEMPS", PE, 1, [{"lambda": Lambda("id(gd_filter) = id(gd_filter) == 1 ? 0 : 1;")}]),
           ("VERMOGEN", OR, 1, [{"lambda": Lambda("id(gd_filter) = id(gd_filter) == 2 ? 0 : 2;")}]),
           ("", BL, 2, None), terug("p_huis")])
DATA_TEGELS = ["WOONKAMER", "BUITEN", "KELDER", "VLOERAANVOER", "VERBRUIK NU", "CV-AANVOER", "GAS VANDAAG",
               "DAUWPUNT KELDER", "VERLICHTING", "BRANDERSTARTS"]
DATA_KLEUR = [OR, BL, LI, PE, OR, RD, BL, GROEN, PE, RD]
DATA_SETS = [list(range(8)), [0, 1, 2, 3, 5, 7], [4, 8, 6, 9]]   # alles / TEMPS / VERMOGEN (tile numbers)
for i, cap in enumerate(DATA_TEGELS):
    cx, cy = X0 + (i % 2) * 200, 44 + (i // 2) * 68
    w.append(blok(cx, cy, 192, 62, PANEEL, 6, id=f"gd_k{i}", hidden=i >= 8, widgets=[
        blok(0, 0, 6, 62, DATA_KLEUR[i]), label(cap, 14, 4, "f12", PE),
        label("--", 14, -2, "f30", DATA_KLEUR[i], "BOTTOM_LEFT", id=f"gd_v{i}"),
        label("", -8, -8, "f12", 0xBBBBCC, "BOTTOM_RIGHT", id=f"gd_s{i}")]))
page("p_data", w)

# ---------------------------------------------------------------- 1.3 TECHNIEK (real status)
w = frame("tech", "1.3 · TECHNIEK", PE, LI,
          [("STATUS", PE, 1, None), ("", BL, 2, None), terug("p_huis")])
TECH = ["UPDATES", "BACK-UPS", "BEWAKING", "VEILIGHEID", "VAKANTIE", "KLUSSEN"]
for i, cap in enumerate(TECH):
    cy = 46 + i * 45
    w += [blok(X0, cy, 120, 36, PANEEL, 0, id=f"te_c{i}", widgets=[label(cap, 8, 0, "f15", ZW, "LEFT_MID")]),
          blok(X0 + 124, cy, 268, 36, PANEEL, widgets=[label("--", 10, 0, "f15", 0xFFFFFF, "LEFT_MID", id=f"te_s{i}")])]
page("p_tech", w)

# ================================================================ 2.1 SENSORSCAN · PARAMETERS
# The selectable quantities. Bit i of the global par_mask = PARAMS[i]; the choice (2.1) drives the graph (2.4: the
# first three) and the columns of the registration CSV (2.3).
# (chip text, colour, short name, unit, decimals, value in C (NAN = sensor not there yet), CSV columns [(name, C, fmt)])
PARAMS = [
    ("TEMPERATUUR", OR, "TEMP", "°", 1, "id(sht_t).state", [("temp_c", "id(sht_t).state", "%.2f")]),
    ("LUCHTVOCHT", LI, "RV", " %", 0, "id(sht_rv).state", [("rv_pct", "id(sht_rv).state", "%.1f")]),
    ("DAUWPUNT", BL, "DAUWP", "°", 1, "id(sht_dp).state", [("dauwpunt_c", "id(sht_dp).state", "%.2f")]),
    ("CO2", GROEN, "CO2", " PPM", 0, "id(scd_co2).state", [("co2_ppm", "id(scd_co2).state", "%.0f")]),
    ("LUCHTDRUK", PE, "DRUK", " HPA", 1, "id(bmp_p).state", [("druk_hpa", "id(bmp_p).state", "%.2f")]),
    ("AFSTAND", 0x66CCCC, "AFST", " M", 2, "(id(laser)->valid() ? id(laser)->distance_mm() / 1000.0f : NAN)",
     [("afstand_mm", "(id(laser)->valid() ? (float) id(laser)->distance_mm() : NAN)", "%.0f")]),
    ("WARMTEBEELD", RD, "IR", "°", 1, "(id(mlx)->ready() ? id(mlx)->center_temp() : NAN)",
     [("ir_min_c", "(id(mlx)->ready() ? id(mlx)->min_temp() : NAN)", "%.2f"),
      ("ir_max_c", "(id(mlx)->ready() ? id(mlx)->max_temp() : NAN)", "%.2f"),
      ("ir_midden_c", "(id(mlx)->ready() ? id(mlx)->center_temp() : NAN)", "%.2f")]),
    ("GELUID", BL, "GELUID", " DB", 0, "id(mars)->level_db()",
     [("niveau_db", "id(mars)->level_db()", "%.1f"), ("piek_hz", "id(mars)->peak_hz()", "%.0f")]),
    ("BEWEGING", LI, "BEWEG", " G", 3, "id(bew_max)",
     [("ax_g", "id(imu_ax).state", "%.3f"), ("ay_g", "id(imu_ay).state", "%.3f"), ("az_g", "id(imu_az).state", "%.3f")]),
    ("LICHT", PE, "LICHT", " %", 0, "id(as_licht).state", [("licht_pct", "id(as_licht).state", "%.1f")]),
]
PAR_N = len(PARAMS)
PAR_STANDAARD = 0b0000000111      # temperature, humidity, dew point
PAR_KLIMAAT = 0b0000011111        # + CO2 and air pressure
PAR_LICHT = PARAMS.index(next(p for p in PARAMS if p[0] == "LICHT"))


def par_zet(masker):
    return [{"lambda": Lambda(f"id(par_mask) = {masker}u;\nid(par_toon).execute();")}]


w = frame("param", "2.1 · PARAMETERS", BL, LI,
          [("ALLES\nUIT", PE, 1, par_zet(0)), ("KLIMAAT-\nSET", LI, 1, par_zet(PAR_KLIMAAT)), ("", RD, 2, None),
           terug("p_hoofd")])
for i, (naam, k, *_rest) in enumerate(PARAMS):
    cx, cy = X0 + (i % 3) * 131, 48 + (i // 3) * 46
    w.append(knop(cx, cy, 124, 36, ZW, [label(naam, 0, 0, "f15", k, "CENTER", id=f"ch_{i}")], r=18,
                  checkable=True, state={"checked": bool(PAR_STANDAARD & (1 << i))}, border_width=2,
                  border_color=hexc(k), checked={"bg_color": hexc(k)}, id=f"chk_{i}",
                  on_value=[{"lambda": Lambda(f"if (x) id(par_mask) |= {1 << i}u; else id(par_mask) &= ~{1 << i}u;\n"
                                              "id(par_toon).execute();")}]))
w += [label("TIK OM TE KIEZEN · DE EERSTE 3 IN DE GRAFIEK · ALLE IN DE REGISTRATIE", X0, 238, "f12", PE),
      label("KEUZE BLIJFT BEWAARD", X0, 254, "f12", GRIJS),
      pil(X0 + 272, 272, 120, 36, OR, "VERDER  >", naar="p_weerg", font="f18")]
page("p_param", w, on_load=[{"script.execute": "par_toon"}])

# ---------------------------------------------------------------- 2.2 WEERGAVE
w = frame("weerg", "2.2 · WEERGAVE", LI, BL,
          [("SENSOR-\nSCAN", PE, 1.5, "p_param"), ("", BL, 2, None), terug("p_param")])
for i, (t, k, uitleg, naar) in enumerate([
        ("ACTUEEL", OR, "GROTE GETALLEN, LIVE · BIJ WARMTEBEELD HET BEELD", "p_act"),
        ("GRAFIEK", LI, "LOPENDE GRAFIEK 5 / 15 / 60 MIN · ALLEEN IN GEHEUGEN", "p_graf"),
        ("REGISTRATIE", BL, "LANGDURIG METEN · DUUR EN INTERVAL INSTELBAAR · SD", "p_reg")]):
    cy = 52 + i * 84
    w += [pil(X0, cy, 150, 64, k, t, naar=naar, font="f24"),
          blok(X0 + 140, cy, 252, 64, ZW, 32, border_width=2, border_color=hexc(k),
               widgets=[label(uitleg, 26, 0, "f12", 0xFFFFFF, "LEFT_MID", width=210, long_mode="WRAP")])]
page("p_weerg", w)

# ---------------------------------------------------------------- 2.5 ACTUEEL (real SHT45 + AS7341 + mic)
w = frame("act", "2.5 · ACTUEEL", OR, LI,
          [("PARA-\nMETERS", PE, 1, "p_param"), ("", BL, 2, None), terug("p_weerg")])


def tegel(x, y, b, h, cap, kleur, vid, eenheid, font="f44"):
    if font == "f44":   # big tile: unit top-right, number bottom-right
        return blok(x, y, b, h, PANEEL, 8, widgets=[
            label(cap, 10, 6, "f12", PE), label(eenheid, -10, 8, "f15", kleur, "TOP_RIGHT"),
            label("--", -12, -4, font, kleur, "BOTTOM_RIGHT", id=vid)])
    # small tile (54 high): number bottom-left, unit bottom-right, so they never overlap
    return blok(x, y, b, h, PANEEL, 8, widgets=[
        label(cap, 10, 5, "f12", PE), label(eenheid, -10, -6, "f15", kleur, "BOTTOM_RIGHT"),
        label("--", 10, -3, font, kleur, "BOTTOM_LEFT", id=vid)])


# one tile per quantity of PARAMS; act_lambda shows, places and sizes the chosen ones (1-3: full width,
# 4-6: two columns, 7-10: two columns with smaller numbers)
for i, (naam, k, _kort, eenh, *_r) in enumerate(PARAMS):
    w.append(blok(X0, 42, XW, 80, PANEEL, 8, id=f"ac_k{i}", hidden=True, widgets=[
        label(naam, 10, 6, "f12", PE),
        label(eenh.strip(), -10, 8, "f15", k, "TOP_RIGHT", id=f"ac_u{i}"),
        label("--", -12, -4, "f44", k, "BOTTOM_RIGHT", id=f"ac_g{i}"),
        label("--", -12, -3, "f24", k, "BOTTOM_RIGHT", id=f"ac_s{i}", hidden=True)]))
w += [label("GEEN PARAMETERS GEKOZEN\nTIK PARAMETERS (LINKS)", 0, -10, "f18", OR, "CENTER", id="ac_leeg",
            text_align="CENTER", hidden=True),
      label("", X0, 296, "f12", PE, id="ac_info")]
page("p_act", w)

# ---------------------------------------------------------------- 2.3 REGISTRATIE (+/- works)
w = frame("reg", "2.3 · REGISTRATIE", BL, LI,
          [("NAAR HA", PE, 1, [{"lambda": Lambda(
              "id(reg_ha) = !id(reg_ha);\n"
              "id(reg_melding) = id(reg_ha) ? \"NAAR HA AAN: ELKE METING GAAT OOK NAAR HOME ASSISTANT\"\n"
              "                             : \"NAAR HA UIT: METINGEN ALLEEN OP DE SD-KAART\";\n"
              "id(reg_melding_t) = millis();")}, {"script.execute": "reg_update"}]),
           ("ZUINIG", LI, 1, [{"lambda": Lambda(
               "id(zuinig) = !id(zuinig);\n" + ZUINIG_C +
               "id(reg_melding) = id(zuinig) ? \"ZUINIG AAN: SENSOREN METEN MINDER VAAK, ACCU HOUDT LANGER\"\n"
               "                             : \"ZUINIG UIT: SENSOREN METEN WEER OP VOLLE SNELHEID\";\n"
               "id(reg_melding_t) = millis();")},
                              {"script.execute": "reg_update"}]),
           ("", BL, 1.5, None), terug("p_weerg")])
for i, (cap, gid, lid) in enumerate([("DUUR", "reg_duur", "lb_duur"), ("INTERVAL", "reg_int", "lb_int")]):
    cy = 48 + i * 50
    w += [label(cap, X0, cy + 10, "f18", PE),
          pil(X0 + 96, cy + 4, 34, 34, BL, "-", font="f24", actie=[{"script.execute": {"id": f"stap_{gid}", "r": -1}}]),
          blok(X0 + 138, cy, 172, 42, ZW, 8, border_width=2, border_color=hexc(BL),
               widgets=[label("", 0, 0, "f24", 0xFFFFFF, "CENTER", id=lid)]),
          pil(X0 + 318, cy + 4, 34, 34, BL, "+", font="f24", actie=[{"script.execute": {"id": f"stap_{gid}", "r": 1}}])]
for i, (cap, lid) in enumerate([("METINGEN", "lb_met"), ("OPSLAG SD", "lb_sd"), ("NODIG", "lb_nodig"),
                                ("ACCU", "lb_accu")]):
    cx = X0 + i * 99
    w.append(blok(cx, 152, 93, 46, PANEEL, 4, widgets=[
        label(cap, 6, 3, "f12", PE), label("", 6, -2, "f18", BL if i < 3 else RD, "BOTTOM_LEFT", id=lid)]))
w += [blok(X0, 206, 290, 104, PANEEL, 8, widgets=[
          label("REGISTRATIE NAAR DE MICRO-SD", 10, 8, "f18", PE),
          label("", 10, 34, "f15", 0xFFFFFF, id="lb_reg_info"),
          label("KOLOMMEN = DE KEUZE IN 2.1 PARAMETERS (VASTGELEGD BIJ START)", 10, -8,
                "f12", PE, "BOTTOM_LEFT", width=270, long_mode="WRAP")]),
      pil(X0 + 300, 236, 92, 44, GROEN, "START", font="f18", id="reg_knop", actie=[{"lambda": Lambda(
          "auto *a = id(mars);\n"
          "if (a->logging()) { a->log_stop(); return; }\n"
          "uint32_t m = id(par_mask);\n"
          "if (m == 0) return;   // nothing chosen in 2.1 (the info line says so)\n"
          + AXP_C +
          "if (!usb && id(reg_duur) / 60.0f > accu_h) {   // longer than the battery lasts and not on USB: refuse\n"
          "  id(reg_melding) = \"SLUIT M.A.R.S. 14 AAN OP EEN VASTE VOEDING\";\n"
          "  id(reg_melding_t) = millis();\n"
          "  return;\n"
          "}\n"
          "std::string h = \"tijd_s\";\n"
          + "".join(f"if (m & {1 << i}u) h += \"{''.join(',' + k[0] for k in p[6])}\";\n" for i, p in enumerate(PARAMS))
          + "if (a->log_start(h.c_str())) { id(reg_t0) = millis(); id(reg_next) = 0; id(reg_mask) = m; }")}])]
page("p_reg", w, on_load=[{"script.execute": "reg_update"}])

# ---------------------------------------------------------------- 2.6 BEWAKING (alarm on one quantity)
AL_STD = [(30.0, 0.5), (70.0, 1.0), (15.0, 0.5), (1200.0, 50.0), (1000.0, 1.0), (0.5, 0.05), (40.0, 1.0), (80.0, 1.0), (0.10, 0.01), (50.0, 1.0)]   # per PARAMS entry: default limit, step for - / +
AL_STAP_C = "static const float STAP[%d] = {%s};\n" % (len(AL_STD), ", ".join(f"{st}f" for _, st in AL_STD))
AL_GRENS_C = "static const float GRENS[%d] = {%s};\n" % (len(AL_STD), ", ".join(f"{g}f" for g, _ in AL_STD))
w = frame("alarm", "BEWAKING", RD, OR,
          [("WAPENEN", GROEN, 1.2, [{"lambda": Lambda(
               "if (id(al_alarm)) { id(al_alarm) = false; id(al_bevestigd) = true; }\n"
               "else { id(al_aan) = !id(al_aan); id(al_bevestigd) = false; }")}]),
           ("SENSOR", PE, 1, [{"lambda": Lambda(AL_GRENS_C + f"id(al_sensor) = (id(al_sensor) + 1) % {len(AL_STD)};\n"
                                                "id(al_grens) = GRENS[id(al_sensor)];\nid(al_alarm) = false;")}]),
           ("TEST\n3 S", OR, 1, [{"lambda": Lambda("id(al_test_t) = millis();")}]),
           terug("p_hoofd")])
# max. 4 side buttons (finger size): how to warn (TOON / LICHT / NAAR HA) is a row of on/off pills under the drawing
w += [doek("al_canvas", X0, 42, XW, 160),
      pil(X0, 206, 128, 44, DONKER, "TOON", font="f18", id="al_toon_k",
          actie=[{"lambda": Lambda("id(al_toon) = !id(al_toon);")}]),
      pil(X0 + 132, 206, 128, 44, DONKER, "LICHT", font="f18", id="al_licht_k",
          actie=[{"lambda": Lambda("id(al_licht) = !id(al_licht);")}]),
      pil(X0 + 264, 206, 128, 44, DONKER, "NAAR HA", font="f18", id="al_ha_k",
          actie=[{"lambda": Lambda("id(al_ha) = !id(al_ha);")}]),
      pil(X0, 254, 60, 44, BL, "−", font="f30", actie=[{"lambda": Lambda(
          AL_STAP_C + "id(al_grens) -= STAP[id(al_sensor)];")}]),
      pil(X0 + 64, 254, 60, 44, BL, "+", font="f30", actie=[{"lambda": Lambda(
          AL_STAP_C + "id(al_grens) += STAP[id(al_sensor)];")}]),
      pil(X0 + 128, 254, 130, 44, PE, "BOVEN", font="f18", id="al_richting",
          actie=[{"lambda": Lambda("id(al_boven) = !id(al_boven);\nid(al_alarm) = false;")}]),
      pil(X0 + 262, 254, 130, 44, LI, "VAST", font="f18", id="al_gedrag",
          actie=[{"lambda": Lambda("id(al_volg) = !id(al_volg);\nid(al_alarm) = false;\nid(al_bevestigd) = false;")}]),
      label("VAST = ALARM TOT JE STOPT · VOLGT = ALLEEN ZOLANG HIJ OVER DE GRENS IS", X0, 302, "f12", PE)]
page("p_alarm", w)

# ---------------------------------------------------------------- 2.4 GRAFIEK (real history, kept in memory)
GR_LEN, GR_STAP = 720, 5      # 720 samples, one every 5 s = the last hour
GR_P = 120                    # max points per line
GR_VENSTERS = [("5 MIN", 60), ("15 MIN", 180), ("60 MIN", 720)]
GR_KLEUR = [OR, LI, BL]       # line colours (slot 1..3)
gr_export = [{"lambda": Lambda(f"""auto *a = id(mars);
float *buf = id(gr_buf);
if (!a->sd_ok() || buf == nullptr || id(gr_count) < 1) {{
  id(gr_melding) = a->sd_ok() ? "NOG GEEN METINGEN" : "GEEN SD-KAART GEVONDEN"; id(gr_melding_t) = millis(); return; }}
std::string naam_kort;
std::string pad = a->new_file("GRAF", "CSV", &naam_kort);   // GRAF_2026-11-30_14-32-05.CSV
FILE *f = fopen(pad.c_str(), "w");
if (f == nullptr) {{ id(gr_melding) = "OPSLAAN MISLUKT"; id(gr_melding_t) = millis(); return; }}
fputs(a->stamp_line("opgeslagen").c_str(), f);
static const char *kort[{PAR_N}] = {{{", ".join(f'"{p[2].lower()}"' for p in PARAMS)}}};
static const int VENSTER[3] = {{{", ".join(str(v) for _, v in GR_VENSTERS)}}};
uint32_t m = id(par_mask);
int nw = std::min(VENSTER[id(gr_venster)], id(gr_count));
fprintf(f, "seconden_geleden");
for (int q = 0; q < {PAR_N}; q++) if (m & (1u << q)) fprintf(f, ",%s", kort[q]);
fputc('\\n', f);
int oudste = (id(gr_pos) - nw + {GR_LEN}) % {GR_LEN};
for (int k = 0; k < nw; k++) {{
  int idx = (oudste + k) % {GR_LEN};
  fprintf(f, "%d", (nw - 1 - k) * {GR_STAP});
  for (int q = 0; q < {PAR_N}; q++) if (m & (1u << q)) {{
    float v = buf[q * {GR_LEN} + idx];
    if (isnan(v)) fprintf(f, ","); else fprintf(f, ",%.3f", v);
  }}
  fputc('\\n', f);
}}
fclose(f);
id(gr_melding) = "OPGESLAGEN: " + naam_kort;
id(gr_melding_t) = millis();""")}]
w = frame("graf", "2.4 · GRAFIEK", LI, BL,
          [("MIN/MAX", PE, 1, [{"lambda": Lambda("id(gr_minmax) = !id(gr_minmax);")}]),
           ("EXPORT", OR, 1, gr_export), ("", BL, 2, None), terug("p_weerg")])
w += [pil(X0, 40, 126, 20, OR, "--", font="f12", id="gp_t"),
      pil(X0 + 133, 40, 126, 20, LI, "--", font="f12", id="gp_r"),
      pil(X0 + 266, 40, 126, 20, BL, "--", font="f12", id="gp_c")]
w.append(blok(X0, 66, XW, 196, ZW, 0, border_width=1, border_color=hexc(GRIJS)))
for gx in range(1, 6):
    w.append(blok(X0 + gx * XW // 6, 67, 1, 194, 0x2A2A36))
for gy in range(1, 4):
    w.append(blok(X0 + 1, 66 + gy * 49, XW - 2, 1, 0x2A2A36))
GRAF_N = 40
for lid, k in [("ln_t", OR), ("ln_r", LI), ("ln_c", BL)]:
    w.append({"line": {"id": lid, "x": X0, "y": 66, "line_width": 3, "line_color": hexc(k), "line_rounded": True,
                       "points": [{"x": 0, "y": 100}, {"x": XW, "y": 100}]}})
for i in range(7):
    w.append(label("", X0 + i * XW // 6 - (0 if i == 0 else (20 if i == 6 else 14)), 264, "f12", GRIJS, id=f"gr_t{i}"))
w.append(label("", 0, 80, "f15", 0xFFFFFF, "TOP_MID", id="gr_info", bg_color=hexc(ZW), bg_opa="COVER"))
w += [pil(X0 + i * 100, 284, 92, 28, PANEEL, t, font="f15", tkleur=0xFFFFFF, id=f"gr_v{i}",
          actie=[{"lambda": Lambda(f"id(gr_venster) = {i};")}]) for i, (t, _) in enumerate(GR_VENSTERS)]
w.append(pil(X0 + 300, 284, 92, 28, RD, "PAUZE", font="f15", id="gr_pz",
             actie=[{"lambda": Lambda("id(gr_pauze) = !id(gr_pauze);")}]))
page("p_graf", w)

# ================================================================ 3 MEDIA
w = frame("media", "3 · MEDIA", LI, OR,
          [("VOL +", PE, 1, VOL_PLUS), ("VOL −", LI, 1, VOL_MIN), ("SD", BL, 1, None), ("", RD, 1.2, None),
           terug("p_hoofd")])
for i, (k, n, t, s, naar) in enumerate([
        (OR, "3.1", "RECORDER", "OPNEMEN · 6 GEHEUGENBLOKKEN", "p_rec"),
        (PE, "3.2", "TOONGENERATOR", "SINUS · BLOK · RUIS · SWEEP", "p_toon"),
        (BL, "3.3", "ANALYSER", "SPECTRUM · FREQUENTIE · NIVEAU", "p_anal"),
        (GROEN, "3.4", "STREAMING", "6 VASTE ZENDERS", "p_stream")]):
    w += rij(X0, 44 + i * 68, XW, 62, k, n, t, s, naar)
page("p_media", w, on_load=[{"lambda": Lambda(VOL_TOON + SD_TOON)}])

# ---------------------------------------------------------------- 3.1 RECORDER (tap red dot)
w = frame("rec", "3.1 · RECORDER", RD, OR,
          [("DUUR", PE, 1, [{"lambda": Lambda("id(rec_max) = id(rec_max) == 1 ? 5 : id(rec_max) == 5 ? 15 : 1;\n" + DUUR_TOON)}]),
           ("VOL +", OR, 1, VOL_PLUS), ("VOL −", LI, 1, VOL_MIN), terug("p_media")])
REC_N = 32
w += [knop(X0, 46, 150, 78, 0x3A1010, [blok(14, 0, 30, 30, 0xFF3333, 15, align="LEFT_MID", id="rec_kern"),
                                      label("OPNEMEN", -10, 0, "f24", 0xFFFFFF, "RIGHT_MID", id="rec_tekst")],
           r=14, border_width=3, border_color=hexc(RD), id="rec_knop",
           # on_press (finger down) instead of on_click: reacts at once, also when the finger slides a little.
           # Taps within 1.2 s of the previous action and taps while the file is being closed (STOPT...) are
           # ignored, so an extra tap on STOP can no longer start a new recording.
           on_press=[{"lambda": Lambda("auto *a = id(mars);\nstatic uint32_t laatst = 0;\n"
                                       "if (millis() - laatst < 1200 || a->rec_stopping()) return;\n"
                                       "laatst = millis();\n"
                                       "if (a->recording()) {\n  a->rec_stop();\n"
                                       "  lv_label_set_text((lv_obj_t *) id(rec_tekst), \"STOPT...\");\n}\n"
                                       "else { if (id(piep_aan)) a->beep(); a->play_stop(); a->rec_start(id(rec_slot)); }")}]),
      label("00:00", X0 + 160, 46, "f44", OR, id="lb_rec"),
      label("/ 05:00 · M1", X0 + 162, 102, "f12", PE, id="lb_rec2"),
      label("48 KHZ · MONO", X0 + 162, 116, "f12", GRIJS)]
for i in range(REC_N):    # live level history (scrolls)
    w.append({"bar": {"id": f"rw_{i}", "x": X0 + 262 + i * 4, "y": 58, "width": 3, "height": 60,
                      "min_value": 0, "max_value": 100, "value": 0, "bg_opa": "TRANSP", "radius": 0,
                      "animated": False,
                      "indicator": {"bg_color": hexc(OR), "radius": 0}}})
for i in range(1, 7):     # memory slots M1..M6 = /MARS14/M1.WAV .. M6.WAV on the micro-SD
    cx = X0 + (i - 1) * 66
    w.append(knop(cx, 140, 60, 70, ZW, [label(f"M{i}", 6, 4, "f12", GRIJS), label("", -4, -2, "f24", ZW, "BOTTOM_RIGHT")],
                  r=8, border_width=1, border_color=hexc(GRIJS), id=f"rs_{i}",
                  actie=[{"lambda": Lambda(f"id(rec_slot) = {i};")}]))
w += [pil(X0, 226, 120, 34, OR, "AFSPELEN", id="rec_play", actie=[{"lambda": Lambda(
          "auto *a = id(mars);\n"
          "if (a->recording()) a->rec_stop();\n"
          "else if (a->playing()) a->play_stop();\n"
          "else a->play_slot(id(rec_slot));")}]),
      pil(X0 + 132, 226, 140, 34, RD, "WIS BLOK", actie=[{"lambda": Lambda("id(mars)->slot_delete(id(rec_slot));")}]),
      pil(X0 + 284, 226, 108, 34, BL, "SD --", font="f15", id="rec_sd"),
      label("TIK EEN BLOK = KIEZEN · OPNEMEN = START / STOP · AFSPELEN = LUISTEREN", X0, 278, "f12", PE)]
page("p_rec", w, on_load=[{"lambda": Lambda(VOL_TOON + DUUR_TOON)}])

# ---------------------------------------------------------------- 3.2 TOONGENERATOR (speaker)
TO_MIN, TO_MAX = 20.0, 20000.0          # set per digit with the up / down buttons
TO_HERSTART = "if (id(mars)->tone_running()) id(mars)->tone_set(id(to_vorm), id(to_hz));\n"


def to_freq(expr):
    """action: set the frequency (whole hertz), clamp, follow a running tone"""
    return [{"lambda": Lambda(f"id(to_hz) = std::max({TO_MIN}f, std::min({TO_MAX}f, roundf({expr})));\n"
                              + TO_HERSTART)}]


def chevron(omhoog, kleur=PE):
    pts = [{"x": 2, "y": 12}, {"x": 13, "y": 2}, {"x": 24, "y": 12}] if omhoog else \
          [{"x": 2, "y": 2}, {"x": 13, "y": 12}, {"x": 24, "y": 2}]
    return {"line": {"points": pts, "width": 26, "height": 14, "align": "CENTER", "line_width": 3,
                     "line_color": hexc(kleur), "line_rounded": True}}


w = frame("toon", "3.2 · TOONGENERATOR", PE, OR,
          [("VOL +", PE, 1, VOL_PLUS), ("VOL −", LI, 1, VOL_MIN), ("", BL, 1.5, None), terug("p_media")])
w.append(blok(X0, 42, XW, 120, PANEEL, 8))
TO_DW, TO_DG = 50, 6
for i in range(5):                      # i = 0 is the ten-thousands digit
    stap = 10 ** (4 - i)
    x = X0 + 8 + i * (TO_DW + TO_DG)
    w += [knop(x, 46, TO_DW, 30, DONKER, [chevron(True)], r=8, actie=to_freq(f"id(to_hz) + {stap}")),
          label("0", x, 76, "f44", OR, id=f"to_d{i}", width=TO_DW, text_align="CENTER"),
          knop(x, 128, TO_DW, 30, DONKER, [chevron(False)], r=8, actie=to_freq(f"id(to_hz) - {stap}"))]
w += [label("HZ", X0 + 298, 48, "f30", OR),
      label("", X0 + 298, 90, "f30", PE, id="to_noot", width=90),
      label("", X0 + 298, 128, "f15", 0xBBBBCC, id="to_cent", width=90),
      doek("to_golf", X0, 168, XW, 46)]
w += [pil(X0 + i * 100, 220, 92, 28, PANEEL, t, font="f15", tkleur=0xFFFFFF, id=f"to_v{i}",
          actie=[{"lambda": Lambda(f"id(to_vorm) = {i};\n" + TO_HERSTART)}])
      for i, t in enumerate(["SINUS", "BLOK", "RUIS", "SWEEP"])]
w += [pil(X0, 254, 92, 36, PANEEL, "440 HZ", font="f15", tkleur=0xFFFFFF, actie=to_freq("440.0f")),
      pil(X0 + 100, 254, 92, 36, PANEEL, "1 KHZ", font="f15", tkleur=0xFFFFFF, actie=to_freq("1000.0f")),
      pil(X0 + 200, 254, 192, 36, GROEN, "START", font="f24", id="to_knop", actie=[{"lambda": Lambda(
          "auto *a = id(mars);\n"
          "if (a->tone_running()) a->tone_stop(); else a->tone_start(id(to_vorm), id(to_hz));")}]),
      label("PIJLTJES: CIJFER OMHOOG / OMLAAG · 20 HZ – 20 KHZ · SPEAKER: ±300 HZ – 8 KHZ", X0, 296,
            "f12", PE)]
page("p_toon", w, on_load=[{"lambda": Lambda(VOL_TOON)}],
     on_unload=[{"lambda": Lambda("id(mars)->tone_stop();")}])

# ---------------------------------------------------------------- 3.4 STREAMING (internet radio, MP3 only)
# All six tested 21-11-2026 as audio/mpeg. ESPHome decodes MP3 (not AAC: Qmusic Limburg's .aac would not play).
ZENDERS = [
    ("QMUSIC LIMBURG", OR, "https://audio-streaming.qmusic.nl/Qmusic_qlmb.mp3"),
    ("L1 RADIO", BL, "http://d34pj260kw1xmk.cloudfront.net/icecast/l1/radio-bb-mp3"),
    ("QMUSIC", OR, "https://audio-streaming.qmusic.nl/Qmusic_nl_live.mp3"),
    ("NPO RADIO 2", RD, "https://icecast.omroep.nl/radio2-bb-mp3"),
    ("NPO 3FM", LI, "https://icecast.omroep.nl/3fm-bb-mp3"),
    ("RADIO 538", PE, "http://playerservices.streamtheworld.com/api/livestream-redirect/RADIO538.mp3"),
]
w = frame("stream", "3.4 · STREAMING", OR, LI,
          [("VOL +", PE, 1, VOL_PLUS), ("VOL −", LI, 1, VOL_MIN), ("", BL, 1.5, None), terug("p_media")])
for i, (naam, k, url) in enumerate(ZENDERS):
    cx, cy = X0 + (i % 2) * 200, 44 + (i // 2) * 62
    w.append(knop(cx, cy, 192, 56, PANEEL, [label(naam, 0, 0, "f18", k, "CENTER", id=f"sr_n{i}")], r=28,
                  border_width=2, border_color=hexc(k), id=f"sr_k{i}",
                  actie=[{"lambda": Lambda(f'id(sr_kanaal) = {i};\nid(mars)->radio_play("{url}");')}]))
w += [pil(X0, 236, XW, 40, RD, "STOP", font="f24", id="sr_stop",
          actie=[{"lambda": Lambda("id(mars)->radio_stop();")}]),
      label("", X0, 282, "f15", 0xFFFFFF, id="sr_status"),
      label("MP3-STREAMS VIA WIFI · SPEELT DOOR OP ANDERE SCHERMEN · TIKJES ZIJN STIL TIJDENS DE RADIO",
            X0, 302, "f12", PE)]
page("p_stream", w, on_load=[{"lambda": Lambda(VOL_TOON)}])

# ---------------------------------------------------------------- 3.3 ANALYSER (dancing bars)
w = frame("anal", "3.3 · ANALYSER", BL, LI,
          [("PIEK\nVAST", PE, 1, [{"lambda": Lambda("id(an_hold) = !id(an_hold);")}]),
           ("LOG /\nLIN", LI, 1, [{"lambda": Lambda("id(an_lin) = !id(an_lin);")}]),
           ("GEHOOR-\nMASKER", OR, 1, [{"lambda": Lambda("id(an_masker) = !id(an_masker);")}]), ("", BL, 1, None),
           terug("p_media")])
w += [pil(X0, 40, 150, 22, OR, "PIEK 1.012 HZ", font="f15", id="an_piek"),
      pil(X0 + 242, 40, 150, 22, OR, "NIVEAU 54 DB", font="f15", id="an_niv")]
AN_N = 48
for i in range(AN_N):
    w.append({"bar": {"id": f"an_{i}", "x": X0 + i * 8 + 4, "y": 68, "width": 6, "height": 190,
                      "min_value": 0, "max_value": 100, "value": 20, "bg_opa": "TRANSP", "radius": 0,
                      "animated": False,
                      "indicator": {"bg_color": hexc(LI if i % 6 else BL), "radius": 0}}})
for lid, k in [("an_ath", 0xFFFFFF), ("an_msk", OR)]:   # hearing threshold / masking threshold (hidden until on)
    w.append({"line": {"id": lid, "x": X0, "y": 0, "line_width": 2, "line_color": hexc(k), "line_rounded": True,
                       "hidden": True, "points": [{"x": 0, "y": 200}, {"x": XW, "y": 200}]}})
for i in range(AN_N):   # PIEK VAST markers (hidden until switched on)
    w.append(blok(X0 + i * 8 + 4, 256, 6, 2, 0xFFFFFF, hidden=True, id=f"an_h{i}"))
for i, t in enumerate(["50", "100", "200", "500", "1K", "2K", "5K", "10K", "20K"]):
    w.append(label(t, X0 + 4 + i * 47, 260, "f12", GRIJS))
w += [pil(X0, 282, 120, 30, OR, "PAUZE", id="an_pauze_k", actie=[{"lambda": Lambda(
          "id(an_pauze) = !id(an_pauze);\nid(mars)->set_frozen(id(an_pauze));\n"
          "lv_label_set_text(lv_obj_get_child(id(an_pauze_k), 0), id(an_pauze) ? \"DOORGAAN\" : \"PAUZE\");")}]),
      # NAAR TOON: take the measured peak frequency to the tone generator
      pil(X0 + 136, 282, 120, 30, BL, "NAAR TOON", actie=[{"lambda": Lambda(
          "float p = id(mars)->peak_hz();\n"
          f"if (p > 0) id(to_hz) = std::max({TO_MIN}f, std::min({TO_MAX}f, p));")},
          {"lvgl.page.show": {"id": "p_toon", "animation": "NONE"}}]),
      pil(X0 + 272, 282, 120, 30, OR, "OPSLAAN", id="an_opsl", actie=[{"lambda": Lambda(
          "auto *a = id(mars);\n"
          "lv_label_set_text(lv_obj_get_child(id(an_opsl), 0), a->save_spectrum() ? a->last_saved().c_str() : \"GEEN SD\");")}])]
page("p_anal", w)

# ================================================================ 4 MEETINSTRUMENTEN
w = frame("meet", "4 · MEETINSTRUMENTEN", OR, PE,
          [("KALI-\nBRATIE", PE, 1, "p_kompas"),
           ("PIEP\nAAN", RD, 1, [{"lambda": Lambda(
               "id(piep_aan) = !id(piep_aan);\n"
               "lv_label_set_text(id(piep_lbl), id(piep_aan) ? \"PIEP\\nAAN\" : \"PIEP\\nUIT\");")}]),
           ("", BL, 2, None), terug("p_hoofd")])
instr = [("4.1", "WATERPAS", OR, "p_wp"), ("4.2", "HOEKMETER", PE, "p_hoek"), ("4.3", "LASERAFSTAND", BL, "p_laser"),
         ("4.4", "IR-THERMO", RD, "p_wb"), ("4.5", "CONDENSATIE", LI, "p_cond"), ("4.6", "GELUIDSMETER", BL, "p_geluid"),
         ("4.7", "STEMAPPARAAT", OR, "p_stem"), ("4.8", "TRILLING", PE, "p_tril"), ("4.9", "HOOGTE", LI, "p_hoogte"),
         ("4.10", "STOPWATCH", BL, "p_stop"), ("4.11", "LINIAAL", PE, "p_lin"), ("4.12", "KOMPAS", RD, "p_kompas"),
         ("4.13", "LICHT", LI, "p_licht"), ("4.14", "CO2-METER", GROEN, "p_co2"),
         ("4.15", "WIFI-ANALYSE", BL, "p_wfa")]
for i, (n, t, k, naar) in enumerate(instr):
    cx, cy = X0 + (i % 3) * 132, 46 + (i // 3) * 46
    if naar:
        actie = None
    else:
        actie = [{"lvgl.label.update": {"id": "dev_naam", "text": f"{n} · {t}"}},
                 {"lvgl.page.show": {"id": "p_dev", "animation": "NONE"}}]
    w.append(knop(cx, cy, 126, 38, k, [label(n, 10, 0, "f12", ZW, "LEFT_MID"), label(t, -10, 0, "f15", ZW, "RIGHT_MID")],
                  naar=naar, r=19, actie=actie))
w.append(label("KOMPAS VIA QMC5883P · GECOMPENSEERD VOOR SCHEEF HOUDEN", X0, 290, "f12", PE))
page("p_meet", w, on_load=[{"lambda": Lambda(
    "lv_label_set_text(id(piep_lbl), id(piep_aan) ? \"PIEP\\nAAN\" : \"PIEP\\nUIT\");")}])

# ---------------------------------------------------------------- 4.1 WATERPAS (real IMU)
w = frame("wp", "4.1 · WATERPAS", OR, PE,
          [("NUL", PE, 1, [{"lambda": Lambda("if (id(wp_nul)) id(wp_nul) = false;\n"
                                       "else { id(wp_p0) = id(wp_p); id(wp_r0) = id(wp_r); id(wp_nul) = true; }")}]),
           ("HOUD", LI, 1, [{"lambda": Lambda("id(wp_houd) = !id(wp_houd);")}]),
           ("1D / 2D", BL, 1, [{"lambda": Lambda("id(wp_1d) = !id(wp_1d);")}]), ("", OR, 1, None), terug("p_meet")])
w += [doek("wp_canvas", X0, 42, XW, 252),
      label("2D: BEL GAAT NAAR DE HOGE KANT · RINGEN 1° 2° 5° 10° · 1D: BUIS + ZIJAANZICHT 10×", X0, 298, "f12", PE)]
page("p_wp", w)

# ---------------------------------------------------------------- 4.6 GELUIDSMETER (real microphone)
w = frame("geluid", "4.6 · GELUIDSMETER", BL, LI,
          [("MAX\nHOUD", PE, 1, [{"lambda": Lambda("id(gm_houd) = !id(gm_houd);")}]),
           ("SNEL", LI, 1, [{"lambda": Lambda("id(gm_traag) = !id(gm_traag);")}]),
           ("RESET\nMAX", OR, 1, [{"lambda": Lambda("id(gm_max_v) = 0;")}]), ("", BL, 0.6, None),
           terug("p_meet")])
w += [doek("gm_canvas", X0, 42, XW, 252),
      label("NIET GEKALIBREERD · ROOD > 85 DB = LANGDURIG SCHADELIJK · DRIEHOEKJE = MAX", X0, 298,
            "f12", PE)]
page("p_geluid", w)

# ---------------------------------------------------------------- 4.7 STEMAPPARAAT (real microphone)
w = frame("stem", "4.7 · STEMAPPARAAT", OR, PE,
          [("A4\n440", PE, 1, [{"lambda": Lambda("id(st_a4) = id(st_a4) == 440 ? 442 : id(st_a4) == 442 ? 432 : 440;")}]),
           ("GITAAR", LI, 1, [{"lambda": Lambda("id(st_gitaar) = !id(st_gitaar);")}]), ("", BL, 1.6, None),
           terug("p_meet")])
w += [doek("st_canvas", X0, 42, XW, 278)]
page("p_stem", w)

# ---------------------------------------------------------------- 4.13 LICHT & SPECTRUM
# LED on the Adafruit AS7341 board (for the colour of objects): registers 0x70/0x74 sit in the low bank
led_actie = [{"lambda": Lambda(
    "id(as_led) = !id(as_led);\n"
    "auto *s = id(as_sensor);\n"
    "s->set_register_bit(0xA9, 4);                            // CFG0 REG_BANK: access 0x60..0x74\n"
    "s->write_byte(0x74, (id(as_led) ? 0x80 : 0x00) | 3);     // LED: LED_ACT + drive 4 + 2*3 = 10 mA\n"
    "s->write_register_bit(0x70, id(as_led), 3);              // CONFIG: LED_SEL (LED pin by register)\n"
    "s->clear_register_bit(0xA9, 4);                          // back to 0x80 and up (ESPHome expects that)\n"
    "lv_label_set_text(id(led_lbl), id(as_led) ? \"LED\\nAAN\" : \"LED\\nUIT\");")}]
# flicker: the AS7341's own 100/120 Hz detector (procedure after Adafruit_AS7341::detectFlickerHz, BSD);
# ESPHome's next update() sets the spectral SMUX up again by itself
flikker_actie = [{"lambda": Lambda(
    "auto *s = id(as_sensor);\n"
    "s->write_byte(0x80, 0x00);                               // ENABLE: everything off\n"
    "s->enable_power(true);\n"
    "s->set_smux_command(esphome::as7341::AS7341_SMUX_CMD_WRITE);\n"
    "for (uint8_t r = 0; r < 0x13; r++) s->write_byte(r, 0x00);\n"
    "s->write_byte(0x13, 0x60);                               // flicker detector on ADC5\n"
    "s->enable_smux();\n"
    "s->enable_spectral_measurement(true);\n"
    "s->write_byte(0x80, 0x41);                               // PON + FDEN\n"
    "delay(500);\n"
    "uint8_t st = 0;\n"
    "s->read_byte(0xDB, &st);                                 // FD_STATUS\n"
    "s->write_byte(0x80, 0x01);                               // flicker detection off, power on\n"
    "id(fl_hz) = st == 45 ? 100 : st == 46 ? 120 : st == 44 ? 1 : 0;")}]
w = frame("licht", "4.13 · LICHT & SPECTRUM", LI, PE,
          [("LED\nUIT", OR, 1, led_actie), ("FLIK-\nKER", BL, 1, flikker_actie), ("", PE, 0.3, None),
           terug("p_meet")])
# max. 4 side buttons: the lux calibration (IJK − / IJK +) is a pair of pills under the drawing
w += [doek("sp_canvas", X0, 42, XW, 206),
      pil(X0, 252, 194, 44, PE, "LUX IJK −", font="f18", actie=[{"lambda": Lambda("id(lux_k) *= 0.8f;")}]),
      pil(X0 + 198, 252, 194, 44, LI, "LUX IJK +", font="f18", actie=[{"lambda": Lambda("id(lux_k) *= 1.25f;")}]),
      label("AS7341 · 8 KLEURKANALEN + NIR · LUX EN KELVIN ZIJN SCHATTINGEN (IJKEN MET DE PILLEN)", X0, 302, "f12", PE)]
page("p_licht", w)

# ---------------------------------------------------------------- 4.4 WARMTEBEELD (real MLX90640)
def wissel(glob):
    """side-column action: toggle a bool global and force a redraw of the thermal image"""
    return [{"lambda": Lambda(f"id({glob}) = !id({glob});\nid(wb_last) = 0;")}]


WB_BEREIK = ("float lo = m->min_temp(), hi = m->max_temp();\n"
             "if (hi - lo < 4.0f) { float c = (hi + lo) / 2; lo = c - 2; hi = c + 2; }   // keep noise from looking like colour\n")
wb_opslaan = [{"lambda": Lambda(
    "auto *m = id(mlx);\n" + WB_BEREIK +
    "bool sd = id(mars)->sd_ok();\n"
    "std::string r;   // short form for the screen: \"IR 14:32:05\"\n"
    "bool ok = sd && m->save(id(mars)->new_file(\"IR\", nullptr, &r), lo, hi, id(wb_spiegel), id(wb_flip),\n"
    "                        id(mars)->stamp_line(\"opgeslagen\"));\n"
    "id(wb_melding) = !sd ? \"GEEN SD-KAART GEVONDEN\" : !ok ? \"OPSLAAN MISLUKT\" : \"OPGESLAGEN: \" + r + \" · BMP + CSV\";\n"
    "id(wb_melding_t) = millis();\n"
    "lv_label_set_text(id(wb_status), id(wb_melding).c_str());")}]
w = frame("wb", "4.4 · WARMTEBEELD", RD, OR,
          [("SPIEGEL", PE, 1, wissel("wb_spiegel")), ("OMDRAAIEN", LI, 1, wissel("wb_flip")),
           ("OPSLAAN", OR, 1.2, wb_opslaan), ("", BL, 0.8, None), terug("p_meet")])
WB_W, WB_H = 256, 192
w += [{"canvas": {"id": "wb_canvas", "x": X0, "y": 42, "width": WB_W, "height": WB_H}},
      # cross-hair in the middle = the "MIDDEN" value
      blok(X0 + WB_W // 2 - 8, 42 + WB_H // 2 - 1, 16, 2, 0xFFFFFF),
      blok(X0 + WB_W // 2 - 1, 42 + WB_H // 2 - 8, 2, 16, 0xFFFFFF),
      {"canvas": {"id": "wb_schaal", "x": X0 + WB_W + 6, "y": 42, "width": 12, "height": WB_H}},
      label("--", X0 + WB_W + 24, 40, "f18", 0xFFFFFF, id="wb_hi"),
      label("--", X0 + WB_W + 24, 42 + WB_H - 20, "f18", 0x8080C0, id="wb_lo"),
      blok(X0 + WB_W + 24, 96, XW - WB_W - 24, 84, PANEEL, 8, widgets=[
          label("MIDDEN", 8, 5, "f12", PE), label("°C", -8, 5, "f12", OR, "TOP_RIGHT"),
          label("--", -8, -4, "f30", OR, "BOTTOM_RIGHT", id="wb_mid")]),
      tegel(X0, 240, 126, 50, "HEETST", RD, "wb_max", "°C", "f18"),
      tegel(X0 + 133, 240, 126, 50, "KOUDST", BL, "wb_min", "°C", "f18"),
      tegel(X0 + 266, 240, 126, 50, "BEELDEN/S", PE, "wb_fps", "", "f18"),
      label("CAMERA START OP ...", X0, 296, "f12", PE, id="wb_status")]
page("p_wb", w)

# ---------------------------------------------------------------- 4.3 LASERAFSTAND (real VL53L1X)
la_meet = [{"lambda": Lambda(
    "auto *l = id(laser);\n"
    "if (id(la_modus) == 0) { id(la_houd) = !id(la_houd); return; }\n"
    "int nmax = id(la_modus) == 2 ? 3 : 2;\n"
    "if (id(la_n) >= nmax) id(la_n) = 0;\n"
    "if (!l->valid()) return;\n"
    "float *v[3] = {&id(la_v0), &id(la_v1), &id(la_v2)};\n"
    "*v[id(la_n)] = (mt::LASER.gem && mt::LASER.rn >= 3) ? mt::LASER.gem_mm : mt::laser_vanaf(l->distance_mm(), id(la_achter));\n"
    "id(la_n)++;")}]
w = frame("laser", "4.3 · LASERAFSTAND", BL, LI,
          [("MODUS", PE, 1, [{"lambda": Lambda("id(la_modus) = (id(la_modus) + 1) % 4;\nid(la_n) = 0;\nid(la_houd) = false;")}]),
           ("MEET", OR, 1.2, la_meet),
           ("WIS", LI, 1, [{"lambda": Lambda("id(la_min) = 1e9f;\nid(la_max) = 0;\nid(la_n) = 0;\nid(la_houd) = false;")}]),
           terug("p_meet")])
# max. 4 side buttons (finger size): the measuring settings PRECIES and BUNDEL are pills under the drawing
w += [doek("la_canvas", X0, 42, XW, 206),
      pil(X0, 252, 194, 44, BL, "SNEL", font="f18", id="la_prec_k", actie=[{"lambda": Lambda(
          "// SNEL -> PRECIES -> GEMIDDELD (precise + average of 25) -> SNEL\n"
          "if (!id(la_precies)) { id(la_precies) = true; mt::LASER.gem = false; }\n"
          "else if (!mt::LASER.gem) { mt::LASER.gem = true; mt::LASER.rn = 0; mt::LASER.rk = 0; }\n"
          "else { id(la_precies) = false; mt::LASER.gem = false; }\n"
          "id(laser)->set_budget_now(id(la_precies) ? 200 : 50);")}]),
      pil(X0 + 198, 252, 194, 44, PE, "BUNDEL BREED", font="f18", id="la_bundel_k", actie=[{"lambda": Lambda(
          "id(la_smal) = !id(la_smal);\nid(laser)->set_roi_now(id(la_smal) ? 8 : 16);")}]),
      # reference point: tap the side view (pill VANAF VOOR / ACHTER drawn in the canvas) = front (laser hole)
      # or back of M.A.R.S. 14 (measuring from wall to wall)
      knop(X0, 42, XW, 96, ZW, bg_opa="TRANSP", border_width=0, shadow_opa="TRANSP",
           pressed={"bg_opa": "TRANSP"}, actie=[{"lambda": Lambda(
               "id(la_achter) = !id(la_achter);\nid(la_min) = 1e9f;\nid(la_max) = 0;\n"
               "mt::LASER.rn = 0;\nmt::LASER.rk = 0;\nmt::LASER.vorig = NAN;")}]),
      label("MODUS: AFSTAND · OPPERVLAK · INHOUD · PYTHAGORAS · MEET = VASTLEGGEN · BEREIK ±4 M", X0, 302, "f12", PE)]
page("p_laser", w)

# ---------------------------------------------------------------- 4.14 CO2-METER (real SCD40)
w = frame("co2", "4.14 · CO2-METER", GROEN, BL, [("", PE, 1, None), ("", BL, 2, None), terug("p_meet")])
w += [doek("co2_canvas", X0, 42, XW, 252),
      label("SCD40 · ELKE 5 S · DRUKGECOMPENSEERD (DPS310) · FRIS < 800 · VENTILEREN VANAF 1200 PPM", X0, 298,
            "f12", PE)]
page("p_co2", w)

# ---------------------------------------------------------------- 4.15 WIFI-ANALYSE (the radio of the ESP32-S3)
WFA_TIK = [{"lambda": Lambda("lv_point_t p;\nlv_indev_get_point(lv_indev_active(), &p);\n"
                             f"if (wfa::tik(id(wfa_modus), p.x - {X0}, p.y - 42)) id(wfa_modus) = 3;")}]
w = frame("wfa", "4.15 · WIFI-ANALYSE", BL, GROEN,
          [("WEER-\nGAVE", PE, 1.2, [{"lambda": Lambda("id(wfa_modus) = (id(wfa_modus) + 1) % 4;")}]),
           ("GEIGER", LI, 1, [{"lambda": Lambda("id(wfa_piep) = !id(wfa_piep);")}]),
           ("PAUZE", OR, 1, [{"lambda": Lambda("id(wfa_pauze) = !id(wfa_pauze);")}]), ("", BL, 0.5, None),
           terug("p_meet")])
w += [doek("wfa_canvas", X0, 42, XW, 252, clickable=True, on_press=WFA_TIK),
      label("2,4 GHZ (KANAAL 1–13) · DE ESP32-S3 ZIET GEEN 5 GHZ · SCANT ALLEEN OP DIT SCHERM", X0, 298, "f12", PE)]
page("p_wfa", w, on_load=[{"lambda": Lambda("wfa::start();")}], on_unload=[{"lambda": Lambda("wfa::stop();")}])

# ---------------------------------------------------------------- 4.12 KOMPAS (real QMC5883P)
ko_kalibreer = [{"lambda": Lambda(
    "auto *k = id(kompas);\n"
    "if (k->calibrating()) {\n"
    "  bool ok = k->cal_stop();\n"
    "  id(ko_melding) = ok ? \"KALIBRATIE OPGESLAGEN\" : \"NIET ALLE 6 KANTEN GEHAD · OUDE KALIBRATIE BLIJFT\";\n"
    "  id(ko_melding_t) = millis();\n"
    "} else {\n"
    "  k->cal_start();\n"
    "}")}]
ko_doel_actie = [{"lambda": Lambda("id(ko_doel) = id(ko_doel) < 0 ? id(kompas)->heading() : -1.0f;")}]
w = frame("kompas", "4.12 · KOMPAS", RD, OR,
          [("KALI-\nBREREN", PE, 1.2, ko_kalibreer), ("DOEL\nVAST", BL, 1, ko_doel_actie), ("", BL, 1, None),
           terug("p_meet")])
KO_CX, KO_CY, KO_R = X0 + 108, 160, 100
RICHTINGEN = [("N", RD, "f24"), ("NO", GRIJS, "f15"), ("O", PE, "f24"), ("ZO", GRIJS, "f15"),
              ("Z", PE, "f24"), ("ZW", GRIJS, "f15"), ("W", PE, "f24"), ("NW", GRIJS, "f15")]
w += [doek("ko_canvas", X0, 42, 222, 240)]
w += [label("--", -10, 44, "f44", OR, "TOP_RIGHT", id="ko_graad"),
      label("", -12, 98, "f30", PE, "TOP_RIGHT", id="ko_wind"),
      blok(X0 + 230, 142, XW - 230, 50, PANEEL, 8, widgets=[
          label("VELDSTERKTE", 8, 5, "f12", PE), label("µT", -8, -6, "f15", LI, "BOTTOM_RIGHT"),
          label("--", 8, -3, "f18", LI, "BOTTOM_LEFT", id="ko_veld")]),
      label("", X0 + 230, 200, "f12", GROEN, id="ko_cal", width=XW - 230, long_mode="WRAP"),
      {"bar": {"id": "ko_bar", "x": X0 + 230, "y": 248, "width": XW - 230, "height": 12, "min_value": 0,
               "max_value": 100, "value": 0, "bg_color": hexc(PANEEL), "bg_opa": "COVER", "radius": 4,
               "animated": False, "indicator": {"bg_color": hexc(GROEN), "radius": 4}}},
      label("", X0 + 230, 268, "f15", BL, id="ko_doel_l", width=XW - 230),
      label("QMC5883P · MET KANTELCORRECTIE (BEWEGINGSSENSOR) · MISWIJZING +2,7°",
            X0, 296, "f12", PE)]
page("p_kompas", w)

# ---------------------------------------------------------------- 4.9 HOOGTE (real DPS310)
w = frame("hoogte", "4.9 · HOOGTE", LI, PE,
          [("NUL", PE, 1, [{"lambda": Lambda("if (id(ho_ps) > 0) id(ho_p0) = id(ho_ps);")}]),
           ("", BL, 2, None), terug("p_meet")])
w += [doek("ho_canvas", X0, 42, XW, 252),
      label("DPS310 · NUL = HIER WORDT 0 M (BIJV. BEGANE GROND) · ±0,1 M · VERDIEPING ≈ 2,7 M", X0, 298, "f12", PE)]
page("p_hoogte", w)

# ---------------------------------------------------------------- 4.2 HOEKMETER (real IMU)
w = frame("hoek", "4.2 · HOEKMETER", PE, OR,
          [("NUL", PE, 1, [{"lambda": Lambda("id(hk_ref) = id(hk_abs);\nid(hk_rel) = true;")}]),
           ("ABSO-\nLUUT", LI, 1, [{"lambda": Lambda("id(hk_rel) = false;")}]),
           ("VAST-\nHOUDEN", OR, 1, wissel("hk_vast")), ("", BL, 0.6, None), terug("p_meet")])
w += [doek("hk_canvas", X0, 42, XW, 252),
      label("PLAT: HELLING IN DE LENGTE · RECHTOP: HOEK ONDERRAND · 1:N = AFSCHOT", X0, 298,
            "f12", PE)]
page("p_hoek", w)

# ---------------------------------------------------------------- 4.5 CONDENSATIE (MLX90640 + SHT45 dew point)
w = frame("cond", "4.5 · CONDENSATIE", LI, BL,
          [("WARMTE-\nBEELD", RD, 1, "p_wb"), ("", BL, 2, None), terug("p_meet")])
w += [{"canvas": {"id": "cd_canvas", "x": X0, "y": 42, "width": WB_W, "height": WB_H}},
      blok(X0 + WB_W + 8, 42, XW - WB_W - 8, 62, PANEEL, 8, widgets=[
          label("DAUWPUNT", 8, 5, "f12", PE), label("°C", -8, 5, "f12", BL, "TOP_RIGHT"),
          label("--", -8, -4, "f30", BL, "BOTTOM_RIGHT", id="cd_dp")]),
      label("", X0 + WB_W + 8, 108, "f12", 0xBBBBCC, id="cd_lucht", width=XW - WB_W - 8),
      blok(X0 + WB_W + 8, 128, XW - WB_W - 8, 62, PANEEL, 8, widgets=[
          label("KOUDSTE PLEK", 8, 5, "f12", PE), label("°C", -8, 5, "f12", OR, "TOP_RIGHT"),
          label("--", -8, -4, "f30", OR, "BOTTOM_RIGHT", id="cd_koud")]),
      label("", X0 + WB_W + 8, 194, "f12", 0xBBBBCC, id="cd_marge", width=XW - WB_W - 8),
      pil(X0, 242, XW, 32, GROEN, "--", font="f15", id="cd_oordeel"),
      label("BLAUW = KOUDER DAN HET DAUWPUNT · GEEL/ORANJE = BINNEN 3 °C · GRIJS = VEILIG", X0, 286, "f12", PE),
      label("MLX90640 + SHT45 · EMISSIVITEIT 0,95 (MUUR, HOUT, VERF; NIET OP METAAL)", X0, 302, "f12", GRIJS)]
page("p_cond", w)

# ---------------------------------------------------------------- 4.8 TRILLING (real IMU, 50 Hz)
w = frame("tril", "4.8 · TRILLING", PE, LI,
          [("WIS\nPIEK", PE, 1, [{"lambda": Lambda("id(tr_piek) = -1;")}]), ("", BL, 2, None), terug("p_meet")])
w += [doek("tr_canvas", X0, 42, XW, 252),
      label("X / Y / Z PER RICHTING (5 S) · DOOS = 3D-BEELD · STIL < 0,005 G · MERKBAAR > 0,02 G", X0,
            298, "f12", PE)]
page("p_tril", w)

# ---------------------------------------------------------------- 4.10 STOPWATCH
sw_startstop = [{"lambda": Lambda(
    "if (id(sw_loopt)) { id(sw_acc) += millis() - id(sw_t0); id(sw_loopt) = false; }\n"
    "else { id(sw_t0) = millis(); id(sw_loopt) = true; }")}]
sw_ronde = [{"lambda": Lambda(
    "if (id(sw_loopt)) id(sw_rondes).push_back(id(sw_acc) + millis() - id(sw_t0));")}]
sw_reset = [{"lambda": Lambda(
    "if (!id(sw_loopt)) { id(sw_acc) = 0; id(sw_rondes).clear(); }")}]
w = frame("stop", "4.10 · STOPWATCH", BL, PE, [("", PE, 1, None), ("", BL, 2, None), terug("p_meet")])
w += [doek("sw_canvas", X0, 42, XW, 200),
      pil(X0, 248, 190, 42, GROEN, "START", font="f24", id="sw_knop", actie=sw_startstop),
      pil(X0 + 198, 248, 94, 42, LI, "RONDE", font="f18", actie=sw_ronde),
      pil(X0 + 300, 248, 92, 42, RD, "RESET", font="f18", actie=sw_reset),
      label("LOOPT DOOR ALS JE HET SCHERM VERLAAT · RESET ALLEEN ALS HIJ STILSTAAT", X0, 298, "f12", PE)]
page("p_stop", w)

# ---------------------------------------------------------------- 4.11 LINIAAL (on-screen ruler, true size)
# ST7796 3.5" panel: active area 73.44 x 48.96 mm for 480 x 320 px  ->  6.536 px per mm
LIN_TEKEN = "mt::teken_liniaal((lv_obj_t *) id(lin_canvas), mt::LIN, id(lin_eenheid));\n"
LIN_TIK = [{"lambda": Lambda("lv_point_t p;\nlv_indev_get_point(lv_indev_active(), &p);\n"
                             "if (mt::liniaal_tik(mt::LIN, p.x, p.y)) " + LIN_TEKEN)}]
w = [doek("lin_canvas", 0, 0, 480, 320, clickable=True, on_press=LIN_TIK, on_pressing=LIN_TIK),
     label("4.11 · LINIAAL", 20, 14, "f30", PE, id="tt_lin"),
     pil(20, 64, 100, 40, RD, "TERUG", naar="p_meet", font="f18"),
     pil(128, 64, 100, 40, BL, "CM", font="f18", id="lin_knop", actie=[{"lambda": Lambda(
         "id(lin_eenheid) = 1 - id(lin_eenheid);\n"
         "lv_label_set_text(lv_obj_get_child((lv_obj_t *) id(lin_knop), 0), id(lin_eenheid) ? \"INCH\" : \"CM\");\n"
         + LIN_TEKEN)}]),
     label("SLEEP DE BEKKEN · MEET VANAF DE RAND VAN HET BEELD", 20, 106, "f12", GRIJS)]
page("p_lin", w, on_load=[{"lambda": Lambda(
    "lv_label_set_text(lv_obj_get_child((lv_obj_t *) id(lin_knop), 0), id(lin_eenheid) ? \"INCH\" : \"CM\");\n"
    + LIN_TEKEN)}])

# ---------------------------------------------------------------- placeholder
# TERUG goes back to the page the user came from (instead of always the main menu)
herkomst = [p["id"] for p in PAGES]
terug_dev = [{"if": {"condition": {"lambda": Lambda(f"return id(huidige) == {herkomst.index(p)};")},
                     "then": [{"lvgl.page.show": {"id": p, "animation": "NONE"}}]}}
             for p in ("p_weerg", "p_media", "p_anal", "p_meet")]
terug_dev.append({"if": {"condition": {"lambda": Lambda(
    "return id(huidige) != %s;" % " && id(huidige) != ".join(
        str(herkomst.index(p)) for p in ("p_weerg", "p_media", "p_anal", "p_meet")))},
    "then": [{"lvgl.page.show": {"id": "p_hoofd", "animation": "NONE"}}]}})
w = frame("dev", "IN ONTWIKKELING", BL, LI, [("", PE, 1, None), ("", LI, 2, None), ("TERUG", RD, 1.2, terug_dev)])
w += [label("DIT SCHERM VOLGT", 0, -30, "f30", OR, "CENTER"),
      label("", 0, 10, "f18", PE, "CENTER", id="dev_naam"),
      label("ZODRA DE BIJBEHORENDE SENSOR OF FUNCTIE ER IS", 0, 44, "f12", GRIJS, "CENTER")]
page("p_dev", w)

# ================================================================ lambdas
PAGE_IDS = [p["id"] for p in PAGES]

# battery on the main menu: fill 0..32 px, green / orange / red, text with % and USB / LAADT / hours left
accu_lambda = AXP_C + ACCU_TIJD + """id(op_usb) = usb;
// temperature correction: only charging at full current warms the case (constant-current phase, below ~80 %);
// near full the charger tapers off and adds no measurable heat (checks 28-11..01-12 and 04/05-12)
id(op_laadt_hard) = laadt && pct >= 0 && pct < 80;
// ---- battery protection (05-12). The LiPo has no temperature sensor of its own (2 wires, no NTC), so the
// charger cannot see how cold or warm the cell is. The SHT45 raw value is the temperature inside the case,
// where the cell sits: charge only between 0 and 45 °C, and only while the charger chip stays below 60 °C.
// Hysteresis: charging resumes between 3 and 42 °C with the chip below 50 °C. AXP2101 reg 0x18 bit 1.
{
  float tk = id(sht_t).get_raw_state(), tc = id(axp_tdie).state;
  int p = id(laad_pauze);
  if (!std::isnan(tk) && tk < 0.0f) p = 1;
  else if (!std::isnan(tk) && tk > 45.0f) p = 2;
  else if (!std::isnan(tc) && tc > 60.0f) p = 3;
  else if (p != 0 && (std::isnan(tk) || (tk > 3.0f && tk < 42.0f)) && (std::isnan(tc) || tc < 50.0f)) p = 0;
  if (p != id(laad_pauze) || !id(laad_init)) {
    uint8_t r = 0x18, v = 0;
    if (id(i2c_bus)->write_readv(0x34, &r, 1, &v, 1) == i2c::ERROR_OK) {
      uint8_t w[2] = {0x18, (uint8_t) (p == 0 ? (v | 0x02) : (v & ~0x02))};
      id(i2c_bus)->write(0x34, w, 2);
      if (p != id(laad_pauze))
        ESP_LOGW("accu", "laden %s (kast %.1f °C, laadchip %.1f °C)", p == 0 ? "weer aan" :
                 p == 1 ? "gepauzeerd: te koud" : p == 2 ? "gepauzeerd: te warm" : "gepauzeerd: laadchip te warm", tk, tc);
      id(laad_pauze) = p;
      id(laad_init) = true;
    }
  }
}
// battery voltage under load (18-12): single readings jump 0.1 V (Wi-Fi and audio peaks), so use averages.
// accu_v = average over 3 min for the shut-down, traag = average over 5 min for the percentage. Both restart when
// the USB cable goes out. On the battery the percentage never goes up again (after 5 min of settling).
// Empty: accu_v below ACCU_LEEG_V for a minute -> warning on the main menu, off after 30 s (script accu_leeg).
// On 18-12 the old rule (60 s of single readings < 3.40 V) never fired and M.A.R.S. lost power after 3 h 50 min.
{
  static float traag = 0.0f;
  static uint32_t sinds = 0, vorig = 0, laag_sinds = 0;
  static int n = 0;
  uint32_t nu = millis();
  if (usb) {
    n = 0; laag_sinds = 0; id(accu_v) = NAN; id(accu_pct) = pct;
  } else if (bat) {
    uint8_t r = 0x34, d[2] = {0, 0};       // ADC channel switched on by the sensor axp_vbat
    if (id(i2c_bus)->write_readv(0x34, &r, 1, d, 2) == i2c::ERROR_OK) {
      float v = (((d[0] & 0x3F) << 8) | d[1]) / 1000.0f;
      if (v > 2.0f && v < 5.0f) {
        if (n == 0) { sinds = nu; id(accu_v) = traag = v; id(accu_pct) = -1; }
        else {
          float dt = std::min(60.0f, (nu - vorig) / 1000.0f), start = 1.0f / (n + 1);   // start: plain mean
          id(accu_v) += std::max(start, dt / 180.0f) * (v - id(accu_v));
          traag += std::max(start, dt / 300.0f) * (v - traag);
        }
        n++; vorig = nu;
        static const float cv[] = {@CV@}, cp[] = {@CP@};
        const int cn = sizeof(cv) / sizeof(cv[0]);
        float p = traag <= cv[0] ? 0.0f : 100.0f;
        for (int i = 1; i < cn; i++)
          if (traag > cv[i - 1] && traag <= cv[i]) p = cp[i - 1] + (cp[i] - cp[i - 1]) * (traag - cv[i - 1]) / (cv[i] - cv[i - 1]);
        int pi = (int) (p + 0.5f);
        id(accu_pct) = (id(accu_pct) >= 0 && nu - sinds > 300000) ? std::min(id(accu_pct), pi) : pi;
        pct = id(accu_pct);
        accu_h = pct / 100.0f * @UUR@f;
        if (nu - sinds > 60000 && id(accu_v) < @LEEG@f) {
          if (laag_sinds == 0) laag_sinds = nu;
          else if (nu - laag_sinds > 60000 && !id(accu_leeg).is_running()) {
            ESP_LOGW("accu", "accu leeg: gemiddeld %.3f V", id(accu_v));
            id(accu_leeg).execute();
          }
        } else laag_sinds = 0;
      }
    }
  }
}
lv_obj_t *vul = (lv_obj_t *) id(hm_bat_vul), *t = (lv_obj_t *) id(hm_bat_t);
char b[40];
uint32_t k;
if (pct < 0) {
  lv_obj_set_width(vul, 0);
  snprintf(b, sizeof(b), usb ? "GEEN ACCU · USB" : "ACCU ?");
  k = 0x9999AA;
} else {
  lv_obj_set_width(vul, std::max(2, 32 * pct / 100));
  k = pct > 50 ? 0x66CC66 : pct > 20 ? 0xFF9900 : 0xFF4444;
  static const char *waarom[4] = {"", "TE KOUD", "TE WARM", "LAADCHIP HEET"};
  if (usb && id(laad_pauze)) snprintf(b, sizeof(b), "%d %% · LADEN UIT: %s", pct, waarom[id(laad_pauze) & 3]);
  else if (laadt) snprintf(b, sizeof(b), "%d %% · LAADT", pct);
  else if (usb) snprintf(b, sizeof(b), "%d %% · USB", pct);
  else {
    char u[16];
    accu_tijd(accu_h, u, sizeof(u));
    snprintf(b, sizeof(b), "%d %% · %s", pct, u);
  }
}
lv_obj_set_style_bg_color(vul, lv_color_hex(k), 0);
lv_obj_set_style_border_color((lv_obj_t *) id(hm_bat_rand), lv_color_hex(k), 0);
lv_obj_set_style_bg_color((lv_obj_t *) id(hm_bat_pool), lv_color_hex(k), 0);
lv_label_set_text(t, b);
lv_obj_set_style_text_color(t, lv_color_hex(k), 0);
"""
accu_lambda = (accu_lambda.replace("@CV@", ", ".join(f"{v:.3f}f" for v, _ in ACCU_CURVE))
               .replace("@CP@", ", ".join(f"{q}.0f" for _, q in ACCU_CURVE))
               .replace("@UUR@", str(ACCU_UUR)).replace("@LEEG@", str(ACCU_LEEG_V)))


def _canvas_ids(x):
    """every canvas id in a widget tree (also inside containers)"""
    if isinstance(x, dict):
        uit = [x["canvas"]["id"]] if isinstance(x.get("canvas"), dict) and "id" in x["canvas"] else []
        return uit + [i for v in x.values() for i in _canvas_ids(v)]
    if isinstance(x, list):
        return [i for v in x for i in _canvas_ids(v)]
    return []


# ESPHome allocates the canvas buffers without clearing them: until an instrument has drawn its first frame its
# page showed random memory ("snow"). Paint every canvas black once at boot.
CANVAS_LEEG = "".join(f"lv_canvas_fill_bg((lv_obj_t *) id({c}), lv_color_hex(0x000000), LV_OPA_COVER);\n"
                      for c in dict.fromkeys(_canvas_ids([p["widgets"] for p in PAGES])))

klok_ids = [f"clk_{p['id'][2:]}" for p in PAGES   # only pages built with frame() have a clock (not 4.11 LINIAAL)
            if any(wd.get("label", {}).get("id") == f"clk_{p['id'][2:]}" for wd in p["widgets"])]

# in the elbow of every page: time (RTC, set from Home Assistant), below it Wi-Fi signal · HA connected
klok_lambda = """auto t = id(rtc).now();
char tijd[8], net[24];
if (t.is_valid()) snprintf(tijd, sizeof(tijd), "%02d:%02d", t.hour, t.minute); else snprintf(tijd, sizeof(tijd), "--:--");
int ws = mars_wifi::soort();   // 1 home, 2 phone hotspot, 3 open network
if (ws != 0)
  snprintf(net, sizeof(net), "%s %d%s", ws == 1 ? "WIFI" : ws == 2 ? "TEL" : "OPEN",
           (int) wifi::global_wifi_component->wifi_rssi(), api::global_api_server->is_connected() ? " · HA" : "");
else snprintf(net, sizeof(net), "GEEN WIFI");
"""
klok_lambda += "".join(f"lv_label_set_text(id({k}), tijd);\nlv_label_set_text(id(net_{k[4:]}), net);\n"
                       for k in klok_ids)

# ---- 2.4 GRAFIEK + history (generated C) ----
gr_sample = f"""// every {GR_STAP} s: store all quantities in the ring buffer (in PSRAM), also when the graph is not shown
if (id(gr_buf) == nullptr) {{
  // {PAR_N * GR_LEN * 4 // 1024} KB: explicitly in PSRAM (malloc/new stay in internal RAM on this build)
  id(gr_buf) = (float *) heap_caps_malloc(sizeof(float) * {PAR_N} * {GR_LEN}, MALLOC_CAP_SPIRAM);
  if (id(gr_buf) == nullptr) return;
  for (int i = 0; i < {PAR_N} * {GR_LEN}; i++) id(gr_buf)[i] = NAN;
}}
if (id(par_mask) & (1u << {PAR_LICHT})) id(as_sensor).update();   // light only measures when needed (365 ms)
float v[{PAR_N}] = {{{", ".join(p[5] for p in PARAMS)}}};
id(bew_max) = 0;
if (id(gr_pauze)) return;
for (int q = 0; q < {PAR_N}; q++) id(gr_buf)[q * {GR_LEN} + id(gr_pos)] = v[q];
id(gr_pos) = (id(gr_pos) + 1) % {GR_LEN};
if (id(gr_count) < {GR_LEN}) id(gr_count)++;
"""

bew_lambda = """float ax = id(imu_ax).state, ay = id(imu_ay).state, az = id(imu_az).state;
if (isnan(ax) || isnan(ay) || isnan(az)) return;
float d = fabsf(sqrtf(ax * ax + ay * ay + az * az) - 1.0f);   // deviation from 1 g = movement
if (d > id(bew_max)) id(bew_max) = d;
"""

gr_lambda = KOMMA + f"""static const int VENSTER[3] = {{{", ".join(str(v) for _, v in GR_VENSTERS)}}};
static const char *kort[{PAR_N}] = {{{", ".join(f'"{p[2]}"' for p in PARAMS)}}};
static const char *eenh[{PAR_N}] = {{{", ".join(f'"{p[3]}"' for p in PARAMS)}}};
static const int dec[{PAR_N}] = {{{", ".join(str(p[4]) for p in PARAMS)}}};
static lv_point_precise_t pt[3][{GR_P}];
static int vorig_venster = -1;
char b[64];
int vn = id(gr_venster);
// window buttons, pause button, time axis
lv_obj_t *vk[3] = {{(lv_obj_t *) id(gr_v0), (lv_obj_t *) id(gr_v1), (lv_obj_t *) id(gr_v2)}};
for (int i = 0; i < 3; i++) lv_obj_set_style_bg_color(vk[i], i == vn ? lv_color_hex(0xCC99CC) : lv_color_hex(0x1C1C26), 0);
lv_label_set_text(lv_obj_get_child((lv_obj_t *) id(gr_pz), 0), id(gr_pauze) ? "VERDER" : "PAUZE");
if (vn != vorig_venster) {{
  vorig_venster = vn;
  lv_obj_t *tl[7] = {{{", ".join(f"(lv_obj_t *) id(gr_t{i})" for i in range(7))}}};
  int sec = VENSTER[vn] * {GR_STAP};
  for (int i = 0; i < 7; i++) {{
    int s = sec * (6 - i) / 6;
    if (i == 6) snprintf(b, sizeof(b), "NU"); else snprintf(b, sizeof(b), "-%d:%02d", s / 60, s % 60);
    lv_label_set_text(tl[i], b);
  }}
}}
float *buf = id(gr_buf);
int nw = buf == nullptr ? 0 : std::min(VENSTER[vn], id(gr_count));
// message line (export result / collecting)
if (millis() - id(gr_melding_t) < 4000 && !id(gr_melding).empty()) lv_label_set_text(id(gr_info), id(gr_melding).c_str());
else if (nw < 2) lv_label_set_text(id(gr_info), "VERZAMELEN ... ELKE {GR_STAP} S EEN PUNT");
else if (id(gr_pauze)) lv_label_set_text(id(gr_info), "GEPAUZEERD");
else if (id(par_mask) == 0) lv_label_set_text(id(gr_info), "KIES PARAMETERS IN 2.1");
else lv_label_set_text(id(gr_info), "");
// up to three chosen quantities
uint32_t m = id(par_mask);
int sel[3] = {{-1, -1, -1}}, ns = 0;
for (int q = 0; q < {PAR_N} && ns < 3; q++) if (m & (1u << q)) sel[ns++] = q;
lv_obj_t *lijn[3] = {{id(ln_t)->obj, id(ln_r)->obj, id(ln_c)->obj}};
lv_obj_t *pil[3] = {{(lv_obj_t *) id(gp_t), (lv_obj_t *) id(gp_r), (lv_obj_t *) id(gp_c)}};
int np = std::min(nw, {GR_P});
int oudste = (id(gr_pos) - nw + {GR_LEN}) % {GR_LEN};
for (int s = 0; s < 3; s++) {{
  int q = sel[s];
  if (q < 0) {{ lv_obj_add_flag(lijn[s], LV_OBJ_FLAG_HIDDEN); lv_obj_add_flag(pil[s], LV_OBJ_FLAG_HIDDEN); continue; }}
  lv_obj_remove_flag(pil[s], LV_OBJ_FLAG_HIDDEN);
  // average the samples into np points (NAN = no value: keep the previous one)
  static float val[{GR_P}];
  float lo = 1e9f, hi = -1e9f, laatste = NAN, vorige = NAN;
  for (int j = 0; j < np; j++) {{
    int a0 = j * nw / np, a1 = std::max(a0 + 1, (j + 1) * nw / np);
    float som = 0; int n = 0;
    for (int k = a0; k < a1; k++) {{ float v = buf[q * {GR_LEN} + (oudste + k) % {GR_LEN}]; if (!isnan(v)) {{ som += v; n++; }} }}
    val[j] = n ? som / n : vorige;
    if (!isnan(val[j])) {{ vorige = val[j]; laatste = val[j]; lo = std::min(lo, val[j]); hi = std::max(hi, val[j]); }}
  }}
  if (np < 2 || isnan(laatste)) {{
    lv_obj_add_flag(lijn[s], LV_OBJ_FLAG_HIDDEN);
    snprintf(b, sizeof(b), "%s --", kort[q]);
  }} else {{
    float span = std::max(hi - lo, std::max(fabsf(hi) * 0.02f, 0.1f));
    float l0 = lo - 0.1f * span, l1 = hi + 0.1f * span;
    int eerste = 0;
    while (eerste < np && isnan(val[eerste])) eerste++;
    int n = 0;
    for (int j = eerste; j < np; j++) {{
      pt[s][n].x = (lv_value_precise_t) (j * {XW - 1} / (float) (np - 1));
      pt[s][n].y = (lv_value_precise_t) (193.0f - (val[j] - l0) / (l1 - l0) * 190.0f);
      n++;
    }}
    lv_line_set_points(lijn[s], pt[s], n);
    lv_obj_remove_flag(lijn[s], LV_OBJ_FLAG_HIDDEN);
    if (id(gr_minmax)) snprintf(b, sizeof(b), "%s %.*f–%.*f%s", kort[q], dec[q], lo, dec[q], hi, eenh[q]);
    else snprintf(b, sizeof(b), "%s %.*f%s", kort[q], dec[q], laatste, eenh[q]);
  }}
  komma(b);
  lv_label_set_text(lv_obj_get_child(pil[s], 0), b);
}}
"""

par_toon = f"""uint32_t m = id(par_mask);
lv_obj_t *k[{PAR_N}] = {{{", ".join(f"(lv_obj_t *) id(chk_{i})" for i in range(PAR_N))}}};
lv_obj_t *l[{PAR_N}] = {{{", ".join(f"(lv_obj_t *) id(ch_{i})" for i in range(PAR_N))}}};
static const uint32_t kl[{PAR_N}] = {{{", ".join(hexc(p[1]) for p in PARAMS)}}};
static const char *kort[{PAR_N}] = {{{", ".join(f'"{p[2]}"' for p in PARAMS)}}};
std::string s;
int n = 0;
for (int i = 0; i < {PAR_N}; i++) {{
  bool aan = m & (1u << i);
  if (aan) lv_obj_add_state(k[i], LV_STATE_CHECKED); else lv_obj_remove_state(k[i], LV_STATE_CHECKED);
  lv_obj_set_style_text_color(l[i], aan ? lv_color_hex(0x000000) : lv_color_hex(kl[i]), 0);
  if (aan) {{ if (n < 3) {{ if (n) s += " · "; s += kort[i]; }} n++; }}
}}
if (n > 3) s += " +" + std::to_string(n - 3);
lv_label_set_text(id(hm_par), n ? s.c_str() : "GEEN PARAMETERS GEKOZEN");
"""

anal_lambda = f"""if (id(an_pauze)) return;
auto *a = id(mars);
lv_obj_t *bar[{AN_N}] = {{{", ".join(f"(lv_obj_t *) id(an_{i})" for i in range(AN_N))}}};
lv_obj_t *hm[{AN_N}] = {{{", ".join(f"(lv_obj_t *) id(an_h{i})" for i in range(AN_N))}}};
static float hold[{AN_N}] = {{0}};
static bool hold_was = false;
bool vast = id(an_hold), lin = id(an_lin);
for (int i = 0; i < {AN_N}; i++) {{
  float v = a->band(i);                                    // 0..100 = -80..0 dBFS
  if (lin) v = 100.0f * powf(10.0f, (v * 0.8f - 80.0f) / 20.0f) * 4.0f;   // linear amplitude (x4 so it is visible)
  v = std::min(100.0f, v);
  lv_bar_set_value(bar[i], (int32_t) v, LV_ANIM_OFF);
  if (vast) {{
    hold[i] = std::max(v, hold[i] - 0.4f);                 // peak hold, sinks slowly (~4 per second)
    lv_obj_set_y(hm[i], (int32_t) ({68 + 190 - 2} - hold[i] * 1.9f));
  }}
}}
if (vast != hold_was) {{
  hold_was = vast;
  for (int i = 0; i < {AN_N}; i++) {{
    hold[i] = 0;
    if (vast) lv_obj_remove_flag(hm[i], LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(hm[i], LV_OBJ_FLAG_HIDDEN);
  }}
}}
char b[24];
snprintf(b, sizeof(b), "PIEK %d HZ", (int) a->peak_hz());
lv_label_set_text(lv_obj_get_child(id(an_piek), 0), b);
snprintf(b, sizeof(b), "NIVEAU %d DB", (int) a->level_db());
lv_label_set_text(lv_obj_get_child(id(an_niv), 0), b);
lv_label_set_text(id(an_hold_lbl), vast ? "PIEK\\nVAST •" : "PIEK\\nVAST");
// GEHOOR-MASKER: threshold in quiet (Terhardt) and the masking threshold of the loud bands (Schroeder spreading
// on the Bark scale, masker offset -10 dB); bands under the masking threshold are inaudible -> grey
bool msk = id(an_masker) && !lin;
lv_label_set_text((lv_obj_t *) id(zl_anal_2), msk ? "GEHOOR-\\nMASKER •" : "GEHOOR-\\nMASKER");
static lv_point_precise_t p_ath[{AN_N}], p_msk[{AN_N}];
static bool msk_was = false;
if (msk != msk_was) {{
  msk_was = msk;
  if (msk) {{ lv_obj_remove_flag(id(an_ath)->obj, LV_OBJ_FLAG_HIDDEN); lv_obj_remove_flag(id(an_msk)->obj, LV_OBJ_FLAG_HIDDEN); }}
  else {{
    lv_obj_add_flag(id(an_ath)->obj, LV_OBJ_FLAG_HIDDEN); lv_obj_add_flag(id(an_msk)->obj, LV_OBJ_FLAG_HIDDEN);
    for (int i = 0; i < {AN_N}; i++)                       // bars back to their own colours
      lv_obj_set_style_bg_color(bar[i], lv_color_hex(i % 6 ? 0xCC99CC : 0x9999FF), LV_PART_INDICATOR);
  }}
}}
if (msk) {{
  float spl[{AN_N}], ath[{AN_N}], z[{AN_N}];
  for (int i = 0; i < {AN_N}; i++) {{
    float f = 50.0f * powf(400.0f, (i + 0.5f) / {AN_N}), k = f / 1000.0f;
    spl[i] = a->band(i) * 0.8f - 80.0f + 85.0f;            // band level -> rough dB SPL (same offset as NIVEAU)
    ath[i] = 3.64f * powf(k, -0.8f) - 6.5f * expf(-0.6f * (k - 3.3f) * (k - 3.3f)) + 0.001f * k * k * k * k;
    z[i] = 13.0f * atanf(0.00076f * f) + 3.5f * atanf((f / 7500.0f) * (f / 7500.0f));
  }}
  for (int i = 0; i < {AN_N}; i++) {{
    float som = powf(10.0f, ath[i] / 10.0f);
    for (int j = 0; j < {AN_N}; j++) {{
      if (spl[j] < ath[j]) continue;                         // inaudible bands do not mask
      float dz = z[i] - z[j] + 0.474f;
      float sf = 15.81f + 7.5f * dz - 17.5f * sqrtf(1.0f + dz * dz);
      som += powf(10.0f, (spl[j] + sf - 10.0f) / 10.0f);
    }}
    float drempel = 10.0f * log10f(som);
    auto bar_y = [](float db) {{ float v = std::max(0.0f, std::min(100.0f, (db - 85.0f + 80.0f) * 1.25f));
                                 return (lv_value_precise_t) ({68 + 190} - v * 1.9f); }};
    float x = 4 + i * 8 + 3;
    p_ath[i].x = x; p_ath[i].y = bar_y(ath[i]);
    p_msk[i].x = x; p_msk[i].y = bar_y(drempel);
    bool hoorbaar = spl[i] > drempel;
    lv_obj_set_style_bg_color(bar[i], hoorbaar ? lv_color_hex(i % 6 ? 0xCC99CC : 0x9999FF) : lv_color_hex(0x3A3A48),
                              LV_PART_INDICATOR);
  }}
  lv_line_set_points(id(an_ath)->obj, p_ath, {AN_N});
  lv_line_set_points(id(an_msk)->obj, p_msk, {AN_N});
}}
lv_label_set_text(id(an_lin_lbl), lin ? "SCHAAL\\nLIN" : "SCHAAL\\nLOG");
"""

# recorder status: timer, slots M1..M6, SD space, play/stop button, scrolling level history
rec_golf = """auto *a = id(mars);
bool rec = a->recording(), play = a->playing();
char b[32];
int s = rec ? (int) a->rec_seconds() : play ? (int) a->play_seconds() : 0;
snprintf(b, sizeof(b), "%02d:%02d", s / 60, s % 60); lv_label_set_text(id(lb_rec), b);
snprintf(b, sizeof(b), "%s%02d:00 · M%d%s", rec ? "OPNAME / " : play ? "AFSPELEN · " : "MAX ", id(rec_max), id(rec_slot),
         a->sd_ok() ? "" : " · GEEN SD-KAART!");
lv_label_set_text(id(lb_rec2), b);
{
  // record button: red dot + OPNEMEN; while recording a white stop square, STOP, and it blinks
  // while the file is being closed: grey, STOPT..., no blinking (taps are ignored then)
  bool stopt = rec && a->rec_stopping();
  bool knip = rec && !stopt && (millis() / 500) % 2;
  lv_obj_t *k = (lv_obj_t *) id(rec_knop), *kern = (lv_obj_t *) id(rec_kern);
  lv_obj_set_style_bg_color(kern, rec ? lv_color_hex(0xFFFFFF) : lv_color_hex(0xFF3333), 0);
  lv_obj_set_style_radius(kern, rec ? 4 : 15, 0);
  lv_label_set_text((lv_obj_t *) id(rec_tekst), stopt ? "STOPT..." : rec ? "STOP" : "OPNEMEN");
  lv_obj_set_style_bg_color(k, stopt ? lv_color_hex(0x333333) : rec ? (knip ? lv_color_hex(0xCC3333) : lv_color_hex(0x801818)) : lv_color_hex(0x3A1010), 0);
  lv_obj_set_style_text_color((lv_obj_t *) id(lb_rec), rec ? lv_color_hex(0xFF5555) : lv_color_hex(0xFF9900), 0);
}
lv_label_set_text(lv_obj_get_child(id(rec_play), 0), (rec || play) ? "STOP" : "AFSPELEN");
if (a->sd_ok()) snprintf(b, sizeof(b), "SD %.1f GB", a->sd_free_mb() / 1024.0f); else snprintf(b, sizeof(b), "GEEN SD");
lv_label_set_text(lv_obj_get_child(id(rec_sd), 0), b);
static float hist[32];
for (int i = 0; i < 31; i++) hist[i] = hist[i + 1];
hist[31] = std::max(0.0f, std::min(100.0f, (a->level_db() - 35.0f) * 1.6f));
"""
rec_golf += "".join(f"lv_bar_set_value((lv_obj_t *) id(rw_{i}), (int32_t) hist[{i}], LV_ANIM_OFF);\n" for i in range(REC_N))
for i in range(1, 7):
    rec_golf += (f"{{ float t = a->slot_seconds({i}); lv_obj_t *k = (lv_obj_t *) id(rs_{i});\n"
                 f"  if (t > 0) snprintf(b, sizeof(b), \"%d:%02d\", (int) t / 60, (int) t % 60); else b[0] = 0;\n"
                 f"  lv_label_set_text(lv_obj_get_child(k, 1), b);\n"
                 f"  lv_obj_set_style_bg_color(k, t > 0 ? lv_color_hex({hexc(OR if i % 2 else PE)}) : lv_color_hex(0x000000), 0);\n"
                 f"  lv_obj_set_style_text_color(lv_obj_get_child(k, 0), t > 0 ? lv_color_hex(0x000000) : lv_color_hex({hexc(GRIJS)}), 0);\n"
                 f"  lv_obj_set_style_border_width(k, id(rec_slot) == {i} ? 3 : 1, 0);\n"
                 f"  lv_obj_set_style_border_color(k, id(rec_slot) == {i} ? lv_color_hex(0xFFFFFF) : lv_color_hex({hexc(GRIJS)}), 0); }}\n")

geluid_lambda = """auto *a = id(mars);
float db = a->level_db();
static float traag = 0;                       // LANGZAAM: about 1 s time constant (SNEL = every reading)
traag = traag <= 0 ? db : traag + 0.15f * (db - traag);
if (id(gm_traag)) db = traag;
lv_label_set_text((lv_obj_t *) id(zl_geluid_0), id(gm_houd) ? "MAX\\nHOUD •" : "MAX\\nHOUD");
lv_label_set_text((lv_obj_t *) id(zl_geluid_1), id(gm_traag) ? "LANG-\\nZAAM" : "SNEL");
static float som = 0; static int n = 0; static float gem = 0;
som += db; n++;
if (n >= 66) { gem = som / n; som = 0; n = 0; }       // ~10 s at 150 ms
if (db > id(gm_max_v)) id(gm_max_v) = db;
static mt::GeluidStaat st;
mt::teken_geluid((lv_obj_t *) id(gm_canvas), st, db, id(gm_max_v), gem, id(gm_houd), id(gm_traag));
"""

stem_lambda = """auto *a = id(mars);
char b[32];
snprintf(b, sizeof(b), "A4\\n%d", id(st_a4)); lv_label_set_text((lv_obj_t *) id(zl_stem_0), b);
lv_label_set_text((lv_obj_t *) id(zl_stem_1), id(st_gitaar) ? "GITAAR\\n•" : "GITAAR");
static mt::StemStaat st;
static int nr = 69, snaar = -1;
static float cent = 0, hz = 0, doel = 440;
static uint32_t t_laatst = 0;
float f = a->peak_hz();
if (a->level_db() >= 50 && f >= 40 && f <= 4200) {   // loud enough and in range: a new reading
  float a4 = (float) id(st_a4);
  float n = 12.0f * log2f(f / a4) + 69.0f;
  nr = (int) roundf(n);
  snaar = -1;
  if (id(st_gitaar)) {   // GITAAR: nearest open string E2 A2 D3 G3 B3 E4 (MIDI 40 45 50 55 59 64)
    static const int sn[6] = {40, 45, 50, 55, 59, 64};
    snaar = 0;
    for (int s = 1; s < 6; s++) if (fabsf(n - sn[s]) < fabsf(n - sn[snaar])) snaar = s;
    nr = sn[snaar];
  }
  cent = std::max(-50.0f, std::min(50.0f, (n - nr) * 100.0f));
  hz = f;
  doel = a4 * powf(2.0f, (nr - 69) / 12.0f);
  t_laatst = millis();
}
bool actief = t_laatst != 0 && millis() - t_laatst < 1500;
mt::teken_stem((lv_obj_t *) id(st_canvas), st, actief, nr, cent, hz, doel, id(st_gitaar), snaar);
"""

# registratie: one CSV line per interval while logging; auto-stop after the chosen duration
reg_lambda = """auto *a = id(mars);
char b[48];
if (a->logging()) {
  uint32_t t = (millis() - id(reg_t0)) / 1000;
  if ((int) t >= id(reg_next)) {
    // one CSV line with the columns chosen at START (reg_mask); an empty field = no value
    std::string r = std::to_string(t);
    char f[24];
    auto kol = [&](float v, const char *fmt) { r += ','; if (!isnan(v)) { snprintf(f, sizeof(f), fmt, v); r += f; } };
    uint32_t m = id(reg_mask);
""" + "".join(f"    if (m & {1 << i}u) {{ " + " ".join(f'kol({c}, "{fmt}");' for _, c, fmt in p[6]) + " }\n"
              for i, p in enumerate(PARAMS)) + """    a->log_line(r);
    if (id(reg_ha)) id(reg_ha_due) = true;   // LIVE NAAR HA: the event interval sends this measurement
    id(reg_next) += id(reg_int);
  }
  if ((int) t >= id(reg_duur) * 60) a->log_stop();
  snprintf(b, sizeof(b), "%s · %d REGELS", a->log_short().c_str(), a->log_lines());
} else if (!a->sd_ok()) {
  snprintf(b, sizeof(b), "GEEN SD-KAART GEVONDEN");
} else {
  snprintf(b, sizeof(b), id(par_mask) ? "KLAAR · TIK START" : "KIES EERST PARAMETERS IN 2.1");
}
static int tel = 0;
if (++tel >= 5) {   // every 5 s: power check while registering, refresh the ACCU tile on 2.3
  tel = 0;
""" + "\n".join("  " + r for r in AXP_C.strip().split("\n")) + """
  if (a->logging()) {
    float rest_h = id(reg_duur) / 60.0f - (millis() - id(reg_t0)) / 3600000.0f;
    id(reg_kort) = !usb && rest_h > accu_h;
  } else id(reg_kort) = false;
  if (id(p_reg)->is_showing()) id(reg_update).execute();
}
if (millis() - id(reg_melding_t) < 6000 && !id(reg_melding).empty()) lv_label_set_text(id(lb_reg_info), id(reg_melding).c_str());
else if (id(reg_kort)) lv_label_set_text(id(lb_reg_info), "LET OP: ACCU TE KORT · SLUIT VOEDING AAN");
else lv_label_set_text(id(lb_reg_info), b);
// main menu: real registration status
lv_obj_t *hr = (lv_obj_t *) id(hm_reg);
if (a->logging()) {
  uint32_t t = (millis() - id(reg_t0)) / 1000;
  char du[16];
  int dm = id(reg_duur);
  if (dm < 60) snprintf(du, sizeof(du), "%d MIN", dm); else if (dm < 1440) snprintf(du, sizeof(du), "%d U", dm / 60);
  else snprintf(du, sizeof(du), "%d D", dm / 1440);
  snprintf(b, sizeof(b), "• REG %u:%02u / %s", (unsigned) (t / 3600), (unsigned) (t / 60 % 60), du);
  lv_label_set_text(lv_obj_get_child(hr, 0), b);
  lv_obj_set_style_bg_color(hr, lv_color_hex(0xCC6666), 0);
} else {
  lv_label_set_text(lv_obj_get_child(hr, 0), "REGISTRATIE UIT");
  lv_obj_set_style_bg_color(hr, lv_color_hex(0x555566), 0);
}
lv_label_set_text(lv_obj_get_child(id(reg_knop), 0), a->logging() ? "STOP" : "START");
lv_obj_set_style_bg_color((lv_obj_t *) id(reg_knop), a->logging() ? lv_color_hex(0xCC6666) : lv_color_hex(0x66CC66), 0);
"""

# real AS7341: F1..F8 (415..680 nm), NIR, CLEAR -> bars relative to the strongest colour channel
# gain X2 + ASTEP 1999: 4x more headroom than X8/599 (that one saturated at 100 % in normal daylight)
AS_GAIN, AS_ATIME, AS_ASTEP = "X2", 29, 1999
AS_FS = min(65535, (AS_ATIME + 1) * (AS_ASTEP + 1))      # full scale of the ADC counts
licht_lambda = """float ch[10] = {id(as_f1).state, id(as_f2).state, id(as_f3).state, id(as_f4).state, id(as_f5).state,
                id(as_f6).state, id(as_f7).state, id(as_f8).state, id(as_nir).state, id(as_clear).state};
static const int nm[8] = {415, 445, 480, 515, 555, 590, 630, 680};
float mx = 1; int piek = 0;
for (int i = 0; i < 8; i++) { if (isnan(ch[i])) ch[i] = 0; if (ch[i] > mx) { mx = ch[i]; piek = i; } }
if (isnan(ch[8])) ch[8] = 0;
if (isnan(ch[9])) ch[9] = 0;
"""
AS_TMS = (AS_ATIME + 1) * (AS_ASTEP + 1) * 2.78 / 1000   # integration time in ms
AS_GAIN_X = float(AS_GAIN[1:])
# CIE 1931 colour matching functions (x, y, z) at the centres of F1..F8: 415 445 480 515 555 590 630 680 nm
CIE = [(0.0889, 0.0026, 0.4265), (0.3422, 0.0305, 1.7596), (0.0956, 0.1390, 0.8130), (0.0363, 0.6065, 0.1182),
       (0.5140, 0.9950, 0.0063), (1.0263, 0.7570, 0.0011), (0.6424, 0.2650, 0.0001), (0.0468, 0.0170, 0.0000)]
licht_lambda += f"""// estimates from the 8 colour channels as "basic counts" (per 1x gain and per ms):
//   Y (brightness as the eye sees it) -> lux via the factor lux_k (calibrate with IJK - / +),
//   x, y chromaticity -> colour temperature (McCamy). Not calibrated per channel: treat as approximate.
static const float CX[8] = {{{", ".join(f"{c[0]}f" for c in CIE)}}};
static const float CY[8] = {{{", ".join(f"{c[1]}f" for c in CIE)}}};
static const float CZ[8] = {{{", ".join(f"{c[2]}f" for c in CIE)}}};
float X = 0, Y = 0, Z = 0;
for (int i = 0; i < 8; i++) {{
  float bc = ch[i] / ({AS_GAIN_X}f * {AS_TMS:.2f}f);
  X += CX[i] * bc; Y += CY[i] * bc; Z += CZ[i] * bc;
}}
bool vol = ch[9] >= {AS_FS} * 0.98f;
float lux = vol ? -1.0f : Y * id(lux_k);
float cct = -1;
float som = X + Y + Z;
if (som > 0.5f && !vol) {{
  float x = X / som, y = Y / som, n = (x - 0.3320f) / (0.1858f - y);
  float k = 449.0f * n * n * n + 3525.0f * n * n + 6823.3f * n + 5520.33f;
  if (k > 1500 && k < 20000) cct = k;
}}
int fl = id(fl_hz);
const char *flt = fl < 0 ? "-- (TIK FLIKKER)" : fl == 0 ? "GEEN" : fl == 1 ? "JA (?? HZ)" : fl == 100 ? "100 HZ" : "120 HZ";
static mt::LichtStaat st;
mt::teken_licht((lv_obj_t *) id(sp_canvas), st, ch, ch[8], lux, cct, vol, id(as_licht).state,
                ch[9] > 0 ? ch[8] * 100.0f / ch[9] : 0.0f, flt, id(as_led));
lv_label_set_text(id(led_lbl), id(as_led) ? "LED\\nAAN" : "LED\\nUIT");
"""

# dew point (Magnus, Sonntag 1990 constants), valid -45..60 °C
dauwpunt_lambda = """float t = id(sht_t).state, rv = id(sht_rv).state;
if (isnan(t) || isnan(rv) || rv <= 0) return NAN;
const float a = 17.62f, b = 243.12f;
float g = logf(rv / 100.0f) + a * t / (b + t);
return b * g / (a - g);
"""

# ACTUEEL: big numbers with a Dutch decimal comma
def _ids(prefix):
    return ", ".join(f"(lv_obj_t *) id({prefix}{i})" for i in range(PAR_N))


act_lambda = KOMMA + f"""uint32_t m = id(par_mask);
int sel[{PAR_N}], n = 0;
for (int q = 0; q < {PAR_N}; q++) if (m & (1u << q)) sel[n++] = q;
lv_obj_t *k[{PAR_N}] = {{{_ids("ac_k")}}};
lv_obj_t *g[{PAR_N}] = {{{_ids("ac_g")}}};
lv_obj_t *s[{PAR_N}] = {{{_ids("ac_s")}}};
lv_obj_t *u[{PAR_N}] = {{{_ids("ac_u")}}};
static const char *eenh[{PAR_N}] = {{{", ".join(f'"{p[3]}"' for p in PARAMS)}}};
static const int dec[{PAR_N}] = {{{", ".join(str(p[4]) for p in PARAMS)}}};
bool groot = n <= 6;
static uint32_t vorig = 0xFFFFFFFF;
if (m != vorig) {{   // the choice changed: lay the tiles out again
  vorig = m;
  for (int q = 0; q < {PAR_N}; q++) lv_obj_add_flag(k[q], LV_OBJ_FLAG_HIDDEN);
  int cols = n <= 3 ? 1 : 2, rows = (n + cols - 1) / cols;
  int h = rows ? std::min(84, (248 - (rows - 1) * 6) / rows) : 0, bw = cols == 1 ? {XW} : {(XW - 6) // 2};
  for (int j = 0; j < n; j++) {{
    int q = sel[j];
    lv_obj_set_pos(k[q], {X0} + (j % cols) * (bw + 6), 42 + (j / cols) * (h + 6));
    lv_obj_set_size(k[q], bw, h);
    lv_obj_remove_flag(k[q], LV_OBJ_FLAG_HIDDEN);
    if (groot) {{ lv_obj_remove_flag(g[q], LV_OBJ_FLAG_HIDDEN); lv_obj_remove_flag(u[q], LV_OBJ_FLAG_HIDDEN);
                 lv_obj_add_flag(s[q], LV_OBJ_FLAG_HIDDEN); }}
    else {{ lv_obj_add_flag(g[q], LV_OBJ_FLAG_HIDDEN); lv_obj_add_flag(u[q], LV_OBJ_FLAG_HIDDEN);
           lv_obj_remove_flag(s[q], LV_OBJ_FLAG_HIDDEN); }}
  }}
  if (n == 0) lv_obj_remove_flag((lv_obj_t *) id(ac_leeg), LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag((lv_obj_t *) id(ac_leeg), LV_OBJ_FLAG_HIDDEN);
}}
float v[{PAR_N}] = {{{", ".join(p[5] for p in PARAMS)}}};
char b[24];
for (int j = 0; j < n; j++) {{
  int q = sel[j];
  if (isnan(v[q])) snprintf(b, sizeof(b), "--");
  else if (groot) snprintf(b, sizeof(b), "%.*f", dec[q], v[q]);
  else snprintf(b, sizeof(b), "%.*f%s", dec[q], v[q], eenh[q]);
  komma(b);
  lv_label_set_text(groot ? g[q] : s[q], b);
}}
float rv = id(sht_rv).state;
char info[72];
if (isnan(rv)) snprintf(info, sizeof(info), "KEUZE IN 2.1 PARAMETERS · %d GEKOZEN", n);
else snprintf(info, sizeof(info), "KLIMAAT %s (RV %.0f %%) · KEUZE IN 2.1 PARAMETERS",
              rv < 30 ? "DROOG" : rv > 65 ? "VOCHTIG" : "PRIMA", rv);
lv_label_set_text(id(ac_info), info);
"""

# WARMTEBEELD: redraw only when the camera has a new full image (about 2 per second at 4 Hz sub-pages)
wb_lambda = f"""auto *m = id(mlx);
if (!m->ready()) {{ lv_label_set_text(id(wb_status), m->is_failed() ? "GEEN CAMERA OP 0X33" : "CAMERA START OP ..."); return; }}
if (m->frame_count() == id(wb_last)) return;
id(wb_last) = m->frame_count();
{WB_BEREIK}lv_draw_buf_t *db = lv_canvas_get_draw_buf((lv_obj_t *) id(wb_canvas));
m->render_rgb565((uint16_t *) db->data, {WB_W}, {WB_H}, db->header.stride / 2, lo, hi, id(wb_spiegel), id(wb_flip));
lv_obj_invalidate((lv_obj_t *) id(wb_canvas));
static bool schaal = false;
if (!schaal) {{
  schaal = true;
  lv_draw_buf_t *sb = lv_canvas_get_draw_buf((lv_obj_t *) id(wb_schaal));
  m->render_scale((uint16_t *) sb->data, 12, {WB_H}, sb->header.stride / 2);
  lv_obj_invalidate((lv_obj_t *) id(wb_schaal));
}}
auto zet = [](void *obj, float v, const char *fmt) {{
  char b[16];
  if (isnan(v)) {{ snprintf(b, sizeof(b), "--"); }}
  else {{ snprintf(b, sizeof(b), fmt, v); for (char *p = b; *p; p++) if (*p == '.') *p = ','; }}
  lv_label_set_text((lv_obj_t *) obj, b);
}};
zet(id(wb_hi), hi, "%.1f°");
zet(id(wb_lo), lo, "%.1f°");
zet(id(wb_mid), m->center_temp(), "%.1f");
zet(id(wb_max), m->max_temp(), "%.1f");
zet(id(wb_min), m->min_temp(), "%.1f");
zet(id(wb_fps), m->fps(), "%.1f");
if (millis() - id(wb_melding_t) < 4000 && !id(wb_melding).empty()) return;   // keep "OPGESLAGEN: ..." visible
char s[64];
snprintf(s, sizeof(s), "MLX90640 · 32 X 24 · SENSOR %.1f °C · %s%s", m->ambient_temp(),
         id(wb_spiegel) ? "GESPIEGELD " : "", id(wb_flip) ? "OMGEDRAAID" : "");
for (char *p = s; *p; p++) if (*p == '.') *p = ',';
lv_label_set_text(id(wb_status), s);
"""

# LASERAFSTAND: new measurement -> big metres, bar, min/max, status
la_lambda = """auto *l = id(laser);
static const char *mn[4] = {"MODUS\\nAFSTAND", "MODUS\\nOPPERVLAK", "MODUS\\nINHOUD", "MODUS\\nPYTHAG."};
lv_label_set_text((lv_obj_t *) id(zl_laser_0), mn[id(la_modus)]);
lv_label_set_text((lv_obj_t *) id(zl_laser_1), id(la_modus) == 0 ? (id(la_houd) ? "MEET\\n(LOS)" : "MEET\\n(VAST)") : "MEET");
lv_label_set_text(lv_obj_get_child((lv_obj_t *) id(la_prec_k), 0),
                  mt::LASER.gem ? "GEMIDDELD (25X)" : id(la_precies) ? "PRECIES" : "SNEL");
lv_label_set_text(lv_obj_get_child((lv_obj_t *) id(la_bundel_k), 0), id(la_smal) ? "BUNDEL SMAL" : "BUNDEL BREED");
auto &st = mt::LASER;
bool kapot = l->is_failed();
if (!kapot && !id(la_houd) && l->ready() && l->count() != id(la_last)) {
  id(la_last) = l->count();
  bool ok = l->valid();
  float mm = mt::laser_vanaf(l->distance_mm(), id(la_achter));
  if (ok) { id(la_min) = std::min(id(la_min), mm); id(la_max) = std::max(id(la_max), mm); }
  mt::laser_meet(st, mm, ok, millis());
}
uint8_t s = l->range_status();
const char *t = kapot ? "GEEN LASER OP 0X29" : l->valid() ? "GELDIGE METING" : s == 1 ? "ONRUSTIG SIGNAAL" :
                s == 2 ? "TE ZWAK SIGNAAL" : s == 4 ? "BUITEN BEREIK" : s == 7 ? "TE VER WEG" : "GEEN GELDIGE METING";
float vak[3] = {id(la_v0), id(la_v1), id(la_v2)};
mt::teken_laser((lv_obj_t *) id(la_canvas), st, id(la_modus), id(la_houd), vak, id(la_n), id(la_min), id(la_max),
                l->rate_hz(), l->budget() >= 200, t, kapot, id(la_smal), l->signal_kcps(), l->ambient_kcps(),
                id(la_achter));
"""

# WIFI-ANALYSE: side labels + one step of the analyser (scan result, drawing, geiger tick)
wfa_lambda = """static const char *mn[4] = {"WEERGAVE\\nKANALEN", "WEERGAVE\\nRADAR", "WEERGAVE\\nLIJST", "WEERGAVE\\nZOEKEN"};
lv_label_set_text((lv_obj_t *) id(zl_wfa_0), mn[id(wfa_modus) % 4]);
lv_label_set_text((lv_obj_t *) id(zl_wfa_1), id(wfa_piep) ? "GEIGER\\n•" : "GEIGER");
lv_label_set_text((lv_obj_t *) id(zl_wfa_2), id(wfa_pauze) ? "PAUZE\\n•" : "PAUZE");
wfa::stap((lv_obj_t *) id(wfa_canvas), id(wfa_modus) % 4, id(wfa_piep), id(wfa_pauze),
          [](float hz) { id(mars)->beep(hz, 25); });
"""

# CO2-METER: value, last hour from the graph history, rate of change over the last 10 minutes
co2_lambda = f"""float ppm = id(scd_co2).state;
float *buf = id(gr_buf);
int n = buf == nullptr ? 0 : id(gr_count);
static float hist[60];
int m = 0, stap = std::max(1, (n + 59) / 60);
float acc = 0; int an = 0;
float t_oud = NAN, v_oud = NAN, v_nieuw = NAN; int k_oud = 0, k_nieuw = 0;
const int kolom = {PARAMS.index(next(q for q in PARAMS if q[0] == "CO2"))};
for (int k = 0; k < n; k++) {{
  float v = buf[kolom * {GR_LEN} + (id(gr_pos) - n + k + {GR_LEN}) % {GR_LEN}];
  if (!isnan(v)) {{
    acc += v; an++;
    if (k >= n - 600 / {GR_STAP}) {{ if (isnan(v_oud)) {{ v_oud = v; k_oud = k; }} v_nieuw = v; k_nieuw = k; }}
  }}
  if ((k + 1) % stap == 0 || k == n - 1) {{
    if (m < 60) hist[m++] = an ? acc / an : NAN;
    acc = 0; an = 0;
  }}
}}
float min = (k_nieuw - k_oud) * {GR_STAP} / 60.0f;
float helling = (isnan(v_oud) || min < 3) ? NAN : (v_nieuw - v_oud) / min;
(void) t_oud;
static mt::Co2Staat st;
mt::teken_co2((lv_obj_t *) id(co2_canvas), st, ppm, hist, m, helling);
"""

# KOMPAS: turning rose (the red mark on top = where the X arrow points), degrees, 16-point direction
ko_lambda = f"""auto *k = id(kompas);
if (k->is_failed()) {{ lv_label_set_text(id(ko_cal), "GEEN KOMPAS OP 0X2C"); return; }}
if (!k->ready()) return;
float h = k->heading();
static mt::KompasStaat ks;
mt::teken_kompas((lv_obj_t *) id(ko_canvas), ks, h, id(ko_doel));
{{
  char d[48];
  if (id(ko_doel) < 0) snprintf(d, sizeof(d), "DOEL: TIK DOEL VAST");
  else {{
    float dif = fmodf(id(ko_doel) - h + 540.0f, 360.0f) - 180.0f;
    if (fabsf(dif) < 3) snprintf(d, sizeof(d), "DOEL %.0f° · OP KOERS", id(ko_doel));
    else snprintf(d, sizeof(d), "DOEL %.0f° · %.0f° %s", id(ko_doel), fabsf(dif), dif > 0 ? "RECHTS" : "LINKS");
  }}
  lv_label_set_text(id(ko_doel_l), d);
  lv_obj_set_style_text_color((lv_obj_t *) id(ko_doel_l), id(ko_doel) >= 0 && fabsf(fmodf(id(ko_doel) - h + 540.0f, 360.0f) - 180.0f) < 3
                              ? lv_color_hex(0x66CC66) : lv_color_hex(0x9999FF), 0);
  lv_label_set_text((lv_obj_t *) id(zl_kompas_1), id(ko_doel) < 0 ? "DOEL\\nVAST" : "DOEL\\nWIS");
}}
static const char *wind[16] = {{"N", "NNO", "NO", "ONO", "O", "OZO", "ZO", "ZZO",
                                "Z", "ZZW", "ZW", "WZW", "W", "WNW", "NW", "NNW"}};
char b[40];
snprintf(b, sizeof(b), "%.0f°", h); lv_label_set_text(id(ko_graad), b);
lv_label_set_text(id(ko_wind), wind[((int) ((h + 11.25f) / 22.5f)) % 16]);
snprintf(b, sizeof(b), "%.1f", k->strength());
for (char *p = b; *p; p++) if (*p == '.') *p = ',';
lv_label_set_text(id(ko_veld), b);
if (k->calibrating()) {{
  int pc = (int) (k->cal_progress() * 100);
  // bit order: laser end up / down, top edge up / down, screen up / down
  static const char *kant[6] = {{"LASER OMHOOG", "LASER OMLAAG", "BOVENRAND OMHOOG", "BOVENRAND OMLAAG",
                                 "SCHERM OMHOOG", "SCHERM OMLAAG"}};
  uint8_t kb = k->cal_kanten();
  int nog = 6 - __builtin_popcount(kb);
  char t[160];
  if (nog > 3) snprintf(t, sizeof(t), "DRAAI LANGZAAM: ELKE KANT 1X OMHOOG · %d/6", 6 - nog);
  else if (nog > 0) {{
    int n = snprintf(t, sizeof(t), "%d/6 · NOG:", 6 - nog);
    bool eerste = true;
    for (int i = 0; i < 6; i++)
      if (!(kb & (1 << i)) && n < (int) sizeof(t) - 24) {{
        n += snprintf(t + n, sizeof(t) - n, "%s %s", eerste ? "" : " ·", kant[i]);
        eerste = false;
      }}
  }} else snprintf(t, sizeof(t), "ALLE 6 KANTEN GEHAD · TIK KALIBREREN OM OP TE SLAAN");
  lv_label_set_text(id(ko_cal), t);
  lv_bar_set_value((lv_obj_t *) id(ko_bar), pc, LV_ANIM_OFF);
  lv_obj_set_style_text_color((lv_obj_t *) id(ko_cal), lv_color_hex(0xFF9900), 0);
}} else if (millis() - id(ko_melding_t) < 4000 && !id(ko_melding).empty()) {{
  lv_label_set_text(id(ko_cal), id(ko_melding).c_str());
}} else {{
  lv_label_set_text(id(ko_cal), k->calibrated() ? "GEKALIBREERD" : "NOG NIET GEKALIBREERD · TIK KALIBREREN");
  lv_obj_set_style_text_color((lv_obj_t *) id(ko_cal), k->calibrated() ? lv_color_hex(0x66CC66) : lv_color_hex(0xFF9900), 0);
  lv_bar_set_value((lv_obj_t *) id(ko_bar), k->calibrated() ? 100 : 0, LV_ANIM_OFF);
}}
"""


# TOONGENERATOR: frequency, note name, shape buttons, start/stop
to_lambda = KOMMA + """auto *a = id(mars);
bool aan = a->tone_running();
int vorm = id(to_vorm);
float f = (aan && vorm == 3) ? a->tone_hz_now() : id(to_hz);
char b[40];
// five digits, leading zeros dimmed; noise has no frequency
lv_obj_t *dg[5] = {(lv_obj_t *) id(to_d0), (lv_obj_t *) id(to_d1), (lv_obj_t *) id(to_d2), (lv_obj_t *) id(to_d3),
                   (lv_obj_t *) id(to_d4)};
int v = (int) roundf(f), deler = 10000;
bool voor = true;
for (int i = 0; i < 5; i++, deler /= 10) {
  int c = (v / deler) % 10;
  if (c != 0 || i == 4) voor = false;
  b[0] = vorm == 2 ? '-' : (char) ('0' + c); b[1] = 0;
  lv_label_set_text(dg[i], b);
  lv_obj_set_style_text_color(dg[i], vorm == 2 ? lv_color_hex(0x555566) : voor ? lv_color_hex(0x3A3A48) :
                              (aan ? lv_color_hex(0xFF9900) : lv_color_hex(0xFFCC99)), 0);
}
static const char *namen[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
if (vorm == 2) { lv_label_set_text(id(to_noot), "RUIS"); lv_label_set_text(id(to_cent), "WIT"); }
else if (vorm == 3 && !aan) { lv_label_set_text(id(to_noot), "SWEEP"); lv_label_set_text(id(to_cent), "100 HZ - 10 KHZ"); }
else {
  float midi = 69.0f + 12.0f * log2f(f / 440.0f);
  int nr = (int) roundf(midi), cent = (int) roundf((midi - nr) * 100.0f);
  snprintf(b, sizeof(b), "%s%d", namen[((nr % 12) + 12) % 12], nr / 12 - 1); lv_label_set_text(id(to_noot), b);
  snprintf(b, sizeof(b), "%+d CENT", cent); lv_label_set_text(id(to_cent), b);
}
static int g_vorm = -1; static float g_hz = -1; static bool g_aan = false;
if (vorm != g_vorm || fabsf(f - g_hz) > 0.5f || aan != g_aan) {
  g_vorm = vorm; g_hz = f; g_aan = aan;
  mt::teken_golf((lv_obj_t *) id(to_golf), vorm, f, aan);
}
lv_obj_t *k = (lv_obj_t *) id(to_knop);
lv_label_set_text(lv_obj_get_child(k, 0), aan ? "STOP" : "START");
lv_obj_set_style_bg_color(k, aan ? lv_color_hex(0xCC6666) : lv_color_hex(0x66CC66), 0);
lv_obj_t *vk[4] = {(lv_obj_t *) id(to_v0), (lv_obj_t *) id(to_v1), (lv_obj_t *) id(to_v2), (lv_obj_t *) id(to_v3)};
for (int i = 0; i < 4; i++) {
  lv_obj_set_style_bg_color(vk[i], i == vorm ? lv_color_hex(0xFF9900) : lv_color_hex(0x1C1C26), 0);
  lv_obj_set_style_text_color(lv_obj_get_child(vk[i], 0), i == vorm ? lv_color_hex(0x000000) : lv_color_hex(0xFFFFFF), 0);
}
"""

# HOOGTE: height difference from the pressure (barometric formula), absolute estimate, weather trend
ho_lambda = f"""float p = id(bmp_p).state;
static mt::HoogteStaat st;
if (isnan(p)) {{ mt::teken_hoogte((lv_obj_t *) id(ho_canvas), st, 0, NAN, 0, nullptr, 0, NAN, 0); return; }}
static float ps = 0;
ps = ps == 0 ? p : ps + 0.2f * (p - ps);           // a little smoothing: steadier tenths of a metre
id(ho_ps) = ps;
if (id(ho_p0) <= 0) id(ho_p0) = ps;                 // first reading = 0 m
float dh = 44330.0f * (1.0f - powf(ps / id(ho_p0), 0.190295f));
float h = 44330.0f * (1.0f - powf(ps / 1013.25f, 0.190295f));
// pressure history (one sample per {GR_STAP} s, up to an hour) -> at most 60 points for the graph + the trend
float *buf = id(gr_buf);
int n = buf == nullptr ? 0 : id(gr_count);
static float hist[60];
int m = 0, stap = std::max(1, (n + 59) / 60);
float oud = NAN, nieuw = NAN; int k_oud = 0, k_nieuw = 0;
float acc = 0; int an = 0;
for (int k = 0; k < n; k++) {{
  float v = buf[{PARAMS.index(next(q for q in PARAMS if q[0] == "LUCHTDRUK"))} * {GR_LEN} + (id(gr_pos) - n + k + {GR_LEN}) % {GR_LEN}];
  if (!isnan(v)) {{
    if (isnan(oud)) {{ oud = v; k_oud = k; }}
    nieuw = v; k_nieuw = k;
    acc += v; an++;
  }}
  if ((k + 1) % stap == 0 || k == n - 1) {{
    if (m < 60) hist[m++] = an ? acc / an : NAN;
    acc = 0; an = 0;
  }}
}}
float min = (k_nieuw - k_oud) * {GR_STAP} / 60.0f;
float per_u = (isnan(oud) || min < 10) ? NAN : (nieuw - oud) / (min / 60.0f);
mt::teken_hoogte((lv_obj_t *) id(ho_canvas), st, dh, ps, h, hist, m, per_u, min);
"""

# HOEKMETER: flat = tilt along the length, upright = angle of the bottom edge (in-plane rotation)
hk_lambda = """float ax = id(imu_ax).state, ay = id(imu_ay).state, az = id(imu_az).state;
if (isnan(ax) || isnan(ay) || isnan(az)) return;
float a_r = ax, a_u = -ay, a_o = -az;            // screen axes: right, up, out of the screen (see 4.1)
bool plat = fabsf(a_o) > 0.7f;
float abs_h = plat ? atan2f(a_r, a_o) * 57.2958f : atan2f(-a_r, a_u) * 57.2958f;
id(hk_abs) = abs_h;
float h = abs_h - (id(hk_rel) ? id(hk_ref) : 0.0f);
while (h > 180.0f) h -= 360.0f;
while (h < -180.0f) h += 360.0f;
static float hs = 0;
if (!id(hk_vast)) hs += (fabsf(h - hs) > 5.0f ? 1.0f : 0.35f) * (h - hs);   // calm, but follow big moves at once
static mt::HoekStaat st;
mt::teken_hoek((lv_obj_t *) id(hk_canvas), st, hs, id(hk_rel), plat, id(hk_vast));
"""

# CONDENSATIE: thermal image against the dew point of the air (SHT45)
cd_lambda = KOMMA + f"""auto *m = id(mlx);
lv_obj_t *oo = (lv_obj_t *) id(cd_oordeel);
auto oordeel = [&](const char *t, uint32_t kleur) {{
  lv_label_set_text(lv_obj_get_child(oo, 0), t); lv_obj_set_style_bg_color(oo, lv_color_hex(kleur), 0); }};
if (m->is_failed()) {{ oordeel("GEEN CAMERA OP 0X33", 0xCC6666); return; }}
float td = id(sht_dp).state;
if (isnan(td)) {{ oordeel("GEEN DAUWPUNT: SHT45 ONTBREEKT", 0xCC6666); return; }}
if (!m->ready()) {{ oordeel("CAMERA START OP ...", 0xFFCC99); return; }}
if (m->frame_count() == id(cd_last)) return;
id(cd_last) = m->frame_count();
lv_draw_buf_t *db = lv_canvas_get_draw_buf((lv_obj_t *) id(cd_canvas));
float deel = m->render_dew((uint16_t *) db->data, {WB_W}, {WB_H}, db->header.stride / 2, td, 3.0f,
                           id(wb_spiegel), id(wb_flip));
lv_obj_invalidate((lv_obj_t *) id(cd_canvas));
char b[64];
snprintf(b, sizeof(b), "%.1f", td); komma(b); lv_label_set_text(id(cd_dp), b);
snprintf(b, sizeof(b), "LUCHT %.1f °C · %.0f %% RV", id(sht_t).state, id(sht_rv).state); komma(b);
lv_label_set_text(id(cd_lucht), b);
float koud = m->min_temp(), marge = koud - td;
snprintf(b, sizeof(b), "%.1f", koud); komma(b); lv_label_set_text(id(cd_koud), b);
snprintf(b, sizeof(b), "MARGE %+.1f °C BOVEN DAUWPUNT", marge); komma(b); lv_label_set_text(id(cd_marge), b);
if (marge < 0) oordeel("CONDENSATIE: KOUDSTE PLEK LIGT ONDER HET DAUWPUNT", 0x6688FF);
else if (marge < 3.0f) {{ snprintf(b, sizeof(b), "RISICO: %.0f %% VAN HET BEELD BINNEN 3 °C", deel * 100.0f);
  oordeel(b, 0xFF9900); }}
else oordeel("DROOG: OVERAL MEER DAN 3 °C BOVEN HET DAUWPUNT", 0x66CC66);
"""

# TRILLING: deviation of the total acceleration from its slow average (gravity removed), RMS per 0.5 s
tr_lambda = """float ax = id(imu_ax).state, ay = id(imu_ay).state, az = id(imu_az).state;
if (isnan(ax) || isnan(ay) || isnan(az)) return;
static mt::TrilStaat st;
if (id(tr_piek) < 0) { st.piek = 0; id(tr_piek) = 0; }
mt::tril_meet(st, ax, ay, az);
static int tel = 0;
if (++tel >= 5) { tel = 0; mt::teken_tril((lv_obj_t *) id(tr_canvas), st); }
"""

# STOPWATCH
sw_lambda = """uint32_t t = id(sw_acc) + (id(sw_loopt) ? millis() - id(sw_t0) : 0);
lv_obj_t *k = (lv_obj_t *) id(sw_knop);
lv_label_set_text(lv_obj_get_child(k, 0), id(sw_loopt) ? "STOP" : (id(sw_acc) > 0 ? "DOORGAAN" : "START"));
lv_obj_set_style_bg_color(k, id(sw_loopt) ? lv_color_hex(0xCC6666) : lv_color_hex(0x66CC66), 0);
static mt::StopStaat st;
mt::teken_stopwatch((lv_obj_t *) id(sw_canvas), st, t, id(sw_loopt), id(sw_rondes));
"""

# ---- menu 1: Home Assistant ----
HA_OK = "bool ha = api::global_api_server->is_connected();\n"

# notifications: dot on the main menu and on 1.3, bar on 1 HUISSYSTEMEN (every 2 s, on every screen)
ha_meld_lambda = HA_OK + f"""int upd = id(ha_updates).has_state() ? (int) id(ha_updates).state : 0;
int bu = id(ha_bu_st).has_state() ? (int) id(ha_bu_st).state : 0;
bool pi_weg = (id(ha_rpih).has_state() && !id(ha_rpih).state) || (id(ha_rpin).has_state() && !id(ha_rpin).state);
bool alarm = false;
{"".join(f"alarm |= id({v}).has_state() && id({v}).state;" + chr(10) for v in HA_VEILIG)}std::string m;
auto erbij = [&](const char *t) {{ if (!m.empty()) m += " · "; m += t; }};
char b[40];
if (alarm) erbij("! ROOK / CO / WATER ALARM");
if (bu > 0) {{ snprintf(b, sizeof(b), "! %d BACK-UP STORING%s", bu, bu > 1 ? "EN" : ""); erbij(b); }}
if (pi_weg) erbij("! PI ONBEREIKBAAR");
if (upd > 0) {{ snprintf(b, sizeof(b), "%d UPDATE%s", upd, upd > 1 ? "S" : ""); erbij(b); }}
bool melding = ha && (alarm || bu > 0 || pi_weg || upd > 0);
for (lv_obj_t *s : {{(lv_obj_t *) id(hm_stip), (lv_obj_t *) id(hu_stip)}}) {{
  if (melding) lv_obj_remove_flag(s, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(s, LV_OBJ_FLAG_HIDDEN);
}}
lv_label_set_text(id(hu_txt), !ha ? "GEEN VERBINDING MET HOME ASSISTANT" : m.empty() ? "ALLES NOMINAAL" : m.c_str());
lv_obj_set_style_bg_color((lv_obj_t *) id(hu_bar), !ha ? lv_color_hex(0x555566) : alarm ? lv_color_hex(0xCC6666) :
                          melding ? lv_color_hex(0xFF9900) : lv_color_hex(0x66CC66), 0);
lv_label_set_text((lv_obj_t *) id(zl_huis_0), ha ? "HA\\nVERBONDEN" : "GEEN\\nHA");
"""

# 1.1 BEDIENING: tiles follow the real state in the house
bed_lambda = HA_OK + TV_AAN.replace("auto aan =", "auto tv_aan =") + f"""static const uint32_t kl[{len(BED)}] = {{{", ".join(hexc(k) for _, k, _ in BED)}}};
bool aan[{len(BED)}];
bool bekend[{len(BED)}];
{"".join(f"aan[{i}] = id({lid}).state; bekend[{i}] = id({lid}).has_state();" + chr(10) for i, (_, _, _, lid) in enumerate(HA_LICHT))}aan[4] = id(ha_alarm).state; bekend[4] = id(ha_alarm).has_state();
aan[5] = false; bekend[5] = true;
bool tv = tv_aan(id(ha_tv).state), itv = tv_aan(id(ha_itv).state);
aan[6] = tv || itv; bekend[6] = id(ha_tv).has_state();
aan[7] = tv; bekend[7] = id(ha_tv).has_state();
aan[8] = false; bekend[8] = true;
lv_obj_t *k[{len(BED)}] = {{{", ".join(f"(lv_obj_t *) id(bd_k{i})" for i in range(len(BED)))}}};
lv_obj_t *v[{len(BED)}] = {{{", ".join(f"(lv_obj_t *) id(bd_v{i})" for i in range(len(BED)))}}};
lv_obj_t *n[{len(BED)}] = {{{", ".join(f"(lv_obj_t *) id(bd_n{i})" for i in range(len(BED)))}}};
for (int i = 0; i < {len(BED)}; i++) {{
  bool ok = ha && bekend[i];
  const char *t = !ok ? "--" : i == 5 || i == 8 ? "TIK" : i == 6 ? (tv && itv ? "AAN" : tv || itv ? "DEELS" : "UIT")
                  : (aan[i] ? "AAN" : "UIT");
  lv_label_set_text(v[i], t);
  bool vol = ok && aan[i] && i != 5 && i != 8;
  lv_obj_set_style_bg_color(k[i], vol ? lv_color_hex(kl[i]) : lv_color_hex(0x1C1C26), 0);
  lv_obj_set_style_text_color(v[i], vol ? lv_color_hex(0x000000) : lv_color_hex(kl[i]), 0);
  lv_obj_set_style_text_color(n[i], vol ? lv_color_hex(0x000000) : lv_color_hex(kl[i]), 0);
}}
char b[48];
if (ha && id(ha_lichtw).has_state()) {{ snprintf(b, sizeof(b), "%.1f W", id(ha_lichtw).state);
  for (char *p = b; *p; p++) if (*p == '.') *p = ','; }}
else snprintf(b, sizeof(b), "--");
lv_label_set_text(id(bd_watt), b);
if (millis() - id(bd_melding_t) < 5000 && !id(bd_melding).empty()) lv_label_set_text(id(bd_info), id(bd_melding).c_str());
else lv_label_set_text(id(bd_info), !ha ? "GEEN VERBINDING MET HOME ASSISTANT" :
                       (id(ha_alarm).state ? "ALARM IS GEWAPEND" : "ALARM UIT · TIK ALARM OM IN TE SCHAKELEN"));
int n_aan = 0;
for (int i = 0; i < 4; i++) if (ha && bekend[i] && aan[i]) n_aan++;
snprintf(b, sizeof(b), ha ? "LICHT\\n%d AAN" : "LICHT\\n--", n_aan);
lv_label_set_text((lv_obj_t *) id(zl_bed_0), b);
lv_label_set_text((lv_obj_t *) id(zl_bed_1), !ha || !bekend[4] ? "ALARM\\n--" : aan[4] ? "ALARM\\nAAN" : "ALARM\\nUIT");
"""

# 1.2 GEBRUIKERSDATA
data_lambda = HA_OK + KOMMA + """char b[40];
auto val = [&](int i, sensor::Sensor *s, const char *fmt) {
  if (ha && s->has_state() && !isnan(s->state)) { snprintf(b, sizeof(b), fmt, s->state); komma(b); }
  else snprintf(b, sizeof(b), "--");
  lv_label_set_text(id_v[i], b);
};
auto sub = [&](int i, const char *t) { lv_label_set_text(id_s[i], ha ? t : ""); };
"""
data_lambda = data_lambda.replace(
    "char b[40];",
    "char b[40], c[40];\n"
    f"lv_obj_t *id_v[10] = {{{', '.join(f'(lv_obj_t *) id(gd_v{i})' for i in range(10))}}};\n"
    f"lv_obj_t *id_s[10] = {{{', '.join(f'(lv_obj_t *) id(gd_s{i})' for i in range(10))}}};\n"
    f"lv_obj_t *id_k[10] = {{{', '.join(f'(lv_obj_t *) id(gd_k{i})' for i in range(10))}}};\n"
    # TEMPS / VERMOGEN filter: lay the chosen tiles out again (bigger when there are fewer)
    "static int vorig = -1;\n"
    "int fl = id(gd_filter);\n"
    "if (fl != vorig) {\n"
    "  vorig = fl;\n"
    + "".join(f"  static const int set{n}[] = {{{', '.join(map(str, st))}}};\n" for n, st in enumerate(DATA_SETS))
    + f"  const int *sel = fl == 1 ? set1 : fl == 2 ? set2 : set0;\n"
    f"  int ns = fl == 1 ? {len(DATA_SETS[1])} : fl == 2 ? {len(DATA_SETS[2])} : {len(DATA_SETS[0])};\n"
    "  for (int i = 0; i < 10; i++) lv_obj_add_flag(id_k[i], LV_OBJ_FLAG_HIDDEN);\n"
    "  int rows = (ns + 1) / 2, h = std::min(120, (268 - (rows - 1) * 6) / rows);\n"
    "  for (int j = 0; j < ns; j++) {\n"
    f"    lv_obj_set_pos(id_k[sel[j]], {X0} + (j % 2) * 200, 44 + (j / 2) * (h + 6));\n"
    "    lv_obj_set_size(id_k[sel[j]], 192, h);\n"
    "    lv_obj_remove_flag(id_k[sel[j]], LV_OBJ_FLAG_HIDDEN);\n"
    "  }\n"
    "  lv_label_set_text((lv_obj_t *) id(zl_data_0), fl == 1 ? \"TEMPS\\n•\" : \"TEMPS\");\n"
    "  lv_label_set_text((lv_obj_t *) id(zl_data_1), fl == 2 ? \"VERMOGEN\\n•\" : \"VERMOGEN\");\n"
    "}")
data_lambda += """auto fmt2 = [&](const char *fmt, float v) { if (isnan(v)) snprintf(c, sizeof(c), "--"); else snprintf(c, sizeof(c), fmt, v);
  for (char *p = c; *p; p++) if (*p == '.') *p = ','; return c; };
val(0, id(ha_wk_t), "%.1f°");  sub(0, fmt2("DOEL %.1f°", id(ha_wk_doel).state));
val(1, id(ha_bu_t), "%.1f°");  sub(1, fmt2("DAUWPUNT %.1f°", id(ha_bu_dp).state));
val(2, id(ha_kl_t), "%.1f°");  sub(2, fmt2("%.0f %% RV", id(ha_kl_rv).state));
val(3, id(ha_vl_t), "%.1f°");  sub(3, id(ha_pomp).has_state() ? (id(ha_pomp).state ? "POMP AAN" : "POMP UIT") : "");
val(4, id(ha_p1), "%.0f W");   sub(4, fmt2("LICHT %.0f W", id(ha_lichtw).state));
val(5, id(ha_cv_t), "%.1f°");  sub(5, fmt2("MODULATIE %.0f %%", id(ha_cv_mod).state));
val(6, id(ha_gas), "%.2f M³"); sub(6, fmt2("%.0f STARTS", id(ha_starts).state));
val(7, id(ha_kl_dp), "%.1f°");
val(8, id(ha_lichtw), "%.1f W"); sub(8, "ALLE LAMPEN");
val(9, id(ha_starts), "%.0f");   sub(9, "CV VANDAAG");
std::string r = id(ha_kl_richting).has_state() ? id(ha_kl_richting).state : "";
for (auto &ch : r) ch = toupper(ch);
sub(7, r.empty() ? "" : ("VENTILATIE: " + r).c_str());
"""

# 1.3 TECHNIEK
tech_lambda = HA_OK + f"""lv_obj_t *s[6] = {{{", ".join(f"(lv_obj_t *) id(te_s{i})" for i in range(6))}}};
lv_obj_t *c[6] = {{{", ".join(f"(lv_obj_t *) id(te_c{i})" for i in range(6))}}};
char b[64];
uint32_t kleur[6];
const uint32_t GOED = 0x66CC66, LET = 0xFF9900, FOUT = 0xCC6666, GRIJS_ = 0x555566;
// updates
if (!ha || !id(ha_updates).has_state() || isnan(id(ha_updates).state)) {{ snprintf(b, sizeof(b), "--"); kleur[0] = GRIJS_; }}
else {{ int u = (int) id(ha_updates).state; snprintf(b, sizeof(b), u ? "%d BESCHIKBAAR" : "ALLES BIJGEWERKT", u);
       kleur[0] = u ? LET : GOED; }}
lv_label_set_text(s[0], b);
// back-ups
std::string laatst = id(ha_bu_laatst).has_state() ? id(ha_bu_laatst).state : "";
std::string wanneer = laatst.size() >= 16 ? laatst.substr(8, 2) + "-" + laatst.substr(5, 2) + " " + laatst.substr(11, 5) : "";
int bu = id(ha_bu_st).has_state() ? (int) id(ha_bu_st).state : -1;
if (!ha || bu < 0) {{ snprintf(b, sizeof(b), "--"); kleur[1] = GRIJS_; }}
else if (bu > 0) {{ snprintf(b, sizeof(b), "%d STORING%s · LAATSTE GOED %s", bu, bu > 1 ? "EN" : "", wanneer.c_str()); kleur[1] = FOUT; }}
else {{ snprintf(b, sizeof(b), "OK · LAATSTE %s", wanneer.c_str()); kleur[1] = GOED; }}
lv_label_set_text(s[1], b);
// monitoring
bool rh = id(ha_rpih).state, rn = id(ha_rpin).state, hb = id(ha_hab).state;
if (!ha) {{ snprintf(b, sizeof(b), "--"); kleur[2] = GRIJS_; }}
else if (rh && rn && hb) {{ snprintf(b, sizeof(b), "ALLES NOMINAAL · RPIH · RPIN · HA"); kleur[2] = GOED; }}
else {{ snprintf(b, sizeof(b), "%s%s%s", rh ? "" : "RPIH WEG ", rn ? "" : "RPIN WEG ", hb ? "" : "HA WEG"); kleur[2] = FOUT; }}
lv_label_set_text(s[2], b);
// safety
bool al = false;
{"".join(f"al |= id({v}).state;" + chr(10) for v in HA_VEILIG)}if (!ha) {{ snprintf(b, sizeof(b), "--"); kleur[3] = GRIJS_; }}
else if (al) {{ snprintf(b, sizeof(b), "ALARM! ROOK / CO / WATER"); kleur[3] = FOUT; }}
else {{ snprintf(b, sizeof(b), "GEEN ALARM · ROOK · CO · WATER"); kleur[3] = GOED; }}
lv_label_set_text(s[3], b);
// holiday
if (!ha || !id(ha_vak).has_state()) {{ snprintf(b, sizeof(b), "--"); kleur[4] = GRIJS_; }}
else {{ snprintf(b, sizeof(b), id(ha_vak).state ? "VAKANTIESCHEMA AAN" : "UIT"); kleur[4] = id(ha_vak).state ? LET : 0xFFCC99; }}
lv_label_set_text(s[4], b);
// to-do list
if (!ha || !id(ha_klussen).has_state() || isnan(id(ha_klussen).state)) {{ snprintf(b, sizeof(b), "--"); kleur[5] = GRIJS_; }}
else {{ snprintf(b, sizeof(b), "%.0f OPEN IN KLUSSEN EN TESTS", id(ha_klussen).state); kleur[5] = 0xFFCC99; }}
lv_label_set_text(s[5], b);
for (int i = 0; i < 6; i++) lv_obj_set_style_bg_color(c[i], lv_color_hex(kleur[i]), 0);
// side: the worst of the rows (red > orange > green)
bool fout = false, let = false;
for (int i = 0; i < 6; i++) {{ fout |= kleur[i] == FOUT; let |= kleur[i] == LET; }}
lv_label_set_text((lv_obj_t *) id(zl_tech_0), !ha ? "STATUS\\n--" : fout ? "STATUS\\nFOUT" : let ? "STATUS\\nLET OP" : "STATUS\\nOK");
"""

# STREAMING: highlight the station that plays, status line
sr_lambda = f"""auto *a = id(mars);
int st = a->radio_state();
static const char *namen[{len(ZENDERS)}] = {{{", ".join(f'"{n}"' for n, _, _ in ZENDERS)}}};
static const uint32_t kl[{len(ZENDERS)}] = {{{", ".join(hexc(k) for _, k, _ in ZENDERS)}}};
lv_obj_t *k[{len(ZENDERS)}] = {{{", ".join(f"(lv_obj_t *) id(sr_k{i})" for i in range(len(ZENDERS)))}}};
lv_obj_t *n[{len(ZENDERS)}] = {{{", ".join(f"(lv_obj_t *) id(sr_n{i})" for i in range(len(ZENDERS)))}}};
for (int i = 0; i < {len(ZENDERS)}; i++) {{
  bool deze = st != 0 && st != 3 && i == id(sr_kanaal);
  lv_obj_set_style_bg_color(k[i], deze ? lv_color_hex(kl[i]) : lv_color_hex(0x1C1C26), 0);
  lv_obj_set_style_text_color(n[i], deze ? lv_color_hex(0x000000) : lv_color_hex(kl[i]), 0);
}}
char b[64];
int z = id(sr_kanaal);
const char *naam = (z >= 0 && z < {len(ZENDERS)}) ? namen[z] : "";
if (st == 1) snprintf(b, sizeof(b), "VERBINDEN MET %s ...", naam);
else if (st == 2) snprintf(b, sizeof(b), "SPEELT: %s", naam);
else if (st == 3) snprintf(b, sizeof(b), "STOPPEN ...");
else if (a->radio_failed()) snprintf(b, sizeof(b), "STREAM GESTOPT OF GEEN VERBINDING · TIK OPNIEUW");
else if (!wifi::global_wifi_component->is_connected()) snprintf(b, sizeof(b), "GEEN WIFI");
else snprintf(b, sizeof(b), "KIES EEN ZENDER");
lv_label_set_text(id(sr_status), b);
lv_obj_set_style_bg_color((lv_obj_t *) id(sr_stop), st == 0 ? lv_color_hex(0x555566) : lv_color_hex(0xCC6666), 0);
"""

# PWR button: the AXP2101 latches a short press (released within ~1 s) in IRQ status 2 (0x49) bit 3; enable it in
# 0x41 bit 3, clear by writing 1. Polled every 50 ms. Awake: 2 short presses within 0,8 s = sleep (as SLAAP).
# Asleep: 1 press = screen on, back to the page we were on (the first second after falling asleep is ignored).
PWR_KNOP = f"""static bool klaar = false;
static uint32_t eerste = 0, slaap_t = 0;
uint8_t r, v = 0;
if (!klaar) {{
  r = 0x41;
  if (id(i2c_bus)->write_readv(0x34, &r, 1, &v, 1) != i2c::ERROR_OK) return;
  uint8_t aan[2] = {{0x41, (uint8_t) (v | 0x08)}};   // short-press IRQ on
  uint8_t wis[2] = {{0x49, 0x0F}};                   // clear old key events
  id(i2c_bus)->write_readv(0x34, aan, 2, nullptr, 0);
  id(i2c_bus)->write_readv(0x34, wis, 2, nullptr, 0);
  klaar = true;
  ESP_LOGI("pwr", "PWR button: short press via AXP2101 (0x41 was 0x%02X)", v);
  return;
}}
r = 0x49;
if (id(i2c_bus)->write_readv(0x34, &r, 1, &v, 1) != i2c::ERROR_OK || !(v & 0x08)) return;
uint8_t wis[2] = {{0x49, 0x0F}};
id(i2c_bus)->write_readv(0x34, wis, 2, nullptr, 0);
uint32_t nu = millis();
ESP_LOGI("pwr", "PWR button: short press");
if (id(p_slaap)->is_showing()) {{
  if (nu - slaap_t < 1000) return;
  eerste = 0;
  {SCHERM_AAN.replace(chr(10), chr(10) + "  ")}id(lv)->show_page(id(huidige), LV_SCR_LOAD_ANIM_NONE, 0);
  return;
}}
if (eerste != 0 && nu - eerste < 800) {{
  eerste = 0;
  slaap_t = nu;
  auto c = id(backlight).turn_off();
  c.perform();
  id(lv)->show_page({[p['id'] for p in PAGES].index('p_slaap')}, LV_SCR_LOAD_ANIM_NONE, 0);
}} else eerste = nu;
"""

# WIFI page: current network, list of found networks, messages
wf_lambda =f"""std::string nu = mars_wifi::huidig();
if (!nu.empty()) mars_wifi::herstel_route();   // after a network switch: default route back on the station
char b[80];
if (nu.empty()) snprintf(b, sizeof(b), "NIET VERBONDEN");
else {{
  int ws = mars_wifi::soort();
  snprintf(b, sizeof(b), "%s%s · %d DBM", ws == 1 ? "THUIS: " : ws == 2 ? "HOTSPOT TELEFOON: " : "OPEN: ", nu.c_str(),
           (int) wifi::global_wifi_component->wifi_rssi());
}}
lv_label_set_text(id(wf_nu), b);
auto &v = mars_wifi::netten();
lv_obj_t *k[{WF_N}] = {{{", ".join(f"(lv_obj_t *) id(wf_k{i})" for i in range(WF_N))}}};
lv_obj_t *n[{WF_N}] = {{{", ".join(f"(lv_obj_t *) id(wf_n{i})" for i in range(WF_N))}}};
lv_obj_t *r[{WF_N}] = {{{", ".join(f"(lv_obj_t *) id(wf_r{i})" for i in range(WF_N))}}};
for (int i = 0; i < {WF_N}; i++) {{
  if (i >= (int) v.size()) {{ lv_obj_add_flag(k[i], LV_OBJ_FLAG_HIDDEN); continue; }}
  lv_obj_remove_flag(k[i], LV_OBJ_FLAG_HIDDEN);
  bool hier = v[i].ssid == nu;
  lv_label_set_text(n[i], v[i].ssid.c_str());
  bool bek = !mars_wifi::weg() && mars_wifi::bekend_index(v[i].ssid) >= 0;
  snprintf(b, sizeof(b), "%d DBM · %s", v[i].rssi, hier ? "VERBONDEN" : bek ? "BEKEND" : v[i].open ? "OPEN" : "SLOT");
  lv_label_set_text(r[i], b);
  uint32_t kl = hier ? 0x66CC66 : (bek || v[i].open) ? 0x9999FF : 0x555566;
  lv_obj_set_style_text_color(n[i], lv_color_hex(kl), 0);
  lv_obj_set_style_text_color(r[i], lv_color_hex(kl), 0);
}}
int ts = mars_wifi::test_st();
if (millis() - id(wf_melding_t) < 8000 && !id(wf_melding).empty()) lv_label_set_text(id(wf_st), id(wf_melding).c_str());
else if (ts == 1) lv_label_set_text(id(wf_st), "INTERNETTEST ... (MAX 20 S)");
else if (ts == 2) lv_label_set_text(id(wf_st), mars_wifi::test_txt());
else lv_label_set_text(id(wf_st), v.empty() ? "TIK ZOEKEN" : "");
lv_label_set_text(id(wf_uitleg), ts == 2 && mars_wifi::test_txt2()[0] ? mars_wifi::test_txt2() : "{WF_UITLEG}");
"""

# SOFTWARE page: list of programs, selection, progress while writing, status line
so_lambda = f"""auto *g = id(gast);
auto &v = g->apps();
lv_obj_t *k[{SO_N}] = {{{", ".join(f"(lv_obj_t *) id(so_k{i})" for i in range(SO_N))}}};
lv_obj_t *n[{SO_N}] = {{{", ".join(f"(lv_obj_t *) id(so_n{i})" for i in range(SO_N))}}};
lv_obj_t *r[{SO_N}] = {{{", ".join(f"(lv_obj_t *) id(so_r{i})" for i in range(SO_N))}}};
lv_obj_t *u[{SO_N}] = {{{", ".join(f"(lv_obj_t *) id(so_u{i})" for i in range(SO_N))}}};
static std::string vorig[{SO_N}];
char b[96];
for (int i = 0; i < {SO_N}; i++) {{
  if (i >= (int) v.size()) {{ lv_obj_add_flag(k[i], LV_OBJ_FLAG_HIDDEN); vorig[i].clear(); continue; }}
  lv_obj_remove_flag(k[i], LV_OBJ_FLAG_HIDDEN);
  const auto &a = v[i];
  // tile: title, GAST n (or why it cannot start), explanation; colour of the program, grey when invalid
  if (!a.geldig) snprintf(b, sizeof(b), "%s", a.reden.c_str());
  else snprintf(b, sizeof(b), "%s", a.in_gastvak ? "KLAAR" : "");
  std::string sleutel = a.titel + "|" + b + "|" + a.uitleg;
  if (sleutel != vorig[i]) {{   // only touch the labels when something changed (this runs 4x per second)
    vorig[i] = sleutel;
    lv_label_set_text(n[i], a.titel.c_str());
    lv_label_set_text(r[i], b);
    lv_label_set_text(u[i], a.geldig ? a.uitleg.c_str() : a.naam.c_str());
    lv_obj_set_style_bg_color(k[i], lv_color_hex(a.geldig ? a.kleur : 0x555566), 0);
  }}
  lv_obj_set_style_border_width(k[i], i == g->selectie() ? 3 : 0, 0);
}}
auto t = g->toestand();
lv_obj_t *bar = (lv_obj_t *) id(so_bar);
if (t == mars_gast::SCHRIJVEN || t == mars_gast::HERSTART) {{
  lv_obj_remove_flag(bar, LV_OBJ_FLAG_HIDDEN);
  lv_bar_set_value(bar, t == mars_gast::HERSTART ? 100 : g->voortgang(), LV_ANIM_OFF);
}} else lv_obj_add_flag(bar, LV_OBJ_FLAG_HIDDEN);
std::string m = g->melding();
if (t == mars_gast::SCHRIJVEN) {{ snprintf(b, sizeof(b), "%s %d %%", m.c_str(), g->voortgang()); m = b; }}
lv_label_set_text(id(so_st), m.c_str());
lv_obj_set_style_text_color((lv_obj_t *) id(so_st), lv_color_hex(t == mars_gast::FOUT ? 0xCC6666 : 0xFF9900), 0);
"""

# INSTELLINGEN: info line (address, signal, time on)
inst_info_lambda = """char ip[40] = "--", b[96];
if (wifi::global_wifi_component->is_connected()) {
  auto ips = wifi::global_wifi_component->wifi_sta_ip_addresses();
  ips[0].str_to(ip);
}
uint32_t s = millis() / 1000;
char b2[160];
snprintf(b, sizeof(b), "WIFI %s · %d DBM · AAN %u:%02u U", ip,
         wifi::global_wifi_component->is_connected() ? (int) wifi::global_wifi_component->wifi_rssi() : 0,
         (unsigned) (s / 3600), (unsigned) (s / 60 % 60));
snprintf(b2, sizeof(b2), "%s\\nINTERN %u KB VRIJ (MIN %u) · PSRAM %.1f MB VRIJ", b,
         (unsigned) (heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
         (unsigned) (heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL) / 1024),
         heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1048576.0f);
for (char *q = b2; *q; q++) if (*q == '.') *q = ',';
lv_label_set_text(id(in_info), b2);
"""

# memory in the log every minute (internal RAM is the scarce part: Wi-Fi, TLS, audio DMA)
geheugen_lambda = """ESP_LOGI("geheugen", "intern vrij %u KB (grootste blok %u KB, laagste ooit %u KB) · PSRAM vrij %u KB van %u KB",
         (unsigned) (heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
         (unsigned) (heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024),
         (unsigned) (heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL) / 1024),
         (unsigned) (heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024),
         (unsigned) (heap_caps_get_total_size(MALLOC_CAP_SPIRAM) / 1024));
"""

wp_lambda = """// IMU axes vs. screen (measured 19-11 on the bench, landscape, screen up):
//   sensor X = screen right, sensor Y = screen DOWN, sensor Z = INTO the screen (chip on the back).
float ax = id(imu_ax).state, ay = id(imu_ay).state, az = id(imu_az).state;
if (isnan(ax) || isnan(ay) || isnan(az)) return;
float a_r = ax, a_u = -ay, a_o = -az;           // reading in screen axes: right, up, out of the screen
float p = atan2f(a_r, a_o) * 57.2958f;          // + = right side higher
float r = atan2f(a_u, a_o) * 57.2958f;          // + = top side higher
id(wp_p) = p; id(wp_r) = r;                      // raw, for NUL
lv_label_set_text((lv_obj_t *) id(zl_wp_0), id(wp_nul) ? "NUL\\n•" : "NUL");
lv_label_set_text((lv_obj_t *) id(zl_wp_1), id(wp_houd) ? "HOUD\\n•" : "HOUD");
lv_label_set_text((lv_obj_t *) id(zl_wp_2), id(wp_1d) ? "1D\\n(BUIS)" : "2D\\n(BEL)");
static float hp = 0, hr = 0;
if (!id(wp_houd)) {                              // HOUD: keep the last reading on screen
  if (id(wp_nul)) { p -= id(wp_p0); r -= id(wp_r0); }   // NUL: relative to the stored position
  hp += 0.4f * (p - hp); hr += 0.4f * (r - hr);
}
static mt::WaterpasStaat st;
mt::teken_waterpas((lv_obj_t *) id(wp_canvas), st, hp, hr, id(wp_1d), id(wp_nul), id(wp_houd));
"""

reg_update = """int duur_m = id(reg_duur), int_s = id(reg_int);
long metingen = (long) duur_m * 60 / int_s;
char b[32];
auto duurtekst = [](int m, char *t, size_t n) {
  if (m < 60) snprintf(t, n, "%d MIN", m);
  else if (m < 1440) snprintf(t, n, "%d UUR", m / 60);
  else snprintf(t, n, m / 1440 == 1 ? "%d DAG" : "%d DAGEN", m / 1440);
};
duurtekst(duur_m, b, sizeof(b)); lv_label_set_text(id(lb_duur), b);
snprintf(b, sizeof(b), "%d S", int_s); lv_label_set_text(id(lb_int), b);
snprintf(b, sizeof(b), "%ld", metingen); lv_label_set_text(id(lb_met), b);
snprintf(b, sizeof(b), "%.1f MB", metingen * 64 / 1048576.0f); lv_label_set_text(id(lb_sd), b);
duurtekst(duur_m, b, sizeof(b)); lv_label_set_text(id(lb_nodig), b);
""" + AXP_C + ACCU_TIJD + """// ACCU tile: USB = fixed power; otherwise the estimated hours on the battery
if (usb) snprintf(b, sizeof(b), "USB");
else if (pct >= 0) accu_tijd(accu_h, b, sizeof(b));
else snprintf(b, sizeof(b), "--");
lv_label_set_text(id(lb_accu), b);
bool kort = !usb && duur_m / 60.0f > accu_h;      // the battery will not last the chosen duration
lv_obj_set_style_text_color((lv_obj_t *) id(lb_accu), usb ? lv_color_hex(0x66CC66) : kort ? lv_color_hex(0xCC6666) : lv_color_hex(0x9999FF), 0);
lv_obj_set_style_text_color((lv_obj_t *) id(lb_nodig), kort ? lv_color_hex(0xCC6666) : lv_color_hex(0x9999FF), 0);
lv_label_set_text((lv_obj_t *) id(zl_reg_0), id(reg_ha) ? "NAAR HA\\nAAN" : "NAAR HA\\nUIT");
lv_label_set_text((lv_obj_t *) id(zl_reg_1), id(zuinig) ? "ZUINIG\\nAAN" : "ZUINIG\\nUIT");
"""

# 2.6 BEWAKING: background check, siren, LED blinking, request to show the alarm page / send to HA
al_waarde_c = "float v = NAN;\nswitch (id(al_sensor)) {\n" + "".join(
    f"  case {i}: v = {p_[5]}; break;\n" for i, p_ in enumerate(PARAMS)) + "}\n"
al_lambda = al_waarde_c + """id(al_waarde) = v;
bool over = !isnan(v) && (id(al_boven) ? v > id(al_grens) : v < id(al_grens));
if (!id(al_aan)) { id(al_alarm) = false; id(al_bevestigd) = false; }
else if (id(al_volg)) {                        // VOLGT: signals only while over the limit (STOP silences until safe)
  bool nu = over && !id(al_bevestigd);
  if (nu && !id(al_alarm)) { id(al_naar) = true; if (id(al_ha)) id(al_ha_due) = true; }
  id(al_alarm) = nu;
  if (!over) id(al_bevestigd) = false;
} else {
  if (over && !id(al_alarm) && !id(al_bevestigd)) {
    id(al_alarm) = true;
    id(al_naar) = true;                       // show the alarm page (also wakes the screen)
    if (id(al_ha)) id(al_ha_due) = true;      // event to Home Assistant
  }
  if (!over) id(al_bevestigd) = false;        // after STOP: watch again once it is back on the safe side
}
bool test = id(al_test_t) != 0 && millis() - id(al_test_t) < 3000;
bool actief = id(al_alarm) || test;
// main menu side button: BEWAKING UIT / AAN / ALARM (blinking)
{
  static int vorig = -1;
  int st = id(al_alarm) ? ((millis() / 400) % 2 ? 3 : 2) : id(al_aan) ? 1 : 0;
  if (st != vorig) {
    vorig = st;
    lv_obj_t *l = (lv_obj_t *) id(zl_hoofd_2);   // side column: INSTELLINGEN, SLAAP, BEWAKING, ...
    lv_label_set_text(l, st >= 2 ? "BEWAKING\\nALARM!" : st == 1 ? "BEWAKING\\nAAN" : "BEWAKING\\nUIT");
    static const uint32_t kl[4] = {0xCC6666, 0x66CC66, 0xFF4444, 0x661111};
    lv_obj_set_style_bg_color(lv_obj_get_parent(l), lv_color_hex(kl[st]), 0);
  }
}
// siren: square wave, 1200 / 1800 Hz alternating
static bool klinkt = false;
auto *a = id(mars);
if (actief && id(al_toon)) {
  float hz = (millis() / 400) % 2 ? 1800.0f : 1200.0f;
  if (a->tone_running()) a->tone_set(1, hz); else a->tone_start(1, hz);
  klinkt = true;
} else if (klinkt) { a->tone_stop(); klinkt = false; }
// light: the white LED of the AS7341 blinks; otherwise back to what 4.13 set
static int led = -1;
int led_nu = (actief && id(al_licht)) ? ((millis() / 250) % 2 ? 1 : 0) : (id(as_led) ? 1 : 0);
if (led_nu != led) {
  led = led_nu;
  auto *s = id(as_sensor);
  s->set_register_bit(0xA9, 4);                            // CFG0 REG_BANK: access 0x60..0x74
  s->write_byte(0x74, (led ? 0x80 : 0x00) | 3);           // LED_ACT + 10 mA
  s->write_register_bit(0x70, led, 3);                     // LED_SEL
  s->clear_register_bit(0xA9, 4);
}
"""
al_pagina_lambda = f"""static const char *namen[{len(PARAMS)}] = {{{", ".join(f'"{p_[0]}"' for p_ in PARAMS)}}};
static const char *eenh[{len(PARAMS)}] = {{{", ".join(f'"{p_[3]}"' for p_ in PARAMS)}}};
static const int dec[{len(PARAMS)}] = {{{", ".join(str(p_[4]) for p_ in PARAMS)}}};
""" + AL_STAP_C + """int i = id(al_sensor);
lv_label_set_text((lv_obj_t *) id(zl_alarm_0), id(al_alarm) ? "STOP\\nALARM" : id(al_aan) ? "UIT-\\nSCHAKELEN" : "WAPENEN");
// on/off pills: on = in their colour with AAN, off = dark with grey text
auto schakel = [](lv_obj_t *k, bool aan, uint32_t kleur, const char *naam) {
  char t[24];
  snprintf(t, sizeof(t), "%s %s", naam, aan ? "AAN" : "UIT");
  lv_obj_t *l = lv_obj_get_child(k, 0);
  lv_label_set_text(l, t);
  lv_obj_set_style_bg_color(k, lv_color_hex(aan ? kleur : 0x2A2A38), 0);
  lv_obj_set_style_text_color(l, lv_color_hex(aan ? 0x000000 : 0x8A8AA0), 0);
};
schakel((lv_obj_t *) id(al_toon_k), id(al_toon), 0xFF9900, "TOON");
schakel((lv_obj_t *) id(al_licht_k), id(al_licht), 0xCC99CC, "LICHT");
schakel((lv_obj_t *) id(al_ha_k), id(al_ha), 0x9999FF, "NAAR HA");
lv_label_set_text(lv_obj_get_child((lv_obj_t *) id(al_richting), 0), id(al_boven) ? "BOVEN" : "ONDER");
lv_label_set_text(lv_obj_get_child((lv_obj_t *) id(al_gedrag), 0), id(al_volg) ? "VOLGT" : "VAST");
static mt::AlarmStaat st;
mt::teken_bewaking((lv_obj_t *) id(al_canvas), st, i, namen[i], eenh[i], dec[i], id(al_waarde), id(al_grens), STAP[i],
                   id(al_boven), id(al_aan), id(al_alarm), id(al_toon), id(al_licht), id(al_ha));
"""

rc_lambda = HA_OK + TV_AAN + """bool tv = aan(id(ha_tv).state), itv = aan(id(ha_itv).state);
lv_label_set_text((lv_obj_t *) id(zl_rc_0), id(rc_doel) == 0 ? "TV\\n•" : "TV");
lv_label_set_text((lv_obj_t *) id(zl_rc_1), id(rc_doel) == 1 ? "ITV\\n•" : "ITV");
char b[64];
if (!ha) snprintf(b, sizeof(b), "GEEN VERBINDING MET HA");
else snprintf(b, sizeof(b), "%s · TV %s · ITV %s", id(rc_doel) ? "BEDIEN ITV" : "BEDIEN TV", tv ? "AAN" : "UIT", itv ? "AAN" : "UIT");
lv_label_set_text(id(rc_status), b);
"""

# ================================================================ full config
DUREN = [5, 10, 15, 30, 60, 120, 240, 480, 720, 1440, 2880, 4320, 10080]   # minutes (5 min .. 7 days)
INTERVALLEN = [1, 2, 5, 10, 30, 60, 300, 600]                            # seconds

config = {
    "esphome": {"name": "mars14-demo", "friendly_name": "M.A.R.S. 14 demo",
                "includes": ["mars_wifi.h", "mars_teken.h", "mars_teken2.h", "mars_teken3.h", "mars_wfa.h", "mars_bewaking.h"],   # Wi-Fi page helpers (scan, join an open network)
                # apply the remembered volume step once everything is set up
                "on_boot": [{"priority": -100, "then": [
                                                       # system clock from the RTC right away (also without Wi-Fi):
                                                       # the clock and the date/time in saved file names
                                                       {"pcf85063.read_time": {"id": "rtc"}},
                                                       {"lambda": Lambda(CANVAS_LEEG)},   # no "snow" on the canvases
                                                       # AXP2101 power-off voltage (VSYS, reg 0x24 bits 2:0 =
                                                       # 2.6 V + n x 0.1 V): 3.0 V instead of the factory 2.6 V, so
                                                       # the cell is never drained that deep; not higher, because
                                                       # Wi-Fi current peaks dip VSYS (5 % auto-off does the normal work)
                                                       {"lambda": Lambda(
                                                           "uint8_t r = 0x24, v = 0;\n"
                                                           "if (id(i2c_bus)->write_readv(0x34, &r, 1, &v, 1) == i2c::ERROR_OK) {\n"
                                                           "  uint8_t w[2] = {0x24, (uint8_t) ((v & 0xF8) | 4)};   // 3.0 V\n"
                                                           "  id(i2c_bus)->write(0x34, w, 2);\n"
                                                           "}")},
                                                       {"lambda": Lambda("id(mars)->set_volume_level(id(vol_niv));\n"
                                                                      + MT_FONTS)},
                                                       {"script.execute": "par_toon"},
                                                       {"lambda": Lambda(SCHERM_AAN + DUUR_TOON
                                                                         + "if (id(zuinig)) " + ZUINIG_C)},
                                                       # back from a guest program: simply the main menu (as at boot)
                                                       ]}]},
    "esp32": {"variant": "esp32s3", "board": "esp32-s3-devkitc-1", "flash_size": "16MB",
              # building all LVGL screens takes > 3.5 s in setup() (one time); the default 5 s task watchdog
              # tripped once the setup grew past it -> 15 s
              # TLS buffers (https radio streams, ~40 KB per connection) in PSRAM instead of internal RAM: with
              # internal-only TLS, switching stations ran out of internal RAM (mbedtls -0x7F00, then no I2S DMA)
              # loop task stack 8 -> 16 KB: the generated setup() (all LVGL screens in one function) outgrew 8 KB
              # and silently overwrote the static data in front of the stack (crash in the USB log driver, 22-11)
              "framework": {"type": "esp-idf", "advanced": {"loop_task_stack_size": 16384}, "sdkconfig_options": {
                  "CONFIG_ESP_TASK_WDT_TIMEOUT_S": "15",
                  "CONFIG_MBEDTLS_INTERNAL_MEM_ALLOC": "n",
                  "CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC": "y",
            # smaller TCP segments: phone hotspots behind a VPN drop full-size packets (TLS handshake stalled, 22-11)
            "CONFIG_LWIP_TCP_MSS": "1200"}}},
    "psram": {"mode": "octal", "speed": "80MHz"},
    # DEBUG also prints the boot summary incl. the I2C scan ("Found device at address 0x.."); the chatty tags
    # (every sensor value, every IMU sample, LVGL) stay at INFO
    "logger": {"hardware_uart": "USB_SERIAL_JTAG", "level": "DEBUG",
               "logs": {t: "INFO" for t in ("sensor", "motion", "qmi8658", "lvgl", "as7341", "sht4x", "mars_audio",
                                            "template.sensor", "light", "script", "interval")}},
    "external_components": [{"source": {"type": "local", "path": "components"}}],
    "i2c": [{"id": "i2c_bus", "sda": "GPIO8", "scl": "GPIO7", "scan": True, "frequency": "400kHz"},
            # bus B: only the SCD40 (max 100 kHz), header pin 21 = GPIO47 SDA-B, pin 23 = GPIO48 SCL-B
            {"id": "i2c_b", "sda": "GPIO47", "scl": "GPIO48", "scan": True, "frequency": "100kHz"}],
    # audio: ES8311 codec (mic + speaker) on one I2S bus; mars_audio = analyser, recorder, playback, CSV
    "i2s_audio": [{"id": "i2s_bus", "i2s_lrclk_pin": "GPIO15", "i2s_bclk_pin": "GPIO13", "i2s_mclk_pin": "GPIO12"}],
    "audio_dac": [{"platform": "es8311", "id": "codec", "i2c_id": "i2c_bus", "use_microphone": False,  # False = ANALOG mic (True = PDM digital mic)
                   
                   "mic_gain": "42DB", "sample_rate": 48000, "bits_per_sample": "16bit"}],
    "microphone": [{"platform": "i2s_audio", "id": "mic", "i2s_audio_id": "i2s_bus", "adc_type": "external",
                    "i2s_din_pin": "GPIO14", "sample_rate": 48000, "bits_per_sample": "16bit", "channel": "stereo"}],
    "speaker": [{"platform": "i2s_audio", "id": "spk", "i2s_audio_id": "i2s_bus", "dac_type": "external",
                 "i2s_dout_pin": "GPIO16", "sample_rate": 48000, "bits_per_sample": "16bit", "channel": "stereo",
                 "audio_dac": "codec"}],
    "mars_audio": {"media_player": "radio", "id": "mars", "microphone": "mic", "speaker": "spk",
                   "pa_pin": {"pca9554": "exio", "number": 7},   # EXIO7 = PA_CTRL (schematic Rev2.0)
                   # Europe/Amsterdam for the C library: date/time in file names and on the card in local time
                   "timezone": "CET-1CEST,M3.5.0,M10.5.0/3"},
    "pca9554": [{"id": "exio", "address": 0x20, "i2c_id": "i2c_bus"}],
    # clock: the PCF85063 RTC keeps the time without Wi-Fi; Home Assistant sets it (and the RTC) when connected
    "time": [{"platform": "pcf85063", "id": "rtc", "i2c_id": "i2c_bus"},
             {"platform": "homeassistant", "id": "ha_tijd", "timezone": "Europe/Amsterdam",
              "on_time_sync": [{"pcf85063.write_time": {"id": "rtc"}}]}],
    # ---- network: Wi-Fi (+ emergency hotspot to pick a network), Home Assistant API, OTA, SD file page ----
    # reboot_timeout 0: a handheld must never restart just because there is no Wi-Fi or no HA
    # two known networks: home (priority 10, always preferred) and the phone hotspot for on the road (priority 5);
    # mars_wifi.h switches back from the hotspot to home when home comes in reach
    "wifi": {"networks": [{"ssid": Secret("wifi_ssid"), "password": Secret("wifi_password"), "priority": 10},
                          {"ssid": Secret("hotspot_ssid"), "password": Secret("hotspot_password"), "priority": 5}],
             "reboot_timeout": "0s",
             "power_save_mode": "light",
             "ap": {"ssid": "MARS14-INSTELLEN", "password": Secret("ap_password"), "ap_timeout": "2min"}},
    "captive_portal": {},
    "media_player": [{"platform": "speaker", "id": "radio", "name": "M.A.R.S. 14 radio", "internal": True,
                      "announcement_pipeline": {"speaker": "spk", "format": "MP3", "sample_rate": 48000,
                                                "num_channels": 2},
                      "buffer_size": 500000, "task_stack_in_psram": True}],
    "api": {"encryption": {"key": Secret("api_encryption_key")}, "reboot_timeout": "0s"},
    "ota": [{"platform": "esphome", "password": Secret("ota_password")}],
    "mars_files": {"mars": "mars"},   # http://<ip>/sd : files on the micro-SD (download / delete)
    "mars_gast": {"id": "gast"},      # guest mode: start a program from /APPS on the micro-SD (SOFTWARE page)
    # MLX90640 thermal camera (Waveshare module, via the free Qwiic port of the SHT45); own component
    "mlx90640": {"id": "mlx", "i2c_id": "i2c_bus", "address": 0x33, "refresh_rate": "4Hz", "emissivity": 0.95,
                 "min_temperature": {"name": "Warmtebeeld min", "id": "wb_min_s"},
                 "max_temperature": {"name": "Warmtebeeld max", "id": "wb_max_s"},
                 "center_temperature": {"name": "Warmtebeeld midden", "id": "wb_mid_s"},
                 "ambient_temperature": {"name": "Warmtebeeld sensor", "id": "wb_ta_s"}},
    # VL53L1X laser distance (0x29) and QMC5883P compass (0x2C): own components
    "vl53l1x": {"id": "laser", "i2c_id": "i2c_bus", "address": 0x29, "distance_mode": "long", "timing_budget": 50,
                "inter_measurement": 60,
                # geijkt 28-11 in de behuizing, vanaf de VOORKANT (BUNDEL SMAL): 500 mm las 462,3, 1000 mm las 944,2
                "scale": 1.0375, "offset": 20.4,
                "distance": {"name": "Laserafstand", "id": "la_s"}},
    # standing on the partition (enclosure v1.1); fitted 28-11 from turning data against the IMU:
    # chip +Y = top edge of the screen, chip -X = out of the screen, chip +Z = laser end
    "qmc5883p": {"id": "kompas", "i2c_id": "i2c_bus", "address": 0x2C, "range": "8G", "declination": 2.7,
                 "forward": "+Y", "up": "-X",
                 "heading": {"name": "Kompas koers", "id": "ko_s"},
                 "field_strength": {"name": "Magnetisch veld", "id": "ko_veld_s"}},
    "motion": [{"platform": "qmi8658", "id": "imu", "i2c_id": "i2c_bus", "update_interval": "20ms",   # 50 Hz for 4.8
                "accelerometer_range": "2G"}],
    # Home Assistant values for menu 1 (internal: not sent back to HA)
    "binary_sensor": [{"platform": "homeassistant", "id": k, "entity_id": v, "internal": True}
                      for k, v in HA_BINAIR.items()],
    "text_sensor": [{"platform": "homeassistant", "id": k, "entity_id": v, "internal": True}
                    for k, v in HA_TEKST.items()] + [
                   {"platform": "template", "name": "Voeding", "id": "voeding_s", "icon": "mdi:power-plug-battery",
                    "update_interval": "30s", "lambda": Lambda(
                        AXP_C + "static const char *waarom[4] = {\"\", \"TE KOUD\", \"TE WARM\", \"LAADCHIP HEET\"};\n"
                        "if (usb && id(laad_pauze)) return std::string(\"USB · LADEN GEPAUZEERD (\") + "
                        "waarom[id(laad_pauze) & 3] + \")\";\n"
                        "return std::string(laadt ? \"USB · LAADT\" : usb ? \"USB\" : bat ? \"ACCU\" : \"?\");")}],
    "sensor": [{"platform": "homeassistant", "id": k, "entity_id": v, "internal": True} for k, v in HA_SENSOR.items()] + [
               {"platform": "template", "name": "Accu", "id": "accu_s", "unit_of_measurement": "%",
                "device_class": "battery", "state_class": "measurement", "accuracy_decimals": 0,
                "update_interval": "30s", "lambda": Lambda(AXP_C + "return pct >= 0 ? (float) pct : NAN;")},
               # battery voltage (17-12): the AXP2101 fuel gauge jumps with charging / load (30 % up in 24 min, 24 %
               # down in 22 min), so the voltage is measured directly (ADC 0x34/0x35, mV) for a real run-time test
               {"platform": "template", "name": "Accuspanning", "id": "axp_vbat", "unit_of_measurement": "V",
                "device_class": "voltage", "state_class": "measurement", "accuracy_decimals": 3,
                "entity_category": "diagnostic", "update_interval": "15s", "lambda": Lambda(
                    "auto *bus = id(i2c_bus);\n"
                    "static bool aan = false;\n"
                    "if (!aan) {   // ADC channel enable (0x30) bit 0 = battery voltage; keep the other channels\n"
                    "  uint8_t r = 0x30, v = 0;\n"
                    "  if (bus->write_readv(0x34, &r, 1, &v, 1) != i2c::ERROR_OK) return NAN;\n"
                    "  uint8_t w[2] = {0x30, (uint8_t) (v | 0x01)};\n"
                    "  bus->write(0x34, w, 2);\n"
                    "  aan = true;\n"
                    "}\n"
                    "uint8_t r = 0x34, d[2] = {0, 0};\n"
                    "if (bus->write_readv(0x34, &r, 1, d, 2) != i2c::ERROR_OK) return NAN;\n"
                    "uint16_t mv = ((d[0] & 0x3F) << 8) | d[1];\n"
                    "return mv > 2000 && mv < 5000 ? mv / 1000.0f : NAN;")},
               # diagnostics for the temperature correction (04-12): the charger heats the case depending on the
               # charge current, so a fixed USB offset was +1 °C one day and -1 °C another. Logged in HA to fit a
               # correction on the charger chip temperature (AXP2101 die temperature, ADC 0x3C/0x3D).
               {"platform": "template", "name": "Laadchip temperatuur", "id": "axp_tdie", "unit_of_measurement": "°C",
                "device_class": "temperature", "state_class": "measurement", "accuracy_decimals": 1,
                "entity_category": "diagnostic", "update_interval": "30s", "lambda": Lambda(
                    "auto *bus = id(i2c_bus);\n"
                    "static bool aan = false;\n"
                    "if (!aan) {   // ADC channel enable (0x30) bit 4 = die temperature; keep the other channels\n"
                    "  uint8_t r = 0x30, v = 0;\n"
                    "  if (bus->write_readv(0x34, &r, 1, &v, 1) != i2c::ERROR_OK) return NAN;\n"
                    "  uint8_t w[2] = {0x30, (uint8_t) (v | 0x10)};\n"
                    "  bus->write(0x34, w, 2);\n"
                    "  aan = true;\n"
                    "  return NAN;   // first conversion not ready yet\n"
                    "}\n"
                    "uint8_t r = 0x3C, d[2] = {0, 0};\n"
                    "if (bus->write_readv(0x34, &r, 1, d, 2) != i2c::ERROR_OK) return NAN;\n"
                    "uint16_t raw = ((d[0] & 0x3F) << 8) | d[1];\n"
                    "return 22.0f + (7274.0f - raw) / 20.0f;   // AXP2101 datasheet conversion")},
               {"platform": "template", "name": "SHT45 ruw", "id": "sht_ruw", "unit_of_measurement": "°C",
                "device_class": "temperature", "state_class": "measurement", "accuracy_decimals": 2,
                "entity_category": "diagnostic", "update_interval": "30s",
                "lambda": Lambda("return id(sht_t).get_raw_state();   // before the self-heating correction")},
               {"platform": "motion", "type": "acceleration_x", "id": "imu_ax", "motion_id": "imu"},
               {"platform": "motion", "type": "acceleration_y", "id": "imu_ay", "motion_id": "imu"},
               {"platform": "motion", "type": "acceleration_z", "id": "imu_az", "motion_id": "imu"},
               # AS7341 spectral sensor (Adafruit, STEMMA QT on header pins 26/28/30/32 = bus A)
               # update_interval never: one reading blocks ~365 ms, so it only measures when needed (see interval)
               {"platform": "as7341", "id": "as_sensor", "i2c_id": "i2c_bus", "address": 0x39,
                "update_interval": "never", "gain": AS_GAIN,
                "atime": AS_ATIME, "astep": AS_ASTEP,
                **{f"f{i}": {"name": f"AS7341 F{i}", "id": f"as_f{i}"} for i in range(1, 9)},
                "clear": {"name": "AS7341 helder", "id": "as_clear"}, "nir": {"name": "AS7341 NIR", "id": "as_nir"}},
               # SHT45 temperature / humidity (Adafruit, daisy-chained via the second STEMMA QT port of the AS7341)
               # DPS310 air pressure (Adafruit 4494, STEMMA QT, address 0x77). Replaced the fake "BMP390" board
               # (a BMP388 that read ~787 hPa and drifted 2,3 hPa/K) on 24-11-2026. Ids stay bmp_p / bmp_t.
               {"platform": "dps310", "id": "bmp_comp", "i2c_id": "i2c_bus", "address": 0x77, "update_interval": "1s",
                "pressure": {"name": "Luchtdruk", "id": "bmp_p", "accuracy_decimals": 2},
                "temperature": {"name": "DPS310 temperatuur", "id": "bmp_t", "internal": True}},
               # SCD40 CO2 (photo-acoustic NDIR, a new value every 5 s), compensated with the DPS310 air pressure
               {"platform": "scd4x", "id": "scd_comp", "i2c_id": "i2c_b", "update_interval": "5s",
                "ambient_pressure_compensation_source": "bmp_p",
                "co2": {"name": "CO2", "id": "scd_co2"},
                "temperature": {"name": "SCD40 temperatuur", "id": "scd_t", "internal": True},
                "humidity": {"name": "SCD40 luchtvochtigheid", "id": "scd_rv", "internal": True}},
               {"platform": "sht4x", "id": "sht_comp", "i2c_id": "i2c_bus", "address": 0x44, "update_interval": "2s",
                # self-heating in the case (screen + ESP): measured 28/29-11 against the room sensors in HA,
                # +3.0..3.5 °C once warm. Checked 01-12 against LUMI + iSense (28-11..01-12): on the battery
                # +0.2 °C after 1 h, but on USB / charging 0.8..1 °C warmer, and too low in the first minutes
                # -> warm-up time constant 15 min (was 10) and an extra 0.9 °C on USB that follows the plug in ~5 min.
                # 03-12: after a restart (back from MODI, OTA, crash) the case is already warm, but millis() starts at
                # 0: it read 3-4 °C too high for a quarter of an hour (26.9 °C at 18:41) -> only ramp up after a real
                # power-on, otherwise the full correction (and the USB part from the current plug state) at once
                "temperature": {"name": "SHT45 temperatuur", "id": "sht_t", "accuracy_decimals": 2,
                                "filters": [{"lambda": Lambda(
                                    "static const bool warm = esp_reset_reason() != ESP_RST_POWERON &&\n"
                                    "                         esp_reset_reason() != ESP_RST_UNKNOWN;\n"
                                    "static float extra = 0;   // °C extra for the power supply, follows its target smoothly\n"
                                    "static bool usb_bekend = !warm;   // warm start: take the plug state once it is read\n"
                                    "static uint32_t vorig = 0;\n"
                                    "uint32_t nu = millis();\n"
                                    "float dt = vorig ? (nu - vorig) / 1000.0f : 0;\n"
                                    "vorig = nu;\n"
                                    "// 08-12: charging at full current (below ~80 %) warms the case 0.9 °C. 12-12 (3.9 h of data):\n"
                                    "// charging near full +0.18 °C, but on USB with a full battery a steady +0.44 °C (the USB\n"
                                    "// supply itself) -> 0.4 °C on USB without hard charging. Smoothed ~10 min.\n"
                                    "float doel = id(op_laadt_hard) ? 0.9f : id(op_usb) ? 0.4f : 0.0f;\n"
                                    "if (!usb_bekend && nu > 6000) { extra = doel; usb_bekend = true; }\n"
                                    "else extra += (doel - extra) * (1.0f - expf(-dt / 600.0f));\n"
                                    "// 08-12: 'restart = already warm' was wrong right after switching on (OTA 5 min after\n"
                                    "// power-on: 3.3 °C off a cold case). The warm-up now counts from the real power-on, kept\n"
                                    "// as clock time in flash (aan_sinds): also right after OTA, MODI or a crash.\n"
                                    "static int32_t start_s = -1;\n"
                                    "time_t klok = ::time(nullptr);\n"
                                    "if (start_s < 0 && klok > 1735689600) {   // clock set (RTC or HA)\n"
                                    "  int32_t nu_s = (int32_t) klok;\n"
                                    "  if (!warm) { start_s = nu_s - (int32_t) (nu / 1000); id(aan_sinds) = start_s; }\n"
                                    "  else if (id(aan_sinds) > 0 && id(aan_sinds) <= nu_s) start_s = id(aan_sinds);\n"
                                    "  else start_s = nu_s - 3600;   // power-on time unknown: assume warm\n"
                                    "}\n"
                                    "float aan_s = start_s >= 0 ? (float) ((int32_t) klok - start_s) : nu / 1000.0f;\n"
                                    "float eigen = 3.3f * (1.0f - expf(-std::max(0.0f, aan_s) / 900.0f));\n"
                                    "return x - eigen - extra;")}]},
                # same water vapour, at the corrected (cooler) air temperature -> higher RH; the dew point stays
                "humidity": {"name": "SHT45 luchtvochtigheid", "id": "sht_rv", "accuracy_decimals": 1,
                             "filters": [{"lambda": Lambda(
                                 "float tr = id(sht_t).get_raw_state(), tc = id(sht_t).state;\n"
                                 "if (isnan(tr) || isnan(tc)) return x;\n"
                                 "auto es = [](float t) { return 6.112f * expf(17.62f * t / (243.12f + t)); };\n"
                                 "return std::min(100.0f, x * es(tr) / es(tc));")}]}},
               {"platform": "template", "name": "Dauwpunt", "id": "sht_dp", "unit_of_measurement": "°C",
                "accuracy_decimals": 1, "update_interval": "2s", "lambda": Lambda(dauwpunt_lambda)},
               {"platform": "template", "name": "Licht (% volle schaal)", "id": "as_licht", "unit_of_measurement": "%",
                "accuracy_decimals": 1, "update_interval": "1s", "lambda": Lambda(
                    "float c = id(as_clear).state;\nif (isnan(c)) return NAN;\n"
                    f"return std::min(100.0f, c * 100.0f / {AS_FS}.0f);   // clear counts vs. (ATIME+1)*(ASTEP+1)")}],
    "output": [{"platform": "ledc", "pin": "GPIO6", "id": "backlight_pwm", "frequency": "2000Hz"}],
    "light": [{"platform": "monochromatic", "output": "backlight_pwm", "id": "backlight",
               "name": "Schermverlichting", "restore_mode": "ALWAYS_ON", "gamma_correct": 1}],
    "spi": {"id": "display_spi", "clk_pin": "GPIO5", "mosi_pin": "GPIO1", "miso_pin": "GPIO2"},
    "display": [{"platform": "mipi_spi", "id": "scherm", "model": "ST7796", "spi_id": "display_spi",
                 "dc_pin": "GPIO3",
                 "reset_pin": {"pca9554": "exio", "number": 1}, "spi_mode": "MODE1",
                 "color_order": "BGR", "invert_colors": True, "pixel_mode": "16bit", "data_rate": "40MHz",
                 "auto_clear_enabled": False, "update_interval": "never"}],
    "touchscreen": [{"platform": "ft63x6", "id": "touch", "i2c_id": "i2c_bus", "display": "scherm",
                     }],  # no transform: LVGL rotates the touch points itself (rotation: 90)
    "font": [{"file": {"type": "gfonts", "family": "Antonio", "weight": 700}, "id": f"f{s}", "size": s,
              "bpp": 4, "glyphsets": ["GF_Latin_Core"], "ignore_missing_glyphs": True,
              # in Antonio but not in GF_Latin_Core: plus-minus, micro, superscript 3, almost equal, minus, bullet
              "glyphs": "±µ²³≈−•–"}
             for s in (12, 15, 18, 24, 30, 44)],
    "globals": [
        {"id": "reg_duur", "type": "int", "initial_value": "60"},       # minutes
        {"id": "reg_int", "type": "int", "initial_value": "30"},
        {"id": "rec_slot", "type": "int", "initial_value": "1"},
        {"id": "reg_t0", "type": "uint32_t", "initial_value": "0"},
        {"id": "reg_next", "type": "int", "initial_value": "0"},
        {"id": "gm_max_v", "type": "float", "initial_value": "0"},
        {"id": "an_pauze", "type": "bool", "initial_value": "false"},
        {"id": "huidige", "type": "int", "initial_value": "0"},
        {"id": "so_van", "type": "int", "initial_value": "1"},          # MODI opened from: 1 hoofdmenu, 0 instellingen
        {"id": "wb_last", "type": "uint32_t", "initial_value": "0"},
        {"id": "wb_spiegel", "type": "bool", "initial_value": "false"},
        {"id": "wb_flip", "type": "bool", "initial_value": "true"},     # 4.4: in the case the camera is upside down
        {"id": "wb_melding", "type": "std::string", "initial_value": '""'},
        {"id": "wb_melding_t", "type": "uint32_t", "initial_value": "0"},
        {"id": "la_houd", "type": "bool", "initial_value": "false"},
        {"id": "la_modus", "type": "int", "initial_value": "0"},
        {"id": "la_smal", "type": "bool", "initial_value": "false"},
        {"id": "accu_pct", "type": "int", "initial_value": "-1"},      # battery % (on the battery: from the voltage)
        {"id": "accu_v", "type": "float", "initial_value": "NAN"},     # average battery voltage over 3 min
        {"id": "op_usb", "type": "bool", "initial_value": "false"},   # USB power present (AXP2101, every 5 s)
        {"id": "op_laadt_hard", "type": "bool", "initial_value": "false"},   # charging below 80 % (heats the case)
        # clock time (epoch s) of the last real power-on: the SHT45 warm-up counts from here, also after a restart
        {"id": "aan_sinds", "type": "int", "initial_value": "0", "restore_value": True},
        # battery protection: 0 charging allowed, 1 too cold, 2 too warm, 3 charger chip hot (accu_lambda)
        {"id": "laad_pauze", "type": "int", "initial_value": "0"},
        {"id": "laad_init", "type": "bool", "initial_value": "false"},
        {"id": "la_achter", "type": "bool", "initial_value": "false", "restore_value": True},   # 4.3: measure from the back    # 4.3: narrow beam (ROI 4x4)
        {"id": "al_volg", "type": "bool", "initial_value": "false", "restore_value": True},   # 2.6: alarm follows the limit
        {"id": "an_masker", "type": "bool", "initial_value": "false", "restore_value": True},   # 3.3: hearing masks
        {"id": "al_aan", "type": "bool", "initial_value": "false"},     # 2.6 BEWAKING armed
        {"id": "al_sensor", "type": "int", "initial_value": "3", "restore_value": True},   # index in PARAMS (CO2)
        {"id": "al_grens", "type": "float", "initial_value": "1200.0f", "restore_value": True},
        {"id": "al_boven", "type": "bool", "initial_value": "true", "restore_value": True},
        {"id": "al_toon", "type": "bool", "initial_value": "true", "restore_value": True},
        {"id": "al_licht", "type": "bool", "initial_value": "true", "restore_value": True},
        {"id": "al_ha", "type": "bool", "initial_value": "false", "restore_value": True},
        {"id": "al_alarm", "type": "bool", "initial_value": "false"},
        {"id": "al_bevestigd", "type": "bool", "initial_value": "false"},
        {"id": "al_naar", "type": "bool", "initial_value": "false"},
        {"id": "al_ha_due", "type": "bool", "initial_value": "false"},
        {"id": "al_waarde", "type": "float", "initial_value": "NAN"},
        {"id": "al_test_t", "type": "uint32_t", "initial_value": "0"},
        {"id": "rc_doel", "type": "int", "initial_value": "1", "restore_value": True},   # 1.4: 0 TV, 1 ITV
        {"id": "wfa_modus", "type": "int", "initial_value": "0", "restore_value": True},   # 4.15 view
        {"id": "wfa_piep", "type": "bool", "initial_value": "false"},
        {"id": "wfa_pauze", "type": "bool", "initial_value": "false"},        # 4.3: 0 afstand 1 oppervlak 2 inhoud 3 pythagoras
        {"id": "la_n", "type": "int", "initial_value": "0"},            # 4.3: number of captured measurements
        {"id": "la_v0", "type": "float", "initial_value": "0"},
        {"id": "la_v1", "type": "float", "initial_value": "0"},
        {"id": "la_v2", "type": "float", "initial_value": "0"},
        {"id": "la_last", "type": "uint32_t", "initial_value": "0"},
        {"id": "la_min", "type": "float", "initial_value": "1e9f"},
        {"id": "la_max", "type": "float", "initial_value": "0"},
        {"id": "la_precies", "type": "bool", "initial_value": "false"},
        {"id": "piep_aan", "type": "bool", "initial_value": "true", "restore_value": True},   # kept after a restart
        {"id": "vol_niv", "type": "int", "initial_value": "6", "restore_value": True},        # speaker volume 1..10
        {"id": "hk_abs", "type": "float", "initial_value": "0"},
        {"id": "hk_ref", "type": "float", "initial_value": "0"},
        {"id": "hk_rel", "type": "bool", "initial_value": "false"},
        {"id": "hk_vast", "type": "bool", "initial_value": "false"},
        {"id": "cd_last", "type": "uint32_t", "initial_value": "0"},
        {"id": "tr_piek", "type": "float", "initial_value": "0"},
        {"id": "ko_doel", "type": "float", "initial_value": "-1.0f"},          # 4.12 target bearing (-1 = none)
        {"id": "lin_eenheid", "type": "int", "initial_value": "0", "restore_value": True},   # 4.11: 0 cm, 1 inch
        {"id": "sw_loopt", "type": "bool", "initial_value": "false"},
        {"id": "sw_t0", "type": "uint32_t", "initial_value": "0"},
        {"id": "sw_acc", "type": "uint32_t", "initial_value": "0"},
        {"id": "sw_rondes", "type": "std::vector<uint32_t>"},
        {"id": "par_mask", "type": "uint32_t", "initial_value": f"{PAR_STANDAARD}u", "restore_value": True},   # 2.1
        {"id": "reg_mask", "type": "uint32_t", "initial_value": "0"},     # columns of the running registration
        {"id": "gr_buf", "type": "float *", "initial_value": "nullptr"},  # history: PAR_N x GR_LEN floats (PSRAM)
        {"id": "gr_pos", "type": "int", "initial_value": "0"},
        {"id": "gr_count", "type": "int", "initial_value": "0"},
        {"id": "gr_venster", "type": "int", "initial_value": "0", "restore_value": True},
        {"id": "gr_pauze", "type": "bool", "initial_value": "false"},
        {"id": "gr_minmax", "type": "bool", "initial_value": "false"},
        {"id": "gr_melding", "type": "std::string", "initial_value": '""'},
        {"id": "gr_melding_t", "type": "uint32_t", "initial_value": "0"},
        {"id": "bew_max", "type": "float", "initial_value": "0"},
        {"id": "to_hz", "type": "float", "initial_value": "1000.0f"},
        {"id": "to_vorm", "type": "int", "initial_value": "0"},
        {"id": "an_hold", "type": "bool", "initial_value": "false"},
        {"id": "an_lin", "type": "bool", "initial_value": "false"},
        {"id": "as_led", "type": "bool", "initial_value": "false"},
        {"id": "fl_hz", "type": "int", "initial_value": "-1"},             # -1 = not measured yet
        # lux factor: rough start value, calibrate against a lux app (IJK - / +); kept in flash
        {"id": "bd_melding", "type": "std::string", "initial_value": '""'},
        {"id": "reg_melding", "type": "std::string", "initial_value": '""'},
        {"id": "reg_melding_t", "type": "uint32_t", "initial_value": "0"},
        {"id": "reg_kort", "type": "bool", "initial_value": "false"},
        {"id": "helder", "type": "int", "initial_value": "100", "restore_value": True},     # screen brightness %
        {"id": "slaap_min", "type": "int", "initial_value": "0", "restore_value": True},    # auto sleep (0 = never)
        {"id": "zuinig", "type": "bool", "initial_value": "false", "restore_value": True},
        {"id": "reg_ha", "type": "bool", "initial_value": "false", "restore_value": True},  # LIVE NAAR HA
        {"id": "reg_ha_due", "type": "bool", "initial_value": "false"},
        {"id": "rec_max", "type": "int", "initial_value": "5", "restore_value": True},     # recorder minutes
        {"id": "wp_p", "type": "float", "initial_value": "0"},
        {"id": "wp_r", "type": "float", "initial_value": "0"},
        {"id": "wp_p0", "type": "float", "initial_value": "0"},
        {"id": "wp_r0", "type": "float", "initial_value": "0"},
        {"id": "wp_nul", "type": "bool", "initial_value": "false"},
        {"id": "wp_houd", "type": "bool", "initial_value": "false"},
        {"id": "wp_1d", "type": "bool", "initial_value": "false"},
        {"id": "gm_houd", "type": "bool", "initial_value": "false"},
        {"id": "gm_traag", "type": "bool", "initial_value": "false"},
        {"id": "st_a4", "type": "int", "initial_value": "440", "restore_value": True},
        {"id": "st_gitaar", "type": "bool", "initial_value": "false"},
        {"id": "gd_filter", "type": "int", "initial_value": "0"},
        {"id": "sr_kanaal", "type": "int", "initial_value": "-1"},
        {"id": "ho_p0", "type": "float", "initial_value": "0"},     # 4.9 reference pressure (NUL)
        {"id": "wf_melding", "type": "std::string", "initial_value": '""'},
        {"id": "wf_melding_t", "type": "uint32_t", "initial_value": "0"},
        {"id": "ho_ps", "type": "float", "initial_value": "0"},
        {"id": "bd_melding_t", "type": "uint32_t", "initial_value": "0"},
        {"id": "lux_k", "type": "float", "initial_value": "20.0f", "restore_value": True},
        {"id": "ko_melding", "type": "std::string", "initial_value": '""'},
        {"id": "ko_melding_t", "type": "uint32_t", "initial_value": "0"},
    ],
    "script": [
        # battery empty (average voltage, not on USB): main menu with the power-off window as a warning, 30 s later off
        # (unless the USB cable went in); the AXP2101 cut-off voltage stays as a backstop
        {"id": "accu_leeg", "mode": "single", "then": [
            {"lambda": Lambda(SCHERM_AAN)},
            {"lvgl.page.show": {"id": "p_hoofd", "animation": "NONE"}},
            {"lambda": Lambda(UIT_VENSTER + "lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN);\n"
                              "lv_label_set_text((lv_obj_t *) id(hm_uit_t), \"ACCU LEEG · UIT OVER 30 S\");")},
            {"delay": "30s"},
            {"if": {"condition": {"lambda": Lambda(AXP_C + f"return !usb && id(accu_v) < {ACCU_LEEG_V + 0.02:.2f}f;")},
                    "then": UIT_NU,
                    "else": [{"lambda": Lambda(UIT_VENSTER + "lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);\n"
                                               "lv_label_set_text((lv_obj_t *) id(hm_uit_t), "
                                               "\"M.A.R.S. 14 UITZETTEN?\");")}]}}]},
        {"id": "reg_update", "then": [{"lambda": Lambda(reg_update)}]},
        {"id": "par_toon", "then": [{"lambda": Lambda(par_toon)}]},
        {"id": "stap_reg_duur", "parameters": {"r": "int"}, "then": [{"lambda": Lambda(
            "static const int v[] = {" + ", ".join(map(str, DUREN)) + "};\n"
            f"int n = {len(DUREN)}, i = 0;\nwhile (i < n - 1 && v[i] < id(reg_duur)) i++;\n"
            "i = std::max(0, std::min(n - 1, i + r));\nid(reg_duur) = v[i];\nid(reg_update).execute();")}]},
        {"id": "stap_reg_int", "parameters": {"r": "int"}, "then": [{"lambda": Lambda(
            "static const int v[] = {" + ", ".join(map(str, INTERVALLEN)) + "};\n"
            f"int n = {len(INTERVALLEN)}, i = 0;\nwhile (i < n - 1 && v[i] < id(reg_int)) i++;\n"
            "i = std::max(0, std::min(n - 1, i + r));\nid(reg_int) = v[i];\nid(reg_update).execute();")}]},
    ],
    "lvgl": {
        "id": "lv",
        "displays": ["scherm"],
        "rotation": 90,
        "touchscreens": ["touch"],
        "buffer_size": "25%",
        "default_font": "f15",
        "bg_color": hexc(ZW),
        "theme": {
            "obj": {"border_width": 0, "pad_all": 0, "shadow_width": 0, "outline_width": 0},
            "button": {"border_width": 0, "pad_all": 0, "shadow_width": 0, "outline_width": 0},
            "label": {"pad_all": 0},
        },
        "pages": PAGES,
    },
    "interval": [
        {"interval": "10s", "then": [{"lambda": Lambda(klok_lambda)}]},
        {"interval": "5s", "then": [{"lambda": Lambda(accu_lambda)}]},   # battery on the main menu
        {"interval": "2s", "then": [{"lambda": Lambda(ha_meld_lambda)}]},   # notification dot + bar (menu 1)
        {"interval": "60s", "then": [{"lambda": Lambda(geheugen_lambda)}]},   # memory use in the log
        # automatic sleep after SLAAPTIJD minutes without touch (not while the tone generator plays)
        {"interval": "5s", "then": [{"lambda": Lambda(
            "if (id(slaap_min) <= 0 || id(p_slaap)->is_showing() || id(mars)->tone_running()) return;\n"
            "if (lv_display_get_inactive_time(nullptr) < (uint32_t) id(slaap_min) * 60000u) return;\n"
            "auto c = id(backlight).turn_off();\nc.perform();\n"
            f"id(lv)->show_page({[p['id'] for p in PAGES].index('p_slaap')}, LV_SCR_LOAD_ANIM_NONE, 0);")}]},
        # PWR button (via the AXP2101): 2x quickly = screen asleep, 1x while asleep = awake (holding ~6 s = off,
        # done by the chip itself)
        {"interval": "50ms", "then": [{"lambda": Lambda(PWR_KNOP)}]},
        {"interval": "500ms", "then": [{"if": {"condition": {"lvgl.page.is_showing": "p_stream"},
                                               "then": [{"lambda": Lambda(sr_lambda)}]}}]},
        {"interval": "2s", "then": [{"lambda": Lambda("mars_wifi::bewaak();")}]},   # open network: no power save, route OK
        {"interval": "1s", "then": [{"if": {"condition": {"lvgl.page.is_showing": "p_wifi"},
                                            "then": [{"lambda": Lambda(wf_lambda)}]}}]},
        {"interval": "250ms", "then": [{"if": {"condition": {"lvgl.page.is_showing": "p_soft"},
                                              "then": [{"lambda": Lambda(so_lambda)}]}}]},
        {"interval": "1s", "then": [{"if": {"condition": {"lvgl.page.is_showing": "p_inst"},
                                            "then": [{"lambda": Lambda(inst_info_lambda)}]}}]},
        # 2.6 BEWAKING: check in the background; on alarm show its page (screen on) and tell Home Assistant
        {"interval": "200ms", "then": [{"lambda": Lambda(al_lambda)},
            {"if": {"condition": {"lambda": Lambda("return id(al_naar);")},
                    "then": [{"lambda": Lambda(SCHERM_AAN + "id(al_naar) = false;")},
                             {"lvgl.page.show": {"id": "p_alarm", "animation": "NONE"}}]}},
            {"if": {"condition": {"lambda": Lambda("return id(al_ha_due);")},
                    "then": [{"homeassistant.event": {"event": "esphome.mars14_alarm", "data": {
                                 "sensor": Lambda("static const char *n[%d] = {%s};\nreturn std::string(n[id(al_sensor)]);"
                                                  % (len(PARAMS), ", ".join(f'"{p_[0]}"' for p_ in PARAMS))),
                                 "waarde": Lambda("char b[16]; snprintf(b, sizeof(b), \"%.2f\", id(al_waarde)); return std::string(b);"),
                                 "grens": Lambda("char b[16]; snprintf(b, sizeof(b), \"%.2f\", id(al_grens)); return std::string(b);"),
                                 "richting": Lambda("return std::string(id(al_boven) ? \"boven\" : \"onder\");")}}},
                             {"lambda": Lambda("id(al_ha_due) = false;")}]}}]},
        {"interval": "200ms", "then": [{"if": {"condition": {"lvgl.page.is_showing": "p_alarm"},
                                               "then": [{"lambda": Lambda(al_pagina_lambda)}]}}]},
        # LIVE NAAR HA: every registration line also as a Home Assistant event (esphome.mars14_meting)
        {"interval": "1s", "then": [{"if": {"condition": {"lambda": Lambda("return id(reg_ha_due);")},
            "then": [{"homeassistant.event": {"event": "esphome.mars14_meting", "data": {
                "bestand": Lambda("return id(mars)->log_name();"),
                "tijd_s": Lambda("return std::to_string((millis() - id(reg_t0)) / 1000);"),
                **{p[2].lower(): Lambda(f"if (!(id(reg_mask) & {1 << i}u) || isnan({p[5]})) return std::string(\"\");\n"
                                        f"char b[16]; snprintf(b, sizeof(b), \"%.{max(p[4], 1)}f\", {p[5]}); "
                                        "return std::string(b);")
                   for i, p in enumerate(PARAMS)}}}},
                     {"lambda": Lambda("id(reg_ha_due) = false;")}]}}]},
        {"interval": "1s", "then": [{"if": {"condition": {"lvgl.page.is_showing": "p_rc"},
                                            "then": [{"lambda": Lambda(rc_lambda)}]}}]},
        {"interval": "500ms", "then": [{"if": {"condition": {"lvgl.page.is_showing": "p_bed"},
                                               "then": [{"lambda": Lambda(bed_lambda)}]}}]},
        {"interval": "1s", "then": [{"if": {"condition": {"lvgl.page.is_showing": "p_data"},
                                            "then": [{"lambda": Lambda(data_lambda)}]}}]},
        {"interval": "1s", "then": [{"if": {"condition": {"lvgl.page.is_showing": "p_tech"},
                                            "then": [{"lambda": Lambda(tech_lambda)}]}}]},
        {"interval": "1s", "then": [{"if": {"condition": {"lvgl.page.is_showing": "p_graf"},
                                            "then": [{"lambda": Lambda(gr_lambda)}]}}]},
        {"interval": f"{GR_STAP}s", "then": [{"lambda": Lambda(gr_sample)}]},   # history for 2.4, always
        {"interval": "100ms", "then": [{"lambda": Lambda(bew_lambda)}]},         # movement for 2.1 BEWEGING
        {"interval": "90ms", "then": [{"if": {"condition": {"lvgl.page.is_showing": "p_anal"},
                                              "then": [{"lambda": Lambda(anal_lambda)}]}}]},
        {"interval": "120ms", "then": [{"if": {"condition": {"lvgl.page.is_showing": "p_rec"},
                                               "then": [{"lambda": Lambda(rec_golf)}]}}]},
        {"interval": "150ms", "then": [{"if": {"condition": {"lvgl.page.is_showing": "p_geluid"},
                                               "then": [{"lambda": Lambda(geluid_lambda)}]}}]},
        {"interval": "80ms", "then": [{"if": {"condition": {"lvgl.page.is_showing": "p_stem"},
                                               "then": [{"lambda": Lambda(stem_lambda)}]}}]},
        # AS7341 only on 4.13, or on ACTUEEL / while registering when LICHT is chosen (one reading blocks ~365 ms
        # and would stall the thermal camera and the UI); the graph history asks for it itself every 5 s
        {"interval": "1s", "then": [{"if": {"condition": {"or": [
            {"lvgl.page.is_showing": "p_licht"},
            {"and": [{"lvgl.page.is_showing": "p_act"},
                     {"lambda": Lambda(f"return id(par_mask) & {1 << PAR_LICHT}u;")}]},
            {"lambda": Lambda(f"return id(mars)->logging() && (id(reg_mask) & {1 << PAR_LICHT}u);")}]},
            "then": [{"component.update": "as_sensor"}]}}]},
        {"interval": "1s", "then": [{"lambda": Lambda(reg_lambda)}]},   # logging runs on every screen
        {"interval": "700ms", "then": [{"if": {"condition": {"lvgl.page.is_showing": "p_licht"},
                                               "then": [{"lambda": Lambda(licht_lambda)}]}}]},
        {"interval": "500ms", "then": [{"if": {"condition": {"lvgl.page.is_showing": "p_act"},
                                            "then": [{"lambda": Lambda(act_lambda)}]}}]},
        {"interval": "200ms", "then": [{"if": {"condition": {"lvgl.page.is_showing": "p_wb"},
                                               "then": [{"lambda": Lambda(wb_lambda)}]}}]},
        {"interval": "100ms", "then": [{"if": {"condition": {"lvgl.page.is_showing": "p_toon"},
                                               "then": [{"lambda": Lambda(to_lambda)}]}}]},
        {"interval": "500ms", "then": [{"if": {"condition": {"lvgl.page.is_showing": "p_hoogte"},
                                               "then": [{"lambda": Lambda(ho_lambda)}]}}]},
        {"interval": "100ms", "then": [{"if": {"condition": {"lvgl.page.is_showing": "p_hoek"},
                                               "then": [{"lambda": Lambda(hk_lambda)}]}}]},
        {"interval": "300ms", "then": [{"if": {"condition": {"lvgl.page.is_showing": "p_cond"},
                                               "then": [{"lambda": Lambda(cd_lambda)}]}}]},
        {"interval": "20ms", "then": [{"if": {"condition": {"lvgl.page.is_showing": "p_tril"},
                                              "then": [{"lambda": Lambda(tr_lambda)}]}}]},
        {"interval": "50ms", "then": [{"if": {"condition": {"lvgl.page.is_showing": "p_stop"},
                                              "then": [{"lambda": Lambda(sw_lambda)}]}}]},
        {"interval": "100ms", "then": [{"if": {"condition": {"lvgl.page.is_showing": "p_wfa"},
                                               "then": [{"lambda": Lambda(wfa_lambda)}]}}]},
        {"interval": "1s", "then": [{"if": {"condition": {"lvgl.page.is_showing": "p_co2"},
                                          "then": [{"lambda": Lambda(co2_lambda)}]}}]},
        {"interval": "100ms", "then": [{"if": {"condition": {"lvgl.page.is_showing": "p_laser"},
                                               "then": [{"lambda": Lambda(la_lambda)}]}}]},
        {"interval": "200ms", "then": [{"lambda": Lambda(
            "auto *k = id(kompas);\n"
            "k->set_gravity(id(imu_ax).state, -id(imu_ay).state, -id(imu_az).state);   // tilt compensation\n"
            "if (!k->calibrating()) return;\n"
            "// screen axes of the IMU (see 4.1): right = X, up = -Y, out of the screen = -Z\n"
            "ESP_LOGD(\"kompasdata\", \"M %.2f %.2f %.2f A %.3f %.3f %.3f\", k->x(), k->y(), k->z(),\n"
            "         id(imu_ax).state, -id(imu_ay).state, -id(imu_az).state);")}]},
        {"interval": "100ms", "then": [{"if": {"condition": {"lvgl.page.is_showing": "p_kompas"},
                                               "then": [{"lambda": Lambda(ko_lambda)}]}}]},
        {"interval": "100ms", "then": [{"if": {"condition": {"lvgl.page.is_showing": "p_wp"},
                                               "then": [{"lambda": Lambda(wp_lambda)}]}}]},
    ],
}

kop = ("# =====================================================================\n"
       "#  M.A.R.S. 14 - LCARS menu demo (GENERATED by tools/gen_demo.py - edit the generator, not this file)\n"
       "#  Clickable menus from docs/ui/mockups.html; animated show screens with sample data;\n"
       "#  the spirit level (4.1) uses the real QMI8658 motion sensor. No Wi-Fi needed.\n"
       "# =====================================================================\n")
OUT.write_text(kop + yaml.dump(config, Dumper=Dumper, sort_keys=False, allow_unicode=True, width=120),
               encoding="utf-8")
print(f"geschreven: {OUT} ({len(PAGES)} schermen)")

# ================================================================ menuboom (user manual), generated from PAGES
# The tree and the buttons are read from the real screens above, so the manual can never drift from the firmware.
# Only the short explanation per screen is written by hand (UITLEG). Status: ECHT = really measures / works,
# DEMO = sample values, MENU = only leads to other screens.
UITLEG = {
    "p_hoofd": ("MENU", "Startscherm. Vier hoofdgroepen plus rij 5 MODI: één tik start het programma MODI "
                        "(spellen, wachtpost, wachter, lab) van de micro-SD; de balk bovenaan toont een lopende registratie, rechtsboven "
                        "de gekozen parameters. Zijbalk: INSTELLINGEN, SLAAP (scherm uit; tik = terug waar je was; "
                        "meten en registreren gaan door; ook 2x snel op de AAN/UIT-knop drukken, 1x drukken = wakker), BEWAKING, UITZETTEN (vraagt om bevestiging en schakelt M.A.R.S. 14 dan echt "
                        "uit via de energiechip AXP2101; weer aan met de PWR-knop kort indrukken; met de hand: PWR ± 6 s "
                        "ingedrukt houden). Accubeveiliging: de accu laadt alleen als het in het kastje tussen 0 en "
                        "45 °C is en de laadchip onder 60 °C blijft (anders staat bij de accu LADEN UIT met de reden); "
                        "zakt de gemiddelde accuspanning een minuut lang onder 3,44 V, dan verschijnt ACCU LEEG en gaat "
                        "M.A.R.S. na 30 s uit, tenzij de USB-kabel erin gaat."),
    "p_wifi": ("ECHT", "Wifi: M.A.R.S. kent twee netwerken: thuis (gaat altijd voor) en de hotspot van de telefoon "
                       "(onderweg; HA is dan niet bereikbaar, streaming en internet werken wel). Bovenaan het netwerk waarop "
                       "hij nu zit (THUIS, HOTSPOT TELEFOON of OPEN); in de elleboog staat dan WIFI, TEL of OPEN met het signaal. "
                       "Op de hotspot kijkt hij elke 3 minuten of het thuisnetwerk er is en schakelt dan vanzelf terug "
                       "(een spelende radio stopt dan even). ZOEKEN toont de 6 sterkste netwerken met "
                       "signaal en BEKEND, OPEN of SLOT. Tik een BEKEND netwerk om ernaar over te schakelen. Tik een OPEN netwerk om er meteen mee te verbinden (wifi-energiebesparing gaat dan uit; bijvoorbeeld "
                       "onderweg); dat geldt tot de volgende herstart. Is dat netwerk 30 s weg, dan herstart M.A.R.S. vanzelf naar het thuisnetwerk. THUIS herstart naar het thuisnetwerk. INTERNET TEST controleert of het internet bereikbaar is: naam opzoeken (DNS), verbinding met 1.1.1.1 en met de Qmusic-server, met de tijd in ms. Een "
                       "beveiligd netwerk kies je via het hotspot MARS14-INSTELLEN (opent na 2 minuten zonder wifi)."),
    "p_soft": ("ECHT", "Software (gastmodus; via INSTELLINGEN > SOFTWARE): start een ander programma van de micro-SD en "
                       "kom daarna terug. Het gewone programma, MODI (MODI.BIN: SPELLEN, WACHTPOST, WACHTER en "
                       "LAB, onderling direct wisselen), start je met rij 5 in het HOOFDMENU; dit scherm toont dan de "
                       "voortgang. De tegels tonen de .BIN-bestanden in de map /APPS op de kaart; onbekende programma's "
                       "krijgen hun bestandsnaam, of titel/uitleg/kleur uit een NAAM.TXT ernaast. KLAAR = staat al in het "
                       "gastvak. Eén tik op een tegel start hem: staat hij nog niet in het gastvak, dan schrijft M.A.R.S. hem "
                       "eerst naar het andere programmavak van het flashgeheugen (balk; niet uitzetten), daarna herstart hij in "
                       "het gastprogramma. Met TERUG in het gastprogramma (of gewoon uit- en aanzetten of een reset) start "
                       "M.A.R.S. weer, met alle instellingen, in het hoofdmenu. Programma's zet je op de kaart via "
                       "http://<adres>/sd (UPLOADEN) of met de kaart in de pc; gebruik de .ota.bin uit de ESPHome-build en een "
                       "naam van hoogstens 8 tekens."),
    "p_inst": ("ECHT", "Instellingen, bewaard na herstart: HELDERHEID (10–100 %), SLAAPTIJD (scherm uit na 1–30 min "
                       "zonder aanraken, of NOOIT), VOLUME (1–4) en TIKGELUID (aan/uit). Onderaan wifi-adres, signaal "
                       "en hoe lang M.A.R.S. aan staat. Zijbalk: WIFI en SOFTWARE (gastmodus)."),
    "p_huis": ("ECHT", "Home Assistant via wifi. De balk bovenaan vat de meldingen samen (groen = alles nominaal, "
                       "oranje = updates of een back-upstoring, rood = rook/CO/water-alarm, grijs = geen verbinding); "
                       "tik erop voor TECHNIEK. Een rood puntje op knop 1 (hoofdmenu) en 1.3 = er is iets te melden."),
    "p_bed": ("ECHT", "Bediening via Home Assistant. Tegels: WOONKAMER, EXTRA, TUIN en HAL · NACHT (tik = aan / uit), "
                      "ALARM (alleen inschakelen; uitschakelen kan niet vanaf M.A.R.S.), ALLES UIT (de vier lampen), "
                      "TV + ITV (beide samen aan of uit; DEELS = één van de twee staat aan), ALLEEN TV, en "
                      "AFSTANDSBEDIENING (naar 1.4). Onderin het vermogen van de verlichting."),
    "p_rc": ("ECHT", "Afstandsbediening voor de TV en de KPN ITV-box (Android TV Remote in Home Assistant). Kies in de "
                     "zijbalk TV of ITV (bewaard); AAN / UIT schakelt het gekozen apparaat. Pijltjes + OK, VOL + / − en "
                     "STIL (altijd de TV), ZENDER + / −, PLAY / PAUZE, HOME, BACK, MENU en de cijfers 0–9 voor een "
                     "zendernummer."),
    "p_data": ("ECHT", "Waarden uit Home Assistant: woonkamer (+ doel), buiten (+ dauwpunt), kelder (+ RV), "
                       "vloeraanvoer (+ pomp), verbruik nu (+ verlichting), CV-aanvoer (+ modulatie), gas vandaag "
                       "(+ branderstarts) en dauwpunt kelder (+ ventilatierichting). "
                     "TEMPS en VERMOGEN (zijbalk) tonen alleen de temperaturen of alleen het energieverbruik, groter; nog eens tikken = alles."),
    "p_tech": ("ECHT", "Status uit Home Assistant, met kleur (groen goed, oranje let op, rood fout): aantal updates, "
                       "back-ups (storingen + laatste goede), bewaking van RPIH/RPIN/HA, veiligheid (rook, CO, water), "
                       "vakantieschema en het aantal open punten in Klussen en tests."),
    "p_param": ("ECHT", "Kies welke grootheden je wilt meten (tik = aan/uit). De eerste drie komen in de GRAFIEK, "
                        "alle gekozen in de REGISTRATIE. ALLES UIT wist de keuze, KLIMAAT-SET kiest temperatuur, RV, "
                        "dauwpunt, CO2 en luchtdruk. De keuze blijft bewaard; het hoofdmenu toont hem rechtsboven. "
                        "VERDER gaat naar de weergave."),
    "p_weerg": ("MENU", "Kies hoe je meet: live in grote getallen, als lopende grafiek of als registratie op de SD-kaart. "
                     "SENSOR-SCAN (zijbalk) gaat naar 2.1 PARAMETERS."),
    "p_act": ("ECHT", "Live in grote getallen: precies de grootheden gekozen in 2.1 PARAMETERS (1–3: volle breedte, "
                      "4–6: twee kolommen, 7–10: kleiner). Onderaan het klimaatoordeel (DROOG onder 30 % RV, VOCHTIG "
                      "boven 65 %). PARAMETERS (zijbalk) gaat direct naar de keuze."),
    "p_reg": ("ECHT", "Langdurig meten naar de micro-SD. Stel DUUR en INTERVAL in met - en +, tik START. "
                      "Elke meting wordt een regel in REG_<datum>_<tijd>.CSV met de kolommen van de keuze in 2.1 (vastgelegd "
                      "bij START); stopt vanzelf na de gekozen duur. De rode balk in het hoofdmenu toont een lopende "
                      "registratie. "
                     "ACCU toont USB of de geschatte accuduur; is de duur langer dan de accu en zit er geen USB in, dan weigert START met SLUIT M.A.R.S. 14 AAN OP EEN VASTE VOEDING (tijdens een registratie volgt een waarschuwing). NAAR HA (aan/uit): elke meting gaat dan ook naar Home Assistant (event esphome.mars14_meting, bijvoorbeeld voor een automatisering of het logboek). ZUINIG (aan/uit): de sensoren meten minder vaak (klimaat elke 10 s, camera 1x per seconde, laser 1x per seconde), zodat de accu langer meegaat."),
    "p_alarm": ("ECHT", "Bewaking (zijknop BEWAKING in het hoofdmenu; die toont ook UIT, AAN of ALARM): kies met SENSOR een grootheid (temperatuur, vocht, dauwpunt, CO2, luchtdruk, "
                        "afstand, warmtebeeld, geluid, beweging of licht), zet met − / + de grens en met RICHTING "
                        "of het alarm BOVEN of ONDER die grens afgaat. WAPENEN zet de bewaking aan; ze werkt op elk "
                        "scherm, ook als het scherm slaapt. Bij alarm springt M.A.R.S. naar dit scherm, knippert het "
                        "rood en klinkt een sirene (TOON) en / of knippert het witte LEDje van de lichtsensor (LICHT); "
                        "NAAR HA stuurt het event esphome.mars14_alarm naar Home Assistant (bijv. voor een "
                        "Signal-melding). STOP ALARM zet hem stil; pas als de waarde weer veilig is, kan hij opnieuw "
                        "afgaan. TEST 3 S laat toon en licht 3 seconden horen en zien. VAST / VOLGT: bij VAST blijft het alarm tot je STOP tikt, bij VOLGT loopt het alleen zolang de waarde over de grens is."),
    "p_graf": ("ECHT", "Lopende grafiek van de eerste drie gekozen grootheden (2.1), elk met een eigen schaal. "
                       "Elke 5 s wordt alles in het geheugen bewaard (het laatste uur, ook als dit scherm dicht is). "
                       "5 / 15 / 60 MIN kiest het venster, PAUZE stopt het bijhouden, MIN/MAX toont het bereik in de "
                       "pillen, EXPORT schrijft het venster als GRAF_<datum>_<tijd>.CSV naar de micro-SD."),
    "p_media": ("MENU", "Geluid: opnemen, toon maken, analyseren en (later) streaming. VOLUME (zijbalk) stapt "
                        "rond door 1 t/m 4 (−18 / −9 / 0 / +9 dB) voor afspelen én knoptikjes; blijft bewaard. "
                     "Zijbalk: VOLUME en de vrije ruimte op de micro-SD."),
    "p_rec": ("ECHT", "Geluidsrecorder met zes geheugenblokken M1 t/m M6. Kies een blok, tik de rode knop om op te "
                      "nemen of te stoppen, AFSPELEN via het luidsprekertje, WIS BLOK maakt het blok leeg, VOLUME (zijbalk) 1 t/m 4. "
                     "DUUR (zijbalk) zet de maximale opnameduur per blok op 1, 5 of 15 minuten."),
    "p_anal": ("ECHT", "Live geluidsspectrum (48 banden) met piekfrequentie en niveau. PAUZE zet het beeld stil, "
                       "OPSLAAN schrijft het spectrum naar SPEC_<datum>_<tijd>.CSV. PIEK VAST laat per band een wit streepje op de "
                       "hoogste waarde staan (zakt langzaam terug), LOG / LIN wisselt de schaal (dB of lineair). "
                       "NAAR TOON opent de toongenerator op de gemeten piekfrequentie. GEHOOR-MASKER tekent de gehoordrempel (wit: zachter hoor je niet) en de maskeerdrempel (oranje: een harde toon verbergt zachtere tonen ernaast); balkjes daaronder worden grijs = wel aanwezig, maar onhoorbaar (alleen in LOG)."),
    "p_meet": ("MENU", "M.A.R.S. als gereedschap. Knoppen zonder eigen scherm openen 'DIT SCHERM VOLGT'. "
                       "PIEP AAN / PIEP UIT zet het tikje van alle knoppen aan of uit (blijft bewaard na herstart; "
                       "tijdens een geluidsopname piept hij nooit). "
                     "KALIBRATIE gaat naar het kompas om het te kalibreren."),
    "p_wp": ("ECHT", "Waterpas. 2D (BEL): een ronde libel met ringen voor 1°, 2°, 5° en 10° (fijn in het midden, grof "
                     "aan de rand); de bel gaat naar de hoge kant en trekt een kort spoor. Rechts de totale helling, "
                     "mm/m en per as (X lengte, Y breedte) een mini-waterpas; onderaan WATERPAS (binnen 0,5°). "
                     "1D (BUIS): een buislibel met de waarde, mm/m en 1 : n, en daaronder een zijaanzicht waarin een "
                     "plank 10× overdreven meekantelt. NUL meet relatief vanaf de huidige stand, HOUD zet het stil."),
    "p_geluid": ("ECHT", "Geluidsmeter als wijzermeter van 30 tot 110 dB met zones (groen tot 70, oranje tot 85, "
                         "rood daarboven = bij langdurig luisteren schadelijk) en de woorden STIL, PRATEN, DRUK, HARD. "
                         "Het rode driehoekje is het maximum; onderin MAX en het gemiddelde van 10 s, en de laatste "
                         "minuut als grafiek met de 85 dB-lijn. MAX HOUD toont groot het maximum, SNEL / LANGZAAM "
                         "wisselt de reactiesnelheid, RESET MAX begint opnieuw. Nog niet gekalibreerd: schatting."),
    "p_stem": ("ECHT", "Stemapparaat met wijzermeter: de wijzer staat op hoeveel cent je naast de noot zit (groen "
                     "= binnen 5 cent, oranje = tot 20, rood = verder). In het midden de noot met octaaf, links en "
                     "rechts de buurnoten (te laag / te hoog). De stroboscoopband staat stil als je zuiver bent en "
                     "loopt naar rechts (te hoog) of links (te laag). Onderin de 12 noten, of bij GITAAR de 6 open "
                     "snaren, met de huidige oplichtend. A4 (zijbalk) wisselt de stemtoon 440 / 442 / 432 Hz."),
    "p_licht": ("ECHT", "Licht en spectrum van de AS7341: het spectrum als regenboogcurve van 400 tot 700 nm door de 8 "
                        "kleurkanalen, met de piekkleur; rechts apart het nabij-infrarood (NIR). Bovenaan ≈ LUX, ≈ KELVIN "
                        "(kleurtemperatuur) en een rondje in de kleur van het licht; onderaan de kelvinschaal van warm "
                        "naar koel met een pijltje, en licht-%, IR-% en flikker. LED zet het witte lampje aan (kleur "
                        "van voorwerpen), FLIKKER meet 100 / 120 Hz, IJK − / IJK + stellen de luxfactor bij (bewaard)."),
    "p_laser": ("ECHT", "Laserafstandmeter (VL53L1X, tot ±4 m). Bovenaan een zijaanzicht op schaal: M.A.R.S., de "
                        "pulserende laserstraal, de meetkegel (27°) en het doel met de grootte van de meetvlek. Groot de "
                        "afstand in m, mm en cm, rechts of het doel NADERT, VERWIJDERT of STIL staat (m/s) en of de "
                        "meting geldig is. MODUS wisselt: AFSTAND (grafiek van 10 s, MIN/MAX; MEET zet vast), "
                        "OPPERVLAK (lengte × breedte = m²), INHOUD (× hoogte = m³ of liter) en PYTHAGORAS (schuin "
                        "naar een punt en recht vooruit = de hoogte ertussen). MEET legt de volgende maat vast, WIS "
                        "begint opnieuw, PRECIES wisselt SNEL (50 ms) → PRECIES (200 ms: rustiger en verder) → GEMIDDELD (gemiddelde van de laatste 25 geldige metingen, met de spreiding; MEET legt dan het gemiddelde vast). BUNDEL wisselt BREED (27°) en SMAL (± 15°, accepteert ook een zwakker signaal): smal mikt preciezer en heeft minder last van lampen en randen. Tik op het zijaanzicht (pil VANAF) om het nulpunt te kiezen: VOOR = de voorkant met het lasergat (geijkt op 0,5 en 1 m), ACHTER = de achterkant van M.A.R.S. (+ 148 mm), om tegen een muur te zetten en een binnenmaat te meten; het streepje en de pil in het zijaanzicht tonen het nulpunt: rood = VOOR, geel = ACHTER (bewaard). Rechts staan SIGNAAL en OMGEVING (licht): een zwak signaal of veel omgevingslicht geeft geen geldige meting."),
    "p_co2": ("ECHT", "CO2-meter (SCD40, elke 5 s, gecorrigeerd met de luchtdruk van de DPS310). Een ringmeter van 400 "
                      "tot 2400 ppm: groen FRIS (< 800), geel MATIG, oranje SLECHT (vanaf 1200: ventileren) en rood "
                      "ZEER SLECHT (> 2000). Rechts het advies, hoe snel het stijgt of daalt (ppm per minuut, over "
                      "10 minuten) met de tijd tot 1200 of 800 ppm, en het laatste uur als grafiek. De sensor ijkt "
                      "zichzelf (rekent erop dat hij af en toe buitenlucht van ±420 ppm ziet)."),
    "p_wfa": ("ECHT", "Wifi-analyser met de radio van de ESP32-S3 (2,4 GHz, kanaal 1–13; 5 GHz ziet hij niet). Scant "
                      "alleen zolang dit scherm open is. WEERGAVE wisselt: KANALEN (elk netwerk als heuvel over zijn "
                      "kanalen, hoe hoger hoe sterker; onderin de drukte op kanaal 1, 6 en 11 en het advies), RADAR "
                      "(draaiende straal, sterke zenders dichter bij het midden, mesh-netwerken met meerdere zenders), "
                      "LIJST (de 9 sterkste met kanaal, signaal, beveiliging en wifi-standaard; tik er een) en ZOEKEN "
                      "(grote signaalmeter voor één zender, WARMER / KOUDER, afstandsschatting; scant dan alleen dat "
                      "kanaal, dus snel). GEIGER laat bij ZOEKEN tikken: sneller en hoger naarmate je dichterbij komt. "
                      "PAUZE zet de scan stil."),
    "p_kompas": ("ECHT", "Kompas (QMC5883P): draaiende kompasroos met graden (cijfers ×10), N O Z W en tussenstreken, "
                         "rode noordpijl; de oranje streep bovenaan is de richting waarin je wijst. Rechts koers in "
                         "graden, windrichting (16 streken) en veldsterkte (aarde in NL ±49 µT). DOEL VAST onthoudt "
                         "de huidige koers als doel: een blauwe markering op de roos en hoeveel graden LINKS of "
                         "RECHTS je moet draaien (OP KOERS binnen 3°); nog een tik wist het doel. Eerst KALIBREREN: "
                         "tik, draai langzaam in alle richtingen (achtjes) tot 100 %, tik opnieuw. Plat houden."),
    "p_stream": ("ECHT", "Internetradio via wifi: QMUSIC LIMBURG, L1 RADIO, QMUSIC, NPO RADIO 2, NPO 3FM en RADIO 538 "
                         "(MP3-streams). Tik een zender (tik een andere om te wisselen), STOP zet hem uit; de gekozen "
                         "zender licht op, onderaan de status. De radio speelt door op andere schermen; tikjes, "
                         "toongenerator en opnemen zijn stil zolang hij speelt. VOLUME in de zijbalk."),
    "p_toon": ("ECHT", "Toongenerator via het luidsprekertje: SINUS, BLOK, RUIS of SWEEP (100 Hz → 10 kHz in 10 s). "
                       "De frequentie stel je per cijfer in met de pijltjes erboven en eronder (20 Hz – 20 kHz), of "
                       "met de snelkeuzes 440 HZ en 1 KHZ; rechts de noot en hoeveel cent ernaast. Het venster "
                       "eronder toont de golfvorm (twee periodes met hun duur). START / STOP; VOL + / VOL − in de "
                       "zijbalk. Stopt vanzelf als je het scherm verlaat."),
    "p_hoogte": ("ECHT", "Hoogtemeter met de DPS310. Links een hoogteband zoals in een vliegtuig: het hoogteverschil "
                         "t.o.v. NUL (tik NUL op de begane grond), nauwkeurig tot ±0,1 m. In het midden een huis in "
                         "doorsnede (verdiepingen van 2,7 m) met een poppetje op jouw hoogte en de verdieping. Rechts de "
                         "luchtdruk, een schatting van de hoogte boven zee (t.o.v. 1013 hPa) en de luchtdruk van het "
                         "laatste uur als grafiek met trendpijl: STIJGT (beter weer), STABIEL of DAALT (slechter weer)."),
    "p_hoek": ("ECHT", "Hoekmeter (gradenboog) met de bewegingssensor. Plat neergelegd: de helling in de lengte; "
                       "rechtop op de onderrand: de hoek van die rand. De balk kantelt mee, de gekleurde sector toont "
                       "de hoek, de bolletjes op 0°, 45° en 90° worden groen als je er precies op zit (waterpas, "
                       "verstek, haaks). Onder de hoek de HELLING in % en de VERHOUDING 1 : n (afschot, bijv. 1 : 100 "
                       "voor een afvoer). NUL meet vanaf de huidige stand, ABSOLUUT weer t.o.v. waterpas, "
                       "VASTHOUDEN zet de waarde stil."),
    "p_cond": ("ECHT", "Condensatiecheck: het warmtebeeld vergeleken met het dauwpunt van de lucht (SHT45). Blauw = "
                       "kouder dan het dauwpunt (daar slaat vocht neer), geel/oranje = minder dan 3 °C erboven, grijs "
                       "= veilig. Rechts dauwpunt, luchtwaarden en de koudste plek; onderaan het oordeel."),
    "p_tril": ("ECHT", "Trillingsmeter in drie richtingen: per as (X, Y, Z) een lopende lijn van de laatste 5 s "
                       "(afwijking van de zwaartekracht, schaal past zich aan), met RMS en een schatting van de "
                       "frequentie. Rechts een 3D-doos: hoe groter in een richting, hoe sterker de trilling daar "
                       "(logaritmisch); daaronder totaal, oordeel (STIL, LICHT, MERKBAAR, STERK), de sterkste "
                       "richting en de piek. WIS PIEK zet de piek op nul. 50 metingen/s: tot ongeveer 25 Hz."),
    "p_stop": ("ECHT", "Stopwatch als analoge klok: de secondewijzer loopt vloeiend rond, het kleine wijzertje telt "
                       "minuten (tot 30). Rechts de tijd tot op 1/100 s en de rondetijden (nieuwste bovenaan, tot 6) "
                       "met balkjes: de snelste groen, de traagste rood. START/STOP (en DOORGAAN), RONDE bewaart een "
                       "tussentijd, RESET wist alles als hij stilstaat. Loopt door als je het scherm verlaat."),
    "p_lin": ("ECHT", "Liniaal op ware grootte langs de onder- en rechterrand, in CM (streep per mm) of INCH "
                      "(streep per 1/16\"); de knop wisselt (bewaard). Met de schuifmaat: leg een voorwerp op het "
                      "scherm en sleep de twee bekken (oranje en paars) naar de randen; bovenaan de afstand groot, "
                      "met de omrekening naar de andere eenheid. Meet vanaf de rand van het beeld, niet van de behuizing."),
    "p_wb": ("ECHT", "Warmtebeeld van de MLX90640 (32 × 24 punten, vloeiend vergroot). Kruisje = MIDDEN-waarde; "
                     "rechts de kleurenschaal met hoogste en laagste temperatuur. SPIEGEL en OMDRAAIEN zetten het "
                     "beeld de goede kant op; OPSLAAN bewaart IR_<datum>_<tijd>.BMP (plaatje) en .CSV (alle temperaturen)."),
}
STATUS_TEKEN = {"ECHT": "•", "DEMO": "○", "MENU": "▸"}

# Which sensor feeds which screen. Hand-maintained (update when a sensor is connected or a screen is built).
# (sensor, I2C address or place, status, what it measures, screens now, screens later)
# status: AAN = connected and in the firmware, BINNEN = in the house, not connected yet, ONDERWEG = ordered
SENSOREN = [
    ("SHT45", "0x44", "AAN", "temperatuur · luchtvochtigheid · dauwpunt", ["2.5", "4.5", "2.4", "2.3"], []),
    ("AS7341", "0x39", "AAN", "licht · kleurspectrum · infrarood", ["4.13", "2.5", "2.4", "2.3"], []),
    ("MLX90640", "0x33", "AAN", "warmtestraling (32 × 24)", ["4.4", "4.5", "2.5", "2.4", "2.3"], []),
    ("QMI8658", "op bord", "AAN", "versnelling · draaiing", ["4.1", "4.2", "4.8", "2.4", "2.3"], ["4.12"]),
    ("MICROFOON", "op bord", "AAN", "geluid (via ES8311)", ["3.1", "3.3", "4.6", "4.7", "2.5", "2.4", "2.3"], []),
    ("LUIDSPREKER", "op bord", "AAN", "geluid afspelen (uitgang)", ["3.1", "3.2", "3.4"], []),
    ("TOUCH", "op bord", "AAN", "aanraking (FT6336)", ["alle"], []),
    ("VL53L1X", "0x29", "AAN", "afstand (laser, tot ±4 m)", ["4.3", "2.5", "2.4", "2.3"], []),
    ("QMC5883P", "0x2C", "AAN", "magnetisch veld (kompas)", ["4.12"], []),
    ("SCD40", "bus B", "AAN", "CO₂ (met ventilatieadvies)", ["4.14", "2.5", "2.4", "2.3"], []),
    ("DPS310", "0x77", "AAN", "luchtdruk · hoogte", ["4.9", "2.5", "2.4", "2.3"], []),
]
SENSOR_TEKEN = {"AAN": "•", "BINNEN": "◐", "ONDERWEG": "○"}
SENSOR_UITLEG = {"AAN": "aangesloten", "BINNEN": "ligt klaar", "ONDERWEG": "onderweg"}


def _knoppen(widgets):
    """all buttons on a page, in screen order: (text, list of on_click actions)"""
    uit = []
    for wd in widgets:
        for soort, d in wd.items():
            if not isinstance(d, dict):
                continue
            if soort == "button":
                teksten = [k["label"]["text"] for k in d.get("widgets", []) if "label" in k and k["label"]["text"]]
                acties = [a for a in (d.get("on_click") or d.get("on_press") or []) if a is not PIEP]   # the key click is no function
                uit.append((" ".join(t.replace("\n", "") for t in teksten).strip(), acties))
            uit += _knoppen(d.get("widgets", []))
    return uit


def _doelen(acties):
    """page targets and placeholder names in a list of actions (also inside if/then)"""
    doelen, naam = [], None
    for a in acties or []:
        if "lvgl.page.show" in a:
            doelen.append(a["lvgl.page.show"]["id"])
        if "lvgl.label.update" in a and a["lvgl.label.update"].get("id") == "dev_naam":
            naam = a["lvgl.label.update"]["text"]
        if "if" in a:
            d, _ = _doelen(a["if"].get("then"))
            doelen += d
    return doelen, naam


TITEL = {}
for _p in PAGES:
    for _wd in _p["widgets"]:
        _l = _wd.get("label", {})
        if str(_l.get("id", "")).startswith("tt_"):
            TITEL[_p["id"]] = _l["text"]
TITEL["p_graf"] = "2.4 · GRAFIEK"   # its on-screen title is sample data ("REG 02:13 / 24:00")
PAGINA = {p["id"]: p for p in PAGES}


def _kinderen(pid):
    """child entries of a page: ('page', target) or ('volgt', name); plus the function buttons"""
    kind, functies, gezien, nummer = [], [], set(), None
    for tekst, acties in _knoppen(PAGINA[pid]["widgets"]):
        if tekst == "TERUG":
            continue
        doelen, naam = _doelen(acties)
        if not doelen:
            if acties and tekst:
                functies.append(tekst)
            continue
        doel = doelen[0]
        if doel == "p_slaap":   # SLAAP is a function (screen off), not a screen of the menu
            if tekst:
                functies.append(tekst)
            continue
        if doel == "p_dev":
            if naam is None and re.fullmatch(r"\d+(\.\d+)?", tekst):
                nummer = tekst            # number pill; the wide button next to it carries the name
                continue
            naam = naam or (f"{nummer} · {tekst.split(' ')[0]}" if nummer else tekst)
            nummer = None
            if ("volgt", naam) not in gezien:
                gezien.add(("volgt", naam))
                kind.append(("volgt", naam))
        elif doel not in gezien:
            gezien.add(doel)
            kind.append(("page", doel))
    return kind, functies


def _boom(pid, prefix, bezocht, regels):
    kind, _ = _kinderen(pid)
    kind = [k for k in kind if not (k[0] == "page" and k[1] in bezocht and k[1] != pid)] + \
           [k for k in kind if k[0] == "page" and k[1] in bezocht and k[1] != pid]
    for i, (soort, doel) in enumerate(kind):
        laatste = i == len(kind) - 1
        tak = "└─ " if laatste else "├─ "
        verder = "   " if laatste else "│  "
        if soort == "volgt":
            regels.append(f"{prefix}{tak}{doel}  … volgt")
        elif doel in bezocht:
            regels.append(f"{prefix}{tak}→ {TITEL.get(doel, doel)}")
        else:
            bezocht.add(doel)
            st = UITLEG.get(doel, ("?", ""))[0]
            regels.append(f"{prefix}{tak}{TITEL.get(doel, doel)}  {STATUS_TEKEN.get(st, '?')}")
            _boom(doel, prefix + verder, bezocht, regels)


regels = [f"{TITEL['p_hoofd']}"]
volgorde = ["p_hoofd"]
_bezocht = {"p_hoofd"}
_boom("p_hoofd", "", _bezocht, regels)


def _sorteer(pid):
    t = TITEL.get(pid, pid).split(" · ")[0]
    return [int(x) if x.isdigit() else 0 for x in t.split(".")] if t[0].isdigit() else [0]


md = ["# M.A.R.S. 14 – menuboom (handleiding)", "",
      "*Wordt automatisch gemaakt door [`tools/gen_demo.py`](../../tools/gen_demo.py) uit de demo-firmware: "
      "niet met de hand bewerken. Het ontwerp met alle plannen staat in [`menustructuur.md`](menustructuur.md).*", "",
      "**Om te printen:** dezelfde boom als één A4-plaat: [`menuboom.pdf`](menuboom.pdf) "
      "(bron [`menuboom.html`](menuboom.html), voorbeeld [`../images/menuboom.png`](../images/menuboom.png)).", "",
      "Legenda: **•** werkt echt (eigen sensor of functie) · **○** demo (voorbeeldwaarden) · **▸** menu · "
      "**… volgt** = opent nu 'DIT SCHERM VOLGT' · **→** = verwijst naar een scherm dat elders in de boom staat.", "",
      "**TERUG** (linksonder, rood) gaat altijd precies één stap terug.", "",
      "## Boom", "", "```text", *regels, "```", "", "## De schermen", ""]
for pid in sorted([p for p in TITEL if p != "p_dev"], key=_sorteer):
    st, tekst = UITLEG.get(pid, ("?", "(nog geen uitleg)"))
    kind, functies = _kinderen(pid)
    md += [f"### {TITEL[pid]}  {STATUS_TEKEN.get(st, '?')} {st.lower()}", "", tekst, ""]
    naar = [TITEL.get(d, d) if s == "page" else f"{d} (volgt)" for s, d in kind]
    if naar:
        md += [f"- Gaat naar: {', '.join(naar)}"]
    if functies:
        md += [f"- Knoppen: {', '.join(dict.fromkeys(functies))}"]
    md += [""]
NAAM_BIJ_NR = {}
for _r in regels:
    _m = re.search(r"(\d+(?:\.\d+)?) · (.+?)(?:\s{2}|$)", _r)
    if _m:
        NAAM_BIJ_NR.setdefault(_m.group(1), _m.group(2))
NAAM_BIJ_NR["2.4"] = "GRAFIEK"


def _schermnamen(nrs):
    return ", ".join(f"{n} {NAAM_BIJ_NR.get(n, '')}".strip() if n != "alle" else "alle schermen" for n in nrs) or "–"


md += ["## Sensoren en schermen", "",
       "Welke sensor welk scherm voedt. • aangesloten · ◐ ligt klaar · ○ onderweg.", "",
       "| Sensor | Adres | Meet | Nu op | Later ook op |", "|---|---|---|---|---|"]
md += [f"| {SENSOR_TEKEN[st]} **{s}** | {a} | {meet} | {_schermnamen(nu)} | {_schermnamen(later)} |"
       for s, a, st, meet, nu, later in SENSOREN]
md += ["", "## Bestanden op de micro-SD (map `MARS14`)", "",
       "| Bestand | Komt van | Inhoud |", "|---|---|---|",
       "| `REG_<datum>_<tijd>.CSV` | 2.3 REGISTRATIE | één regel per interval: tijd + de grootheden gekozen in 2.1 |",
       "| `GRAF_<datum>_<tijd>.CSV` | 2.4 GRAFIEK → EXPORT | het getoonde venster (5/15/60 min), één regel per 5 s |",
       "| `SPEC_<datum>_<tijd>.CSV` | 3.3 ANALYSER → OPSLAAN | 48 frequentiebanden met niveau, piek en dB |",
       "| `M1.WAV` … `M6.WAV` | 3.1 RECORDER | geluidsopnames per geheugenblok (vaste namen) |",
       "| `IR_<datum>_<tijd>.BMP` | 4.4 WARMTEBEELD → OPSLAAN | het warmtebeeld als plaatje (320 × 240 + kleurenschaal) |",
       "| `IR_<datum>_<tijd>.CSV` | 4.4 WARMTEBEELD → OPSLAAN | alle 768 temperaturen (24 regels × 32), met min/max/midden |",
       "", "Datum en tijd in de naam zien eruit als `IR_2026-11-30_14-32-05.BMP`; elk CSV-bestand begint met een "
       "regel `# opgeslagen 2026-11-30 14:32:05` (registratie: `# gestart …`). Is de klok nog niet gelijkgezet "
       "(geen wifi en een lege klokbatterij), dan krijgt een bestand het oude volgnummer, zoals `IR001.BMP`.", "",
       "Ophalen via wifi: `http://<apparaat>/sd` toont alle bestanden met datum en tijd, nieuwste bovenaan, "
       "met DOWNLOAD en WIS.", ""]
DOC = Path(__file__).resolve().parent.parent / "docs" / "ui" / "menuboom.md"
DOC.write_text("\n".join(md), encoding="utf-8")
print(f"geschreven: {DOC}")

# ================================================================ menuboom as one printable A4 sheet (HTML [+ PDF/PNG])
# Same data as menuboom.md. Run with --pdf to also print docs/ui/menuboom.pdf and docs/images/menuboom.png (Chrome).
import html as _html  # noqa: E402
import sys  # noqa: E402


def _nr_sleutel(n):
    """'4.12 · KOMPAS' -> (4, 12); pages without a number keep their place at the end"""
    m = re.match(r"(\d+)\.(\d+)", n["titel"])
    return (int(m.group(1)), int(m.group(2))) if m else (99, 0)


def _knoop(pid, bezocht):
    kind, functies = _kinderen(pid)
    sub = []
    for soort, doel in kind:
        if soort == "volgt":
            sub.append({"titel": doel, "status": "VOLGT", "knoppen": [], "kind": []})
        elif doel not in bezocht:
            bezocht.add(doel)
            sub.append(_knoop(doel, bezocht))
    sub.sort(key=_nr_sleutel)   # on the sheet in number order (4.1 … 4.15), not in button order
    return {"titel": TITEL.get(pid, pid), "status": UITLEG.get(pid, ("?", ""))[0],
            "knoppen": list(dict.fromkeys(functies)), "kind": sub}


def _kort(knoppen):
    """compact button list for the sheet: M1..M6 -> M1–M6, '-' and '+' -> '− +'"""
    uit, blokken = [], [k for k in knoppen if re.fullmatch(r"M\d", k)]
    for k in knoppen:
        if k in blokken:
            if k == blokken[0]:
                uit.append(f"{blokken[0]}–{blokken[-1]}" if len(blokken) > 1 else k)
        elif k == "-" and "+" in knoppen:
            uit.append("− +")
        elif k == "+" and "-" in knoppen:
            continue
        else:
            uit.append(k)
    return uit


def _pil(n, kleur):
    nr, _, naam = n["titel"].partition(" · ")
    if not naam:
        nr, naam = "", nr
    teken = {"ECHT": "•", "DEMO": "○", "MENU": "▸", "VOLGT": "…"}.get(n["status"], "")
    kort = _kort(n["knoppen"])
    knoppen = f'<div class="knoppen">{_html.escape(" · ".join(kort))}</div>' if kort else ""
    kinderen = "".join(f"<li>{_pil(k, kleur)}</li>" for k in n["kind"])
    return (f'<div class="pil {n["status"].lower()}" style="--k:{kleur}">'
            + (f'<span class="nr">{_html.escape(nr)}</span>' if nr else "")
            + f'<span class="naam">{_html.escape(naam)}</span>'
            f'<span class="st">{teken}</span></div>{knoppen}'
            + (f'<ul>{kinderen}</ul>' if kinderen else ""))


_bez = {"p_hoofd"}
kolommen = []
for k, n, t, s, naar, _stip in rijen:
    if isinstance(naar, list):   # row 5 starts the guest program MODI.BIN: no pages of M.A.R.S. itself
        continue
    kleur = f"#{k:06X}"
    _bez.add(naar)
    knoop = _knoop(naar, _bez)
    if TITEL.get(naar, "").startswith(f"{n} · "):      # the button opens its own menu page
        kop, takken = knoop, knoop["kind"]
    else:                                             # e.g. 2 SENSORSCAN opens 2.1 PARAMETERS directly
        kop, takken = {"knoppen": []}, [knoop]
    lijst = "".join(f"<li>{_pil(x, kleur)}</li>" for x in takken)
    knoppen = f'<div class="knoppen kopk">{_html.escape(" · ".join(kop["knoppen"]))}</div>' if kop["knoppen"] else ""
    kolommen.append(f'<section class="kolom" style="--k:{kleur}"><div class="kop"><b>{n}</b>'
                    f'<span>{_html.escape(t)}</span><small>{_html.escape(s)}</small></div>{knoppen}'
                    f'<ul class="tak">{lijst}</ul></section>')

KOLOMKLEUR = {n: f"#{k:06X}" for k, n, *_ in rijen}


def _chip(nr, soort):
    kleur = KOLOMKLEUR.get(nr.split(".")[0], "#CC6666")
    return f'<span class="chip {soort}" style="--k:{kleur}">{_html.escape(nr.upper())}</span>'


_srijen = []
for _s, _a, _st, _meet, _nu, _later in SENSOREN:
    _chips = "".join(_chip(x, "nu") for x in _nu) + "".join(_chip(x, "later") for x in _later)
    _srijen.append(f'<div class="srij"><div class="spil {_st.lower()}"><span>{_html.escape(_s)}</span>'
                   f'<span>{SENSOR_TEKEN[_st]}</span></div>'
                   f'<div class="meet">{_html.escape(_meet)}<small>{_html.escape(_a)}</small></div>'
                   f'<div class="chips">{_chips}</div></div>')
sensorpaneel = (f'<div class="sensoren"><div class="skop"><b>SENSOREN → SCHERMEN</b><i></i>'
                f'<span>• aangesloten · ◐ ligt klaar · ○ onderweg · gevuld = nu · gestippeld = later</span></div>'
                f'<div class="srijen">{"".join(_srijen)}</div></div>')

# row 5 MODI: a guest program with its own firmware (firmware/gast), so its contents come from MODI.md, not from pages
MODI_A4 = [("SPELLETJESBOX", "SONDE · KANAAL · REACTOR · SIGNAAL · DOBBELBAK · ORAKEL · ZWEEF · DUEL · "
                             "WARMTEJACHT · TOONTREFFER"),
           ("WACHTPOST", "KLOK · KUBUSTIMER · WEKKER · WEER 6/12/24 U · NACHTSTAND"),
           ("WACHTER", "LASERSTRAAL · BEWEGING · WARMTE · LOGBOEK · PINCODE"),
           ("LAB", "DRAAIMETER · SLINGER · KLAPMETER · WARMTEPORTRET")]
_pe = f"#{PE:06X}"
_modi = "".join(f'<li><div class="pil echt" style="--k:{_pe}"><span class="nr">M{i}</span>'
                f'<span class="naam">{_html.escape(naam)}</span><span class="st">•</span></div>'
                f'<div class="knoppen">{_html.escape(inh)}</div></li>' for i, (naam, inh) in enumerate(MODI_A4, 1))
# side bar of the main menu: real pages (INSTELLINGEN, BEWAKING) from the screens, SLAAP and UITZETTEN are actions
def _zijpil(kleur, titel, knoppen):
    return f"<li>{_pil({'titel': titel, 'status': 'ECHT', 'kind': [], 'knoppen': knoppen}, kleur)}</li>"


_zij = (_zijpil(f"#{PE:06X}", TITEL.get("p_inst", "INSTELLINGEN"),
                ["HELDERHEID", "SLAAPTIJD", "VOLUME", "TIK", "› WIFI", "› SOFTWARE"])
        + _zijpil(f"#{LI:06X}", "SLAAP", ["SCHERM UIT", "AAN/UIT-KNOP 2× = SLAAP, 1× = WAKKER"])
        + _zijpil(f"#{RD:06X}", TITEL.get("p_alarm", "BEWAKING"), ["WAPENEN", "SENSOR", "GRENS", "TOON", "LICHT", "NAAR HA"])
        + _zijpil(f"#{BL:06X}", "UITZETTEN", ["JA = ECHT UIT", "AAN: AAN/UIT-KNOP KORT"]))
extrapaneel = (f'<div class="extra"><section class="modi" style="--k:{_pe}"><div class="kop"><b>5</b><span>MODI</span>'
               f'<small>GASTPROGRAMMA MODI.BIN VAN DE MICRO-SD · ÉÉN TIK IN HET HOOFDMENU · TERUG NAAR M.A.R.S. '
               f'(OF UIT/AAN) · ANDERE PROGRAMMA\'S: INSTELLINGEN › SOFTWARE</small></div>'
               f'<ul class="vlak">{_modi}</ul></section>'
               f'<section class="zij"><div class="zkop"><b>ZIJBALK</b><i></i></div><ul class="vlak">{_zij}</ul></section></div>')

aantal = {st: sum(1 for p, (s2, _) in UITLEG.items() if s2 == st and p in TITEL) for st in ("ECHT", "DEMO", "MENU")}
aantal_volgt = sum(1 for r in regels if "… volgt" in r)
A4 = f"""<!doctype html>
<html lang="nl"><head><meta charset="utf-8">
<title>M.A.R.S. 14 menuboom</title>
<link href="https://fonts.googleapis.com/css2?family=Antonio:wght@400;600;700&display=swap" rel="stylesheet">
<style>
  @page {{ size: A4 landscape; margin: 0; }}
  * {{ box-sizing: border-box; -webkit-print-color-adjust: exact; print-color-adjust: exact; }}
  html, body {{ margin: 0; background: #fff; }}
  body {{ font-family: 'Antonio', 'Arial Narrow', Arial, sans-serif; color: #111; }}
  .blad {{ width: 297mm; height: 210mm; padding: 9mm 10mm 7mm; display: flex; flex-direction: column; overflow: hidden; }}
  /* LCARS header: elbow + bars */
  .lcars {{ display: grid; grid-template-columns: 34mm 1fr auto; grid-template-rows: 9mm 5mm; column-gap: 2mm; }}
  .elleboog {{ grid-row: 1 / 3; background: #FF9900; border-radius: 9mm 0 0 0; position: relative; }}
  .elleboog::after {{ content: ""; position: absolute; right: 0; bottom: 0; width: 10mm; height: 5mm; background: #fff;
                     border-radius: 4mm 0 0 0; }}
  .balk {{ background: #FF9900; height: 3.2mm; align-self: start; border-radius: 0 2mm 2mm 0; }}
  .titel {{ grid-row: 1 / 3; grid-column: 3; font-size: 25pt; font-weight: 700; color: #FF9900; line-height: 1;
            letter-spacing: .5pt; text-align: right; }}
  .titel small {{ display: block; font-size: 9pt; color: #8a6a9a; letter-spacing: 1pt; font-weight: 600; margin-top: 1.5mm; }}
  .balk2 {{ grid-column: 2; grid-row: 2; background: #CC99CC; height: 2.2mm; align-self: end; border-radius: 0 1.1mm 1.1mm 0; width: 55%; }}
  /* main menu + columns */
  .hoofd {{ text-align: center; margin: 3mm 0 0; }}
  .hoofd span {{ display: inline-block; background: #FF9900; color: #000; font-weight: 700; font-size: 13pt;
                 padding: 1.2mm 9mm; border-radius: 5mm; letter-spacing: 1pt; }}
  .verdeel {{ height: 4mm; margin: 0 calc(12.5% - 1mm); border: .5mm solid #bbb; border-bottom: 0; border-radius: 2mm 2mm 0 0;
              position: relative; }}
  .verdeel::before {{ content: ""; position: absolute; left: 50%; top: -3mm; height: 3mm; border-left: .5mm solid #bbb; }}
  .kolommen {{ display: grid; grid-template-columns: repeat(4, 1fr); grid-template-rows: auto 1fr; column-gap: 4mm;
               flex: 1; min-height: 0; }}
  .kolom {{ grid-row: 1; }}
  .kolom:nth-of-type(4) {{ grid-column: 4; grid-row: 1 / 3; }}
  /* column 4 has 15 screens: a bit tighter so it ends above the footer */
  .kolom:nth-of-type(4) li {{ padding-top: .5mm; }}
  .kolom:nth-of-type(4) .pil {{ min-height: 5.2mm; padding: .4mm 2.4mm; font-size: 9pt; }}
  .kolom:nth-of-type(4) .knoppen {{ margin-top: .1mm; }}
  .kolom:nth-of-type(4) li::before {{ top: 0; }}
  .kolom:nth-of-type(4) li:last-child::before {{ height: 3.3mm; }}
  .kolom:nth-of-type(4) li::after {{ top: 3.3mm; }}
  /* row 5 MODI + side bar, between the columns 1-3 and the sensor panel */
  .extra {{ grid-column: 1 / 4; grid-row: 2; align-self: start; display: flex; flex-direction: column; gap: 1.4mm;
            margin-top: 2mm; }}
  .extra .kop {{ padding: .8mm 3mm 1mm; border-radius: 3mm 3mm 1mm 1mm; }}
  .extra .kop b {{ font-size: 13pt; }}
  .extra .kop span {{ font-size: 11pt; margin-right: 3mm; }}
  .extra .kop small {{ display: inline; }}
  ul.vlak {{ display: grid; grid-template-columns: repeat(4, 1fr); column-gap: 3mm; padding-left: 2mm; margin-top: .6mm; }}
  ul.vlak li {{ padding: .4mm 0 0; }}
  ul.vlak .pil {{ min-height: 5.2mm; padding: .4mm 2.4mm; font-size: 9pt; }}
  ul.vlak .knoppen {{ line-height: 1.25; }}
  ul.vlak li::before, ul.vlak li::after {{ display: none; }}
  .zkop {{ display: flex; align-items: center; gap: 2mm; margin-bottom: .4mm; }}
  .zkop b {{ background: #FF9900; color: #000; border-radius: 3mm 0 0 3mm; padding: .6mm 3mm; font-size: 11pt;
             letter-spacing: .6pt; }}
  .zkop i {{ flex: 1; height: 2.4mm; background: #FF9900; border-radius: 0 1.2mm 1.2mm 0; }}
  /* sensors -> screens panel */
  .sensoren {{ grid-column: 1 / 4; grid-row: 2; align-self: end; margin: 0 0 1mm; }}
  .skop {{ display: flex; align-items: center; gap: 2mm; margin-bottom: 1.6mm; }}
  .skop b {{ background: #CC6666; color: #000; border-radius: 3mm 0 0 3mm; padding: .6mm 3mm; font-size: 11pt;
             letter-spacing: .6pt; }}
  .skop i {{ flex: 1; height: 2.4mm; background: #CC6666; border-radius: 0 1.2mm 1.2mm 0; }}
  .skop span {{ font-size: 7.4pt; color: #666; }}
  .srijen {{ display: grid; grid-template-columns: 1fr 1fr; column-gap: 6mm; row-gap: 1.3mm; }}
  .srij {{ display: grid; grid-template-columns: 25mm 1fr auto; align-items: center; column-gap: 2mm; }}
  .spil {{ border-radius: 2.6mm; padding: .5mm 2.2mm; font-size: 8.6pt; font-weight: 700; letter-spacing: .3pt;
           display: flex; justify-content: space-between; }}
  .spil.aan {{ background: #CC6666; color: #000; }}
  .spil.binnen {{ border: .45mm solid #CC6666; color: #222; }}
  .spil.onderweg {{ border: .4mm dashed #c4c4cc; color: #999; font-weight: 600; }}
  .meet {{ font-size: 7.6pt; color: #333; line-height: 1.15; }}
  .meet small {{ color: #999; margin-left: 1mm; }}
  .chips {{ display: flex; gap: .9mm; flex-wrap: wrap; justify-content: flex-end; }}
  .chip {{ font-size: 7.2pt; font-weight: 700; border-radius: 2mm; padding: .1mm 1.6mm; }}
  .chip.nu {{ background: var(--k); color: #000; }}
  .chip.later {{ border: .35mm dashed var(--k); color: #666; font-weight: 600; }}
  .kop {{ background: var(--k); color: #000; border-radius: 4mm 4mm 1mm 1mm; padding: 1.4mm 3mm 1.6mm; }}
  .kop b {{ font-size: 17pt; margin-right: 2mm; }}
  .kop span {{ font-size: 13pt; font-weight: 700; letter-spacing: .5pt; }}
  .kop small {{ display: block; font-size: 6.6pt; letter-spacing: .4pt; font-weight: 600; opacity: .8; }}
  .knoppen {{ font-size: 6.6pt; color: #666; margin: .4mm 0 0 1mm; letter-spacing: .2pt; }}
  .kopk {{ margin: .8mm 0 0 2mm; }}
  /* tree */
  ul {{ list-style: none; margin: 0; padding: 0 0 0 4.5mm; }}
  ul.tak {{ padding-left: 3mm; margin-top: 1.2mm; }}
  li {{ position: relative; padding: .9mm 0 0 2.5mm; }}
  li::before {{ content: ""; position: absolute; left: -1.5mm; top: 0; bottom: 0; border-left: .45mm solid #c8c8d0; }}
  li:last-child::before {{ bottom: auto; height: 3.9mm; }}
  li::after {{ content: ""; position: absolute; left: -1.5mm; top: 3.9mm; width: 3.4mm; border-top: .45mm solid #c8c8d0; }}
  .pil {{ display: flex; align-items: center; gap: 1.6mm; border-radius: 3mm; padding: .7mm 2.4mm; font-size: 9.6pt;
          font-weight: 600; letter-spacing: .3pt; min-height: 6mm; }}
  .pil .nr {{ font-weight: 700; min-width: 7mm; }}
  .pil .naam {{ flex: 1; }}
  .pil .st {{ font-size: 9pt; }}
  .pil.echt {{ background: var(--k); color: #000; }}
  .pil.menu {{ background: #2a2a36; color: var(--k); }}
  .pil.demo {{ background: #fff; color: #222; border: .45mm solid var(--k); }}
  .pil.volgt {{ background: #fff; color: #999; border: .4mm dashed #c4c4cc; font-weight: 400; }}
  /* footer */
  .voet {{ display: grid; grid-template-columns: auto 1fr auto; gap: 6mm; align-items: end; margin-top: 2mm;
           font-size: 7.6pt; color: #444; border-top: .5mm solid #FF9900; padding-top: 1.6mm; }}
  .leg {{ display: flex; gap: 2.4mm; align-items: center; }}
  .leg .pil {{ font-size: 7.6pt; min-height: 4.4mm; padding: .2mm 2mm; --k: #9999FF; }}
  .stand {{ text-align: right; color: #888; }}
</style></head><body>
<div class="blad">
  <div class="lcars"><div class="elleboog"></div><div class="balk"></div>
    <div class="titel">M.A.R.S. 14 · MENUBOOM<small>MULTIPLE ATMOSPHERIC &amp; RADIOMETRIC SENSORS · 14 ZINTUIGEN</small></div>
    <div class="balk2"></div></div>
  <div class="hoofd"><span>HOOFDMENU</span></div>
  <div class="verdeel"></div>
  <div class="kolommen">{"".join(kolommen)}{extrapaneel}{sensorpaneel}</div>
  <div class="voet">
    <div class="leg"><span class="pil echt">• werkt echt</span><span class="pil demo">○ demo</span>
      <span class="pil menu" style="--k:#FF9900">▸ menu</span><span class="pil volgt">… volgt</span></div>
    <div><b>TERUG</b> (linksonder, rood) gaat altijd precies één stap terug · grijze tekst = knoppen op dat scherm ·
      micro-SD, map MARS14: REG / GRAF / SPEC (CSV) en IR (BMP + CSV) met datum en tijd in de naam, M1–M6 (WAV) ·
      ophalen via http://&lt;apparaat&gt;/sd</div>
    <div class="stand">{len(TITEL) - 1} schermen: {aantal['ECHT']} echt · {aantal['DEMO']} demo · {aantal_volgt} volgen<br>
      automatisch uit tools/gen_demo.py · uitleg per scherm: menuboom.md</div>
  </div>
</div></body></html>
"""
A4_HTML = DOC.with_suffix(".html")
A4_HTML.write_text(A4, encoding="utf-8")
print(f"geschreven: {A4_HTML}")

# ================================================================ web demo (docs/demo): the screens as data
# Every page with its widgets (position, colours, text, navigation) for the browser demo docs/demo/index.html.
# Only layout and page navigation go out: no lambdas and no Home Assistant actions (entity ids stay private).
import json  # noqa: E402

WEB_SLEUTELS = {"x": "x", "y": "y", "width": "w", "height": "h", "align": "al", "bg_color": "bg", "bg_opa": "bo",
                "radius": "r", "border_width": "bw", "border_color": "bc", "text": "tx", "text_font": "f",
                "text_color": "c", "text_align": "ta", "hidden": "hd", "long_mode": "lm", "pad_left": "pl",
                "pad_right": "pr", "id": "id", "min_value": "mn", "max_value": "mx", "value": "v",
                "line_width": "lw", "line_color": "lc", "line_rounded": "lr", "checkable": "ck", "checked": "cd",
                "clickable": "cl"}


def _web_kleur(v):
    return int(v, 16) if isinstance(v, str) and v.startswith("0x") else v


def _web_acties(acties):
    """navigation targets; 'f' = the button does something of its own (simulated in the browser)"""
    naar, eigen = None, False
    for a in acties or []:
        if not isinstance(a, dict):
            continue
        if "lvgl.page.show" in a:
            naar = naar or a["lvgl.page.show"]["id"]
        elif "if" in a:
            n2, _ = _web_acties(a["if"].get("then"))
            naar = naar or n2
            eigen = True
        elif a is not PIEP and ("lambda" in a or "homeassistant.action" in a or "script.execute" in a):
            eigen = True
    return naar, eigen


def _web_widgets(ws):
    uit = []
    for wd in ws:
        for soort, d in wd.items():
            if not isinstance(d, dict):
                continue
            o = {"t": soort}
            for k, kort in WEB_SLEUTELS.items():
                if k in d and not isinstance(d[k], (dict, list)):
                    v = d[k]
                    o[kort] = _web_kleur(v) if k in ("bg_color", "border_color", "text_color", "line_color") else v
            if soort == "bar" and isinstance(d.get("indicator"), dict):
                o["ic"] = _web_kleur(d["indicator"].get("bg_color"))
            if soort == "line":
                o["pts"] = [[p["x"], p["y"]] for p in d.get("points", [])]
            if isinstance(d.get("pressed"), dict) and "bg_color" in d["pressed"]:
                o["pb"] = _web_kleur(d["pressed"]["bg_color"])
            naar, eigen = _web_acties(d.get("on_click") or d.get("on_press"))
            if naar:
                o["nav"] = naar
            if eigen or d.get("on_press") or d.get("on_value"):
                o["fn"] = 1
            if d.get("widgets"):
                o["k"] = _web_widgets(d["widgets"])
            uit.append(o)
    return uit


WEB = {"schermen": [{"id": p["id"], "titel": TITEL.get(p["id"], ""), "uitleg": UITLEG.get(p["id"], ("", ""))[1]
                     if isinstance(UITLEG.get(p["id"]), tuple) else "",
                     "status": UITLEG.get(p["id"], ("", ""))[0] if isinstance(UITLEG.get(p["id"]), tuple) else "",
                     "w": _web_widgets(p["widgets"])} for p in PAGES],
       "start": "p_hoofd"}
WEB_JS = Path(__file__).resolve().parent.parent / "docs" / "demo" / "schermen.js"
WEB_JS.parent.mkdir(parents=True, exist_ok=True)
WEB_JS.write_text("// GENERATED by tools/gen_demo.py - do not edit. The M.A.R.S. 14 screens for the web demo.\n"
                  "window.MARS_SCHERMEN = " + json.dumps(WEB, ensure_ascii=False, separators=(",", ":")) + ";\n",
                  encoding="utf-8")
print(f"geschreven: {WEB_JS} ({len(WEB['schermen'])} schermen)")

if "--pdf" in sys.argv:
    import os  # noqa: E402
    import subprocess  # noqa: E402
    import tempfile  # noqa: E402
    import glob  # noqa: E402
    # headless Chrome, or Edge (same engine) when Chrome is not installed; Edge can live in EdgeCore\<version>
    kandidaten = [r"C:\Program Files\Google\Chrome\Application\chrome.exe",
                  r"C:\Program Files (x86)\Google\Chrome\Application\chrome.exe",
                  os.path.expandvars(r"%LOCALAPPDATA%\Google\Chrome\Application\chrome.exe"),
                  r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe",
                  r"C:\Program Files\Microsoft\Edge\Application\msedge.exe",
                  *sorted(glob.glob(r"C:\Program Files (x86)\Microsoft\EdgeCore\*\msedge.exe"), reverse=True)]
    chrome = next((k for k in kandidaten if os.path.isfile(k)), None)
    if chrome is None:
        sys.exit("--pdf: geen Chrome of Edge gevonden")
    profiel = os.path.join(tempfile.gettempdir(), "mars-pdf")
    url = A4_HTML.as_uri()
    pdf = A4_HTML.with_suffix(".pdf")
    png = A4_HTML.parent.parent / "images" / "menuboom.png"
    basis = [chrome, "--headless=new", "--disable-gpu", f"--user-data-dir={profiel}", "--virtual-time-budget=4000"]
    subprocess.run(basis + ["--no-pdf-header-footer", f"--print-to-pdf={pdf}", url], check=True, capture_output=True)
    subprocess.run(basis + ["--hide-scrollbars", "--window-size=1123,794", "--force-device-scale-factor=2",
                            f"--screenshot={png}", url], check=True, capture_output=True)
    print(f"geschreven: {pdf} + {png}")
