/* M.A.R.S. 14 web demo.
 * Renders the LVGL screens exported by tools/gen_demo.py (docs/demo/schermen.js) and simulates the sensors and the
 * instrument drawings that run in C++ on the real device (firmware/esphome/mars_teken*.h).
 */
(() => {
  "use strict";
  const D = window.MARS_SCHERMEN;
  const hex = (c) => "#" + ((c >>> 0) & 0xffffff).toString(16).padStart(6, "0");
  const K = { OR: "#ff9900", PE: "#ffcc99", LI: "#cc99cc", BL: "#9999ff", RD: "#cc6666", GR: "#66cc66", ZW: "#000000",
              PANEEL: "#1c1c26", GRIJS: "#555566", WIT: "#ffffff", TEAL: "#66cccc", GEEL: "#ffcc33", ROOD: "#ff4444" };
  const F = (px) => `700 ${px}px Antonio, "Arial Narrow", sans-serif`;
  const komma = (v, d) => (isFinite(v) ? v.toFixed(d).replace(".", ",") : "--");
  const ID = {};
  const PAG = {};
  const scherm = document.getElementById("scherm");
  let huidig = null, voorSlaap = "p_hoofd";

  // ------------------------------------------------------------------ simulated world
  const S = { temp: 20.8, rv: 48, co2: 720, afst: 1.85, koers: 287, lux: 240, kelvin: 3200, db: 41, accu: 86,
              usb: false, ha: true, druk: 1014.2, tx: 0, ty: 0, beweeg: 0, t0: Date.now() };
  const ruis = (a) => (Math.random() - 0.5) * 2 * a;
  const dauw = (t, rv) => { const g = Math.log(Math.max(rv, 1) / 100) + 17.62 * t / (243.12 + t); return 243.12 * g / (17.62 - g); };
  const meting = () => ({ temp: S.temp + ruis(0.03), rv: S.rv + ruis(0.2), co2: S.co2 + ruis(6), afst: S.afst + ruis(0.0015),
                          koers: (S.koers + ruis(0.6) + 360) % 360, lux: Math.max(0, S.lux * (1 + ruis(0.01))), db: S.db + ruis(1.5),
                          druk: S.druk + ruis(0.02) });
  let M = meting();
  const hist = { co2: [], db: [], afst: [], al: [] };
  const push = (a, v, n) => { a.push(v); if (a.length > n) a.shift(); };

  // ------------------------------------------------------------------ rendering the LVGL widget tree
  function plaats(el, w) {
    const x = w.x || 0, y = w.y || 0, s = el.style;
    let tx = "0px", ty = "0px";
    switch (w.al || "TOP_LEFT") {
      case "TOP_RIGHT": s.right = -x + "px"; s.top = y + "px"; break;
      case "TOP_MID": s.left = "50%"; s.top = y + "px"; tx = `calc(-50% + ${x}px)`; break;
      case "BOTTOM_LEFT": s.left = x + "px"; s.bottom = -y + "px"; break;
      case "BOTTOM_RIGHT": s.right = -x + "px"; s.bottom = -y + "px"; break;
      case "BOTTOM_MID": s.left = "50%"; s.bottom = -y + "px"; tx = `calc(-50% + ${x}px)`; break;
      case "LEFT_MID": s.left = x + "px"; s.top = "50%"; ty = `calc(-50% + ${y}px)`; break;
      case "RIGHT_MID": s.right = -x + "px"; s.top = "50%"; ty = `calc(-50% + ${y}px)`; break;
      case "CENTER": s.left = "50%"; s.top = "50%"; tx = `calc(-50% + ${x}px)`; ty = `calc(-50% + ${y}px)`; break;
      default: s.left = x + "px"; s.top = y + "px";
    }
    if (tx !== "0px" || ty !== "0px") s.transform = `translate(${tx}, ${ty})`;
  }
  const tekstVan = (w) => (w.k || []).filter((k) => k.t === "label" && k.tx).map((k) => k.tx.replace(/\n/g, " "))
    .join(" ").replace(/\s+/g, " ").trim();

  function maak(w, ouder, pid) {
    let el;
    if (w.t === "line") {
      el = document.createElementNS("http://www.w3.org/2000/svg", "svg");
      const pts = w.pts || [[0, 0]];
      w = { ...w, w: w.w ?? Math.max(...pts.map((p) => p[0])) + (w.lw || 1), h: w.h ?? Math.max(...pts.map((p) => p[1])) + (w.lw || 1) };
      el.setAttribute("width", w.w); el.setAttribute("height", w.h); el.setAttribute("class", "w");
      el.style.overflow = "visible";
      const pl = document.createElementNS("http://www.w3.org/2000/svg", "polyline");
      pl.setAttribute("points", (w.pts || []).map((p) => p.join(",")).join(" "));
      pl.setAttribute("fill", "none"); pl.setAttribute("stroke", hex(w.lc ?? 0xffffff));
      pl.setAttribute("stroke-width", w.lw || 1);
      if (w.lr) { pl.setAttribute("stroke-linecap", "round"); pl.setAttribute("stroke-linejoin", "round"); }
      el.appendChild(pl);
    } else if (w.t === "canvas") {
      el = document.createElement("canvas"); el.width = w.w; el.height = w.h; el.className = "w";
    } else {
      el = document.createElement("div"); el.className = "w";
    }
    if (w.w != null) el.style.width = w.w + "px";
    if (w.h != null) el.style.height = w.h + "px";
    plaats(el, w);
    if (w.t === "obj" || w.t === "button") el.style.background = w.bo === "TRANSP" ? "transparent" : (w.bg != null ? hex(w.bg) : "#ffffff");
    if (w.r) el.style.borderRadius = Math.min(w.r, 999) + "px";
    if (w.bw) el.style.border = `${w.bw}px solid ${hex(w.bc ?? 0)}`;
    if (w.t === "label") {
      el.classList.add("lbl");
      el.textContent = w.tx ?? "";
      el.style.font = F(parseInt((w.f || "f15").slice(1), 10));
      el.style.lineHeight = "1.12";
      el.style.color = w.c != null ? hex(w.c) : "#ffffff";
      if (w.bo === "COVER" && w.bg != null) el.style.background = hex(w.bg);
      if (w.pl) el.style.paddingLeft = w.pl + "px";
      if (w.pr) el.style.paddingRight = w.pr + "px";
      if (w.w) el.style.whiteSpace = "pre-wrap";
      if (w.ta) el.style.textAlign = w.ta.toLowerCase();
      if (w.lm === "CLIP" || w.lm === "DOT") {   // LVGL long_mode: one line, cut off (DOT: with …)
        el.style.whiteSpace = "pre"; el.style.overflow = "hidden";
        if (w.lm === "DOT") el.style.textOverflow = "ellipsis";
      }
    }
    if (w.t === "bar") {
      el.style.background = w.bg != null ? hex(w.bg) : "rgba(90,90,120,.22)";
      el.style.borderRadius = (w.r ?? 4) + "px";
      el.style.overflow = "hidden";
      const ind = document.createElement("div");
      ind.style.cssText = `position:absolute;left:0;bottom:0;background:${w.ic != null ? hex(w.ic) : "#2196f3"};border-radius:inherit`;
      el.appendChild(ind); el._ind = ind; el._bar = { mn: w.mn ?? 0, mx: w.mx ?? 100, vert: (w.h || 0) > (w.w || 0) };
      zetBarEl(el, w.v ?? 0);
    }
    if (w.t === "button") {
      el.classList.add("knop");
      const basis = el.style.background;
      el.addEventListener("pointerdown", () => { el.classList.add("druk"); if (w.pb != null) el.style.background = hex(w.pb); });
      const los = () => { el.classList.remove("druk"); if (w.pb != null) el.style.background = el._bg || basis; };
      el.addEventListener("pointerup", los); el.addEventListener("pointerleave", los);
      el.addEventListener("click", (e) => { e.stopPropagation(); klik(pid, w, el); });
    }
    if (w.hd) el.style.display = "none";
    if (w.id) { ID[w.id] = el; el.dataset.id = w.id; }
    (w.k || []).forEach((k) => maak(k, el, pid));
    ouder.appendChild(el);
    return el;
  }
  function zetBarEl(el, v) {
    if (!el || !el._bar) return;
    const b = el._bar, f = Math.max(0, Math.min(1, (v - b.mn) / ((b.mx - b.mn) || 1)));
    if (b.vert) { el._ind.style.width = "100%"; el._ind.style.height = f * 100 + "%"; }
    else { el._ind.style.height = "100%"; el._ind.style.width = f * 100 + "%"; el._ind.style.top = "0"; }
  }
  const zet = (id, t) => { if (ID[id] && ID[id].textContent !== t) ID[id].textContent = t; };
  const kleur = (id, c) => { if (ID[id]) ID[id].style.color = c; };
  const bar = (id, v) => zetBarEl(ID[id], v);
  const toonEl = (id, aan) => { if (ID[id]) ID[id].style.display = aan ? "" : "none"; };

  // ------------------------------------------------------------------ pages and navigation
  const sel = document.getElementById("naar");
  D.schermen.forEach((p) => {
    const el = document.createElement("div");
    el.className = "pagina"; el.id = "pg_" + p.id;
    scherm.appendChild(el);
    PAG[p.id] = { el, p };
    p.w.forEach((w) => maak(w, el, p.id));
    if (p.id !== "p_dev") {
      const o = document.createElement("option"); o.value = p.id; o.textContent = p.titel || p.id.replace("p_", "").toUpperCase();
      sel.appendChild(o);
    }
  });
  sel.addEventListener("change", () => toon(sel.value));

  const STATUS = { ECHT: "ECHT", DEMO: "DEMO", MENU: "MENU" };
  function toon(pid) {
    if (!PAG[pid]) return;
    if (huidig) PAG[huidig].el.classList.remove("zicht");
    if (pid === "p_slaap" && huidig) voorSlaap = huidig;
    huidig = pid;
    PAG[pid].el.classList.add("zicht");
    const p = PAG[pid].p;
    document.getElementById("p_titel").textContent = p.titel || (pid === "p_slaap" ? "SLAAP" : pid);
    document.getElementById("p_chip").textContent = STATUS[p.status] || "SCHERM";
    document.getElementById("p_uitleg").textContent = p.uitleg ||
      (pid === "p_slaap" ? "Scherm uit; meten en registreren gaan door. Tik om wakker te worden." : "");
    if (sel.value !== pid && pid !== "p_slaap") sel.value = pid;
    if (OPEN[pid]) OPEN[pid]();
    tik(true);
  }

  // ------------------------------------------------------------------ buttons with their own function
  const H = {};            // "#id" or "pid|button text" -> handler(el, w); return false = no navigation
  const ZIJ = (pid, i, t) => zet(`zl_${pid.slice(2)}_${i}`, t);
  function klik(pid, w, el) {
    // row 5 of the main menu (the only button there that opens SOFTWARE): start MODI straight away
    if (pid === "p_hoofd" && w.nav === "p_soft" && /MODI/.test(tekstVan(w))) { startModi(); return; }
    const h = (w.id && H["#" + w.id]) || H[pid + "|" + tekstVan(w)];
    if (h && h(el, w) === false) return;
    if (w.nav) toon(w.nav);
  }
  // power
  H["p_hoofd|UIT- ZETTEN"] = () => { toonEl("hm_uit", true); zet("hm_uit_t", "M.A.R.S. 14 UITZETTEN?"); };
  H["p_hoofd|ANNULEER"] = () => toonEl("hm_uit", false);
  H["p_hoofd|JA, UIT"] = () => {
    zet("hm_uit_t", "M.A.R.S. 14 GAAT UIT ...");
    setTimeout(() => { toonEl("hm_uit", false); uit.style.display = "flex"; }, 900);
  };
  const uit = document.createElement("div");
  uit.style.cssText = "position:absolute;inset:0;background:#000;display:none;align-items:center;justify-content:center;" +
    "color:#222230;font:" + F(15) + ";cursor:pointer;z-index:5;flex-direction:column;gap:6px";
  uit.innerHTML = "<div>UIT</div><div style='font-size:12px'>TIK = PWR-KNOP KORT INDRUKKEN</div>";
  uit.addEventListener("click", () => { uit.style.display = "none"; toon("p_hoofd"); });
  scherm.appendChild(uit);
  H["p_slaap|TIK OM WAKKER TE WORDEN"] = () => { toon(voorSlaap); return false; };

  // settings
  const INST = { helder: 80, slaap: 5, vol: 6, piep: true };
  const SLAAPT = [0, 1, 2, 5, 10, 30];
  function instToon() {
    zet("in_v0", INST.helder + " %"); zet("in_v1", INST.slaap ? INST.slaap + " MIN" : "NOOIT");
    zet("in_v2", INST.vol + " / 10"); zet("in_v3", INST.piep ? "AAN" : "UIT");
    scherm.style.filter = `brightness(${0.45 + INST.helder / 180})`;
  }
  const instRij = (w) => Math.round((w.y - 4 - 46) / 48);
  H["p_inst|-"] = (el, w) => instStap(instRij(w), -1);
  H["p_inst|+"] = (el, w) => instStap(instRij(w), 1);
  function instStap(r, d) {
    if (r === 0) INST.helder = Math.max(10, Math.min(100, INST.helder + 10 * d));
    if (r === 1) { let i = SLAAPT.indexOf(INST.slaap); i = Math.max(0, Math.min(SLAAPT.length - 1, i + d)); INST.slaap = SLAAPT[i]; }
    if (r === 2) INST.vol = Math.max(1, Math.min(10, INST.vol + d));
    if (r === 3) INST.piep = !INST.piep;
    instToon(); volToon();
  }
  function volToon() { Object.keys(ID).filter((k) => k.startsWith("vol_lbl_")).forEach((k) => zet(k, `VOL +\n${INST.vol}/10`)); }

  // 1.1 control: four lights, alarm, all off, TV
  const BED = { licht: [true, false, false, true], alarm: false, tv: false };
  function bedToon() {
    BED.licht.forEach((a, i) => { zet("bd_v" + i, a ? "AAN" : "UIT"); });
    zet("bd_v4", BED.alarm ? "AAN" : "UIT"); zet("bd_v5", ""); zet("bd_v6", BED.tv ? "AAN" : "UIT");
    zet("bd_v7", BED.tv ? "AAN" : "UIT"); zet("bd_v8", ">");
    const n = BED.licht.filter(Boolean).length;
    zet("bd_watt", `${[19, 7, 12, 4].reduce((s, w, i) => s + (BED.licht[i] ? w : 0), 0)} W`);
    zet("bd_info", `${n} VAN 4 LAMPEN AAN · ALARM ${BED.alarm ? "INGESCHAKELD" : "UIT"}`);
  }
  [0, 1, 2, 3].forEach((i) => { H["#bd_k" + i] = () => { BED.licht[i] = !BED.licht[i]; bedToon(); }; });
  H["#bd_k4"] = () => { BED.alarm = true; bedToon(); };
  H["#bd_k5"] = () => { BED.licht = [false, false, false, false]; bedToon(); };
  H["#bd_k6"] = () => { BED.tv = !BED.tv; bedToon(); };
  H["#bd_k7"] = () => { BED.tv = !BED.tv; bedToon(); };

  // 1.4 remote: every key "sent"
  let rcDoel = "TV";
  H["p_rc|TV"] = () => { rcDoel = "TV"; rcMeld("TV GEKOZEN"); };
  H["p_rc|ITV"] = () => { rcDoel = "ITV"; rcMeld("ITV GEKOZEN"); };
  function rcMeld(t) { zet("rc_status", `${rcDoel} · ${t}`); }

  // laser 4.3
  const LA = { modus: 0, houd: false, precies: 0, smal: true, achter: false, n: 0, mn: Infinity, mx: 0 };
  const LA_MODI = ["AFSTAND", "OPPERVLAK", "INHOUD", "PYTHAGORAS"];
  function laZij() {
    ZIJ("p_laser", 0, "MODUS\n" + ["AFSTAND", "OPPERVLAK", "INHOUD", "PYTHAG."][LA.modus]);
    ZIJ("p_laser", 1, LA.modus === 0 ? (LA.houd ? "MEET\n(LOS)" : "MEET\n(VAST)") : "MEET");
    // PRECIES and BUNDEL are pills under the drawing (max. 4 side buttons)
    const pl = (id, t) => { const l = ID[id]?.querySelector(".lbl"); if (l) l.textContent = t; };
    pl("la_prec_k", ["SNEL", "PRECIES", "GEMIDDELD (25X)"][LA.precies]);
    pl("la_bundel_k", LA.smal ? "BUNDEL SMAL" : "BUNDEL BREED");
  }
  H["#zl_laser_0"] = null;
  const laKnop = (i, f) => { H["p_laser|" + ["MODUS", "MEET", "WIS", "PRECIES", "BUNDEL"][i]] = f; };
  H["p_laser|MODUS AFSTAND"] = H["p_laser|MODUS OPPERVLAK"] = H["p_laser|MODUS INHOUD"] = H["p_laser|MODUS PYTHAG."] = null;
  function laserKnop(el) {
    const t = el.textContent.replace(/\s+/g, " ").trim();
    if (t.startsWith("MODUS")) { LA.modus = (LA.modus + 1) % 4; LA.n = 0; LA.houd = false; }
    else if (t.startsWith("MEET")) { if (LA.modus === 0) LA.houd = !LA.houd; else LA.n = (LA.n + 1) % (LA.modus === 2 ? 4 : 3); }
    else if (t.startsWith("WIS")) { LA.mn = Infinity; LA.mx = 0; LA.n = 0; LA.houd = false; }
    else if (t.startsWith("PRECIES") || t.startsWith("GEMID")) LA.precies = (LA.precies + 1) % 3;
    else if (t.startsWith("BUNDEL")) LA.smal = !LA.smal;
    laZij();
  }
  laKnop(0, laserKnop); laKnop(1, laserKnop); laKnop(2, laserKnop);
  H["#la_prec_k"] = () => { LA.precies = (LA.precies + 1) % 3; laZij(); return false; };
  H["#la_bundel_k"] = () => { LA.smal = !LA.smal; laZij(); return false; };

  // compass 4.12
  const KO = { doel: -1, kal: 0 };
  H["p_kompas|KALI- BREREN"] = H["p_kompas|KALIBREREN"] = () => { KO.kal = KO.kal ? 0 : 1; };
  H["p_kompas|DOEL VAST"] = H["p_kompas|DOEL WIS"] = () => { KO.doel = KO.doel < 0 ? Math.round(M.koers) : -1; };

  // 4.13 light: LED, flicker
  const LI = { led: false, flikker: false };
  H["p_licht|LED UIT"] = H["p_licht|LED AAN"] = H["p_licht|LED"] = () => { LI.led = !LI.led; zet("led_lbl", LI.led ? "LED\nAAN" : "LED\nUIT"); };
  H["p_licht|FLIK- KER"] = H["p_licht|FLIKKER"] = () => { LI.flikker = true; setTimeout(() => (LI.flikker = false), 1500); };

  // 4.4 thermal camera
  const WB = { spiegel: false, flip: true };
  H["p_wb|SPIEGEL"] = () => { WB.spiegel = !WB.spiegel; };
  H["p_wb|OMDRAAIEN"] = () => { WB.flip = !WB.flip; };

  // watch (BEWAKING)
  const AL = { aan: false, alarm: false, test: 0, grens: 60, toon: true, licht: false, ha: true };
  H["p_alarm|WAPENEN"] = H["p_alarm|UIT- SCHAKELEN"] = H["p_alarm|STOP ALARM"] = () => {
    if (AL.alarm) { AL.alarm = false; } else AL.aan = !AL.aan;
    ZIJ("p_alarm", 0, AL.alarm ? "STOP\nALARM" : AL.aan ? "UIT-\nSCHAKELEN" : "WAPENEN");
  };

  // recorder, tone, streaming, analyser, beep
  const REC = { aan: false, t0: 0 };
  H["#rec_knop"] = () => { REC.aan = !REC.aan; REC.t0 = Date.now(); zet("rec_tekst", REC.aan ? "STOP" : "OPNEMEN"); };
  const TOON = { f: [0, 0, 4, 4, 0], aan: false };
  H["#to_knop"] = (el) => { TOON.aan = !TOON.aan; const l = el.querySelector(".lbl"); if (l) l.textContent = TOON.aan ? "STOP" : "START"; };
  H["p_toon|"] = (el) => {
    const r = el.getBoundingClientRect(), cx = (r.left + r.right) / 2;
    let best = -1, afst = 1e9, boven = true;
    for (let i = 0; i < 5; i++) { const d = ID["to_d" + i]; if (!d) continue; const q = d.getBoundingClientRect();
      const a = Math.abs((q.left + q.right) / 2 - cx); if (a < afst) { afst = a; best = i; boven = r.bottom < (q.top + q.bottom) / 2; } }
    if (best < 0) return;
    TOON.f[best] = (TOON.f[best] + (boven ? 1 : 9)) % 10;
    const f = Math.max(20, Math.min(20000, +TOON.f.join("")));
    TOON.f.forEach((d, i) => zet("to_d" + i, String(d)));
    const nm = 12 * Math.log2(f / 440) + 69, n = Math.round(nm), NAMEN = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"];
    zet("to_noot", NAMEN[(n % 12 + 12) % 12] + (Math.floor(n / 12) - 1)); zet("to_cent", `${nm - n >= 0 ? "+" : "−"}${Math.abs(Math.round((nm - n) * 100))} CENT`);
  };
  let zender = -1;
  for (let i = 0; i < 6; i++) H["#sr_k" + i] = () => { zender = i; };
  H["#sr_stop"] = () => { zender = -1; };
  H["#al_toon_k"] = () => { AL.toon = !AL.toon; alPillen(); return false; };
  H["#al_licht_k"] = () => { AL.licht = !AL.licht; alPillen(); return false; };
  H["#al_ha_k"] = () => { AL.ha = !AL.ha; alPillen(); return false; };
  H["p_alarm|TEST 3 S"] = () => { AL.alarm = true; setTimeout(() => { AL.alarm = false; ZIJ("p_alarm", 0, AL.aan ? "UIT-\nSCHAKELEN" : "WAPENEN"); }, 3000); };
  H["p_alarm|−"] = () => { AL.grens = Math.max(30, AL.grens - 1); };
  H["p_alarm|+"] = () => { AL.grens = Math.min(100, AL.grens + 1); };
  // 2.1 parameters: the choice drives 2.5 ACTUEEL and the line on the main menu
  const PAR = new Set([0, 1, 2, 3, 4]);
  const PAR_KORT = ["TEMP", "RV", "DAUWP", "CO2", "DRUK", "AFST", "IR", "GELUID", "BEWEG", "LICHT"];
  function parToon() { for (let i = 0; i < 10; i++) if (ID["chk_" + i]) ID["chk_" + i].style.opacity = PAR.has(i) ? 1 : 0.4; }
  for (let i = 0; i < 10; i++) H["#chk_" + i] = () => { PAR.has(i) ? PAR.delete(i) : PAR.add(i); parToon(); };
  H["p_param|ALLES UIT"] = () => { PAR.clear(); parToon(); };
  H["p_param|KLIMAAT- SET"] = () => { PAR.clear(); [0, 1, 2, 3, 4].forEach((i) => PAR.add(i)); parToon(); };
  let linInch = false;
  H["#lin_knop"] = (el) => { linInch = !linInch; const l = el.querySelector(".lbl"); if (l) l.textContent = linInch ? "INCH" : "CM"; };
  const AN = { hold: false, log: true, piek: new Array(48).fill(0) };
  H["p_anal|PIEK VAST"] = () => { AN.hold = !AN.hold; };
  H["p_meet|PIEP AAN"] = H["p_meet|PIEP UIT"] = () => { INST.piep = !INST.piep; zet("piep_lbl", INST.piep ? "PIEP\nAAN" : "PIEP\nUIT"); };

  // stopwatch
  const SW = { loopt: false, start: 0, opgeteld: 0, rondes: [] };
  const swTijd = () => SW.opgeteld + (SW.loopt ? Date.now() - SW.start : 0);
  H["#sw_knop"] = (el) => {
    if (SW.loopt) { SW.opgeteld += Date.now() - SW.start; SW.loopt = false; } else { SW.start = Date.now(); SW.loopt = true; }
    const l = el.querySelector(".lbl"); if (l) l.textContent = SW.loopt ? "STOP" : "START";
  };
  H["p_stop|RONDE"] = () => { if (SW.loopt) SW.rondes.push(swTijd()); };
  H["p_stop|RESET"] = H["p_stop|WIS"] = () => { SW.loopt = false; SW.opgeteld = 0; SW.rondes = []; };

  // laser: tap the side view = VANAF VOOR / ACHTER (an invisible button over the top of the canvas)
  const laVanaf = (el, w) => { if (w.bo === "TRANSP") LA.achter = !LA.achter; };
  // the transparent button has no text: hook it by page and empty text
  H["p_laser|"] = laVanaf;

  // ------------------------------------------------------------------ page openers (fill static parts once)
  const OPEN = {
    p_param: parToon,
    p_rec: () => { const l = ID.rec_sd?.querySelector(".lbl"); if (l) l.textContent = "SD 29,8 GB"; },
    p_inst: () => { instToon(); zet("in_info", "M.A.R.S. 14 · ESPHOME 2026.10 · LVGL 9 · 14/14 ZINTUIGEN"); },
    p_bed: bedToon,
    p_rc: () => rcMeld("KLAAR"),
    p_laser: laZij,
    p_wifi: () => {
      zet("wf_nu", "THUIS: THUIS-WIFI · -64 DBM");
      // two known networks (home + the phone hotspot), the rest open or locked
      const n = [["THUIS-WIFI", "-64 DBM · VERBONDEN"], ["HOTSPOT TELEFOON", "-71 DBM · BEKEND"], ["BUREN-5G", "-79 DBM · SLOT"],
                 ["GRATIS-WIFI", "-83 DBM · OPEN"], ["PRINTER-DIRECT", "-85 DBM · SLOT"], ["BUURMAN", "-88 DBM · SLOT"]];
      n.forEach(([a, b], i) => {
        zet("wf_n" + i, a); zet("wf_r" + i, b); toonEl("wf_k" + i, true);
        // text colours as on the device: connected green, known or open blue, locked grey
        const kl = /VERBONDEN/.test(b) ? K.GR : /BEKEND|OPEN/.test(b) ? K.BL : K.GRIJS;
        kleur("wf_n" + i, kl); kleur("wf_r" + i, kl);
      });
      zet("wf_st", "TIK EEN BEKEND NETWERK OM OVER TE SCHAKELEN, OF EEN OPEN NETWERK");
    },
    p_reg: () => {
      zet("lb_duur", "1 U"); zet("lb_int", "10 S"); zet("lb_met", "360"); zet("lb_sd", "29,8 GB VRIJ");
      zet("lb_nodig", "28 KB"); zet("lb_reg_info", "KLAAR VOOR START · 5 PARAMETERS");
    },
    p_toon: () => { TOON.f.forEach((d, i) => zet("to_d" + i, String(d))); zet("to_noot", "A4"); zet("to_cent", "+0 CENT"); },
    p_stream: () => zet("sr_status", zender < 0 ? "KIES EEN ZENDER" : "SPEELT: " + (ID["sr_n" + zender]?.textContent || "")),
    p_dev: () => zet("dev_naam", "IN ONTWIKKELING"),
    p_soft: () => softToon(),
  };

  // ------------------------------------------------------------------ SOFTWARE (guest mode) and MODI
  // On the device row 5 and the SOFTWARE tiles write MODI.BIN from the micro-SD into the other flash slot and restart
  // into it (components/mars_gast). The demo shows the same progress, then the MODI start page, built like
  // firmware/gast/maak_modi.py, and per mode an overview page (the games themselves are not in the demo).
  const APPS = [{ titel: "MODI", uitleg: "SPELLEN · WACHTPOST · WACHTER · LAB", kleur: K.PE, klaar: false }];
  let gastBezig = false;
  function softToon(melding) {
    for (let i = 0; i < 6; i++) {
      const a = APPS[i];
      toonEl("so_k" + i, !!a);
      if (!a) continue;
      ID["so_k" + i].style.background = a.kleur;
      ID["so_k" + i].style.border = i === 0 ? "3px solid #ffffff" : "0";
      zet("so_n" + i, a.titel); zet("so_r" + i, a.klaar ? "KLAAR" : ""); zet("so_u" + i, a.uitleg);
    }
    zet("so_st", melding ?? (APPS[0].klaar ? "MODI STAAT AL IN HET GASTVAK: START IS DIRECT"
                                            : "MODI WORDT EERST GESCHREVEN (CA. 15 S), DAN START"));
  }
  function startModi() {
    if (gastBezig) return;
    toon("p_soft");
    gastBezig = true;
    const a = APPS[0], duur = a.klaar ? 0 : 3500, t0 = Date.now();
    toonEl("so_bar", true);
    const stap = () => {
      const f = duur ? Math.min(1, (Date.now() - t0) / duur) : 1;
      bar("so_bar", f * 100);
      softToon(f < 1 ? `SCHRIJVEN NAAR APP1 ... NIET UITZETTEN ${Math.round(f * 100)} %` : "HERSTARTEN IN MODI ...");
      if (f < 1) { setTimeout(stap, 80); return; }
      a.klaar = true;
      setTimeout(() => { gastBezig = false; toonEl("so_bar", false); toon("p_modi"); }, 800);
    };
    stap();
  }
  for (let i = 0; i < 6; i++) H["#so_k" + i] = () => { if (APPS[i]) startModi(); return false; };
  for (let i = 0; i < 6; i++) H["#wf_k" + i] = () => {
    const r = ID["wf_r" + i]?.textContent || "", nm = ID["wf_n" + i]?.textContent || "";
    zet("wf_st", /BEKEND/.test(r) ? `VERBINDEN MET ${nm} ... (IN DE DEMO NIET ECHT)` : /OPEN/.test(r)
      ? `VERBINDEN MET OPEN NETWERK ${nm} ... (IN DE DEMO NIET ECHT)` : /VERBONDEN/.test(r) ? "HIER ZIT M.A.R.S. NU OP"
      : "BEVEILIGD: KIES HET VIA HET HOTSPOT MARS14-INSTELLEN");
    return false;
  };
  H["p_soft|VER- NIEUWEN"] = () => softToon(`${APPS.length} PROGRAMMA IN /APPS OP DE MICRO-SD`);

  // MODI pages: same LCARS frame as maak_modi.py (elbow, side column, top bar)
  const ZW = 0x000000;
  const lbl = (tx, x, y, f, c, extra = {}) => ({ t: "label", tx, x, y, f, c, ...extra });
  const blok = (x, y, w, h, bg, r = 0) => ({ t: "obj", x, y, w, h, bg, r });
  const modiKader = (balk, titel, onder) => [
    blok(0, 0, 74, 58, 0xFF9900, 30), blok(0, 29, 74, 29, 0xFF9900), blok(40, 0, 34, 58, 0xFF9900),
    blok(74, 0, 24, 34, 0xFF9900), blok(74, 14, 48, 44, ZW, 18), blok(98, 0, 382, 14, balk),
    lbl(titel, -4, 9, "f44", 0xFF9900, { al: "TOP_RIGHT" }), lbl(onder, 128, 38, "f15", balk)];
  const MODI = [
    ["SPEL", "SPELLETJESBOX", ["10 SPELLEN: KANTELEN,", "SCHUDDEN, BLAZEN, ZINGEN"], 0xCC99CC,
     "Tien spellen met de bewegingssensor, het touchscreen, de microfoon en de warmtecamera. Menu 1: kantelen + " +
     "aanraken, menu 2 (MEER SPELLEN): schudden + zintuigen. Records blijven bewaard.",
     [["SONDE", "ROL NAAR DE MEETPUNTEN"], ["STROOMKANAAL", "BLIJF IN HET KANAAL"], ["REACTORBALANS", "NAALD IN HET GROEN"],
      ["SIGNAALJACHT", "TIK DE SIGNALEN WEG"], ["DOBBELBAK", "SCHUD: 1–6 STENEN"], ["ORAKEL", "JA/NEE-VRAAG, SCHUD"],
      ["ZWEEFSONDE", "BLAAS IN DE MICROFOON"], ["DUEL", "TWEE SPELERS, SNELSTE TIK"],
      ["WARMTEJACHT", "ZOEK IETS WARMS"], ["TOONTREFFER", "ZING DE TOON NA"]]],
    ["WACHT", "WACHTPOST", ["KLOK · WEKKER", "KUBUSTIMER · WEER"], 0xFFCC66,
     "Nachtkastje en bureauklok: grote LCARS-klok met binnenklimaat en weerverwachting uit de luchtdruk, een timer " +
     "die je instelt door M.A.R.S. op een zijkant te leggen, een wekker en grafieken van luchtdruk en CO₂.",
     [["KLOK", "DATUM · MAANFASE · CO₂ · ZON OP/ONDER"], ["KUBUSTIMER", "ZIJKANT OMLAAG = 5 / 10 / 25 MIN"],
      ["WEKKER", "ELKE DAG OF MA–VR · SCHUD = SLUIMER"], ["WEER", "LUCHTDRUK + CO₂ · 6 / 12 / 24 U"],
      ["NACHTSTAND", "23–7 U GEDIMD ROOD"], ["UURSLAG", "AAN / UIT"]]],
    ["WACHTER", "WACHTER", ["LASERSTRAAL · BEWEGING", "WARMTE · LOGBOEK"], 0xCC6666,
     "Bewaker voor een deur, tas of kamer: laserstraal over een doorgang (alarm of teller), beweging van M.A.R.S. " +
     "zelf of een warm lichaam voor de warmtecamera. Elke gebeurtenis komt met tijd in het logboek en op de kaart.",
     [["LASERSTRAAL", "ALARM OF PASSANTENTELLER"], ["BEWEGING", "IEMAND VERPLAATST M.A.R.S."],
      ["WARMTE", "WARM LICHAAM IN BEELD"], ["GELUID", "STIL / PIEP / SIRENE"], ["LOGBOEK", "LIJST + WACHTER.CSV"],
      ["PINCODE", "ONTGRENDELEN · PIN WIJZIGEN"]]],
    ["LAB", "LAB", ["DRAAIMETER · SLINGER", "KLAPMETER · KUNST"], 0x66CC66,
     "Proefjes met de sensoren: draaisnelheid, de slinger van Huygens (g uit de slingertijd), een klapmeter en het " +
     "warmtebeeld als kunstwerk in vijf paletten.",
     [["DRAAIMETER", "°/S · RPM · OMWENTELINGEN"], ["SLINGER", "SLINGERTIJD T EN g"], ["KLAPMETER", "DB · PIEK · KLAPPEN"],
      ["WARMTEPORTRET", "5 PALETTEN · BEWAAR ALS BMP"]]],
  ];
  function nieuwePagina(p) {
    const el = document.createElement("div");
    el.className = "pagina"; el.id = "pg_" + p.id;
    scherm.appendChild(el);
    PAG[p.id] = { el, p };
    p.w.forEach((w) => maak(w, el, p.id));
    const o = document.createElement("option"); o.value = p.id; o.textContent = p.titel; sel.appendChild(o);
  }
  const modiW = [...modiKader(0xCC99CC, "MODI", "KIES EEN MODUS"),
    { t: "button", x: 0, y: 62, w: 74, h: 90, bg: 0xCC99CC, pb: 0xFFFFFF,
      k: [lbl("GELUID\nAAN", -6, -4, "f15", ZW, { id: "md_geluid_t", ta: "RIGHT", al: "BOTTOM_RIGHT" })] },
    blok(0, 156, 74, 80, 0x9999FF), blok(0, 240, 74, 80, 0xFF9900)];
  MODI.forEach(([code, titel, uitleg, kl], i) => {
    modiW.push({ t: "button", id: "md_k" + i, x: 86 + (i % 2) * 200, y: 66 + Math.floor(i / 2) * 94, w: 190, h: 86, r: 22,
                 bg: kl, pb: 0xFFFFFF, nav: "p_modus_" + code.toLowerCase(),
                 k: [lbl(titel, 16, 6, "f24", ZW), lbl(uitleg[0], 16, -24, "f15", ZW, { al: "BOTTOM_LEFT", w: 166, lm: "CLIP" }),
                     lbl(uitleg[1], 16, -6, "f15", ZW, { al: "BOTTOM_LEFT", w: 166, lm: "CLIP" })] });
  });
  modiW.push({ t: "button", id: "md_terug", x: 86, y: 256, w: 390, h: 44, r: 22, bg: 0xCC6666, pb: 0xFFFFFF, nav: "p_hoofd",
               k: [lbl("TERUG NAAR M.A.R.S. 14", 0, 0, "f24", ZW, { al: "CENTER" })] });
  nieuwePagina({ id: "p_modi", titel: "MODI", status: "DEMO", w: modiW,
                 uitleg: "MODI is een apart programma (MODI.BIN) op de micro-SD: M.A.R.S. schrijft het in het tweede " +
                         "programmavak van het flashgeheugen en herstart erin. De vier modi wissel je hier direct. TERUG " +
                         "NAAR M.A.R.S. 14 (of uit- en aanzetten) brengt je terug, met alle instellingen. In de demo zie " +
                         "je per modus een overzicht; de spellen zelf draaien alleen op M.A.R.S." });
  let modiGeluid = true;
  H["#md_geluid_t"] = null;
  H["p_modi|GELUID AAN"] = H["p_modi|GELUID STIL"] = () => { modiGeluid = !modiGeluid; zet("md_geluid_t", modiGeluid ? "GELUID\nAAN" : "GELUID\nSTIL"); };
  MODI.forEach(([code, titel, , kl, uitleg, items]) => {
    const w = [...modiKader(kl, titel, "MODUS " + (MODI.findIndex((m) => m[0] === code) + 1)),
      { t: "button", x: 0, y: 0, w: 122, h: 58, bo: "TRANSP", nav: "p_modi" },   // the MODI corner: back to the choice
      blok(0, 62, 74, 90, kl), blok(0, 156, 74, 80, 0x9999FF), blok(0, 240, 74, 80, 0xFF9900)];
    const rijen = Math.ceil(items.length / 2), rh = Math.min(44, Math.floor(186 / rijen));
    items.forEach(([naam, wat], i) => {
      w.push({ t: "obj", x: 86 + (i % 2) * 200, y: 62 + Math.floor(i / 2) * rh, w: 190, h: rh - 4, r: 12, bg: kl,
               k: [lbl(naam, 10, rh < 40 ? 0 : 2, rh < 40 ? "f15" : "f18", ZW),
                   lbl(wat, 10, rh < 40 ? -1 : -3, "f12", ZW, { al: "BOTTOM_LEFT", w: 174, lm: "DOT" })] });
    });
    w.push({ t: "button", x: 86, y: 256, w: 390, h: 44, r: 22, bg: 0xCC6666, pb: 0xFFFFFF, nav: "p_modi",
             k: [lbl("TERUG", 0, 0, "f24", ZW, { al: "CENTER" })] });
    w.push(lbl("IN DE DEMO EEN OVERZICHT · SPEELBAAR OP M.A.R.S. 14", 90, 303, "f12", 0xFF9900));
    nieuwePagina({ id: "p_modus_" + code.toLowerCase(), titel: "MODI · " + titel, status: "DEMO", uitleg, w });
  });

  // ------------------------------------------------------------------ canvas helpers
  function doek(id) {
    const c = ID[id]; if (!c) return null;
    const x = c.getContext("2d"); x.textBaseline = "top"; return x;
  }
  function rond(x, a, b, w, h, r, kl) { x.fillStyle = kl; x.beginPath(); x.roundRect(a, b, w, h, r); x.fill(); }
  function tekst(x, t, a, b, px, kl, al = "left") { x.font = F(px); x.fillStyle = kl; x.textAlign = al; x.fillText(t, a, b); }
  const deg = (d) => d * Math.PI / 180;
  function ijzer(f) {   // "iron" thermal palette, f 0..1
    f = Math.max(0, Math.min(1, f));
    const st = [[0, 0, 0, 16], [0.18, 32, 0, 120], [0.38, 140, 0, 160], [0.55, 215, 40, 90], [0.7, 250, 110, 0],
                [0.85, 255, 190, 20], [1, 255, 255, 230]];
    for (let i = 1; i < st.length; i++) if (f <= st[i][0]) {
      const a = st[i - 1], b = st[i], t = (f - a[0]) / (b[0] - a[0]);
      return [a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t, a[3] + (b[3] - a[3]) * t];
    }
    return [255, 255, 230];
  }
  function lijnGrafiek(x, data, a, b, w, h, kl, lo, hi) {
    if (data.length < 2) return;
    if (lo === undefined) { lo = Math.min(...data); hi = Math.max(...data); if (hi - lo < 1e-6) { lo -= 1; hi += 1; } }
    x.strokeStyle = kl; x.lineWidth = 2; x.beginPath();
    data.forEach((v, i) => { const px = a + i * w / (data.length - 1), py = b + h - (v - lo) / (hi - lo) * h;
      i ? x.lineTo(px, py) : x.moveTo(px, py); });
    x.stroke();
  }

  // ------------------------------------------------------------------ instruments
  // 4.4 thermal: a hand in front of the camera, 32x24 sensor, bilinear to 256x192 ("iron")
  function warmteVeld(t) {
    const v = new Float32Array(32 * 24);
    for (let j = 0; j < 24; j++) for (let i = 0; i < 32; i++) {
      let T = S.temp - 1.5 + j * 0.06 + ruis(0.15);
      const hx = 9 + Math.sin(t / 2500) * 1.5, hy = 12;
      const palm = Math.hypot((i - hx) / 5.5, (j - hy) / 6);
      if (palm < 1) T = 33.2 + ruis(0.3) - palm * 1.2;
      for (let f = 0; f < 5; f++) {
        const fy = 5 + f * 3.6 + (f === 4 ? 2 : 0), lang = f === 4 ? 6 : 13 + (f === 1 || f === 2 ? 3 : 0);
        if (j > fy - 1.1 && j < fy + 1.1 && i > hx && i < hx + lang) T = Math.max(T, 31.5 + ruis(0.3) - (i - hx) / lang * 1.6);
      }
      v[j * 32 + i] = T;
    }
    return v;
  }
  let wbLaatst = 0, wbVeld = null;
  function tekenWb(nu) {
    if (nu - wbLaatst < 480 && wbVeld) return; wbLaatst = nu;
    wbVeld = warmteVeld(nu);
    const x = doek("wb_canvas"); if (!x) return;
    let lo = Infinity, hi = -Infinity; wbVeld.forEach((T) => { lo = Math.min(lo, T); hi = Math.max(hi, T); });
    const img = x.createImageData(256, 192);
    for (let py = 0; py < 192; py++) for (let px = 0; px < 256; px++) {
      let sx = px / 8 - 0.5, sy = py / 8 - 0.5;
      if (WB.spiegel) sx = 31 - sx;
      if (!WB.flip) sy = 23 - sy;
      const i0 = Math.max(0, Math.min(31, Math.floor(sx))), j0 = Math.max(0, Math.min(23, Math.floor(sy)));
      const i1 = Math.min(31, i0 + 1), j1 = Math.min(23, j0 + 1), fx = Math.max(0, Math.min(1, sx - i0)), fy = Math.max(0, Math.min(1, sy - j0));
      const T = (wbVeld[j0 * 32 + i0] * (1 - fx) + wbVeld[j0 * 32 + i1] * fx) * (1 - fy) + (wbVeld[j1 * 32 + i0] * (1 - fx) + wbVeld[j1 * 32 + i1] * fx) * fy;
      const [r, g, b] = ijzer((T - lo) / (hi - lo)), k = (py * 256 + px) * 4;
      img.data[k] = r; img.data[k + 1] = g; img.data[k + 2] = b; img.data[k + 3] = 255;
    }
    x.putImageData(img, 0, 0);
    x.strokeStyle = "#ffffff"; x.lineWidth = 2; x.beginPath(); x.moveTo(120, 96); x.lineTo(136, 96); x.moveTo(128, 88); x.lineTo(128, 104); x.stroke();
    const s = doek("wb_schaal");
    if (s) for (let py = 0; py < 192; py++) { const [r, g, b] = ijzer(1 - py / 191); s.fillStyle = `rgb(${r},${g},${b})`; s.fillRect(0, py, 12, 1); }
    const mid = wbVeld[12 * 32 + 16];
    zet("wb_hi", komma(hi, 1) + "°"); zet("wb_lo", komma(lo, 1) + "°"); zet("wb_mid", komma(mid, 1));
    zet("wb_max", komma(hi, 1)); zet("wb_min", komma(lo, 1)); zet("wb_fps", "2,0");
    zet("wb_status", `MLX90640 · 32 X 24 · SENSOR ${komma(S.temp + 3.4, 1)} °C · ${WB.spiegel ? "GESPIEGELD " : ""}${WB.flip ? "OMGEDRAAID" : ""}`);
  }

  // 4.5 condensation: a wall with a cold corner; below the dew point = blue hatch
  function tekenCond(nu) {
    const x = doek("cd_canvas"); if (!x) return;
    const dp = dauw(M.temp, M.rv), img = x.createImageData(256, 192);
    let koud = Infinity;
    for (let py = 0; py < 192; py++) for (let px = 0; px < 256; px++) {
      const hoek = Math.hypot(px / 256, (191 - py) / 192);
      const T = S.temp - 4.5 * Math.exp(-hoek * 3.2) - 1.2 + Math.sin(px / 30 + nu / 3000) * 0.08;
      koud = Math.min(koud, T);
      let [r, g, b] = ijzer((T - (S.temp - 6.5)) / 6.5 * 0.85);
      if (T < dp + 1.5 && (px + py) % 6 < 2) { r = 80; g = 160; b = 255; }
      const k = (py * 256 + px) * 4; img.data[k] = r; img.data[k + 1] = g; img.data[k + 2] = b; img.data[k + 3] = 255;
    }
    x.putImageData(img, 0, 0);
    zet("cd_dp", komma(dp, 1)); zet("cd_lucht", `LUCHT ${komma(M.temp, 1)} °C · ${Math.round(M.rv)} %`);
    zet("cd_koud", komma(koud, 1)); const marge = koud - dp;
    zet("cd_marge", marge < 1.5 ? `RISICO: KOUDSTE PLEK ${komma(marge, 1)} °C BOVEN DAUWPUNT` : `VEILIG: ${komma(marge, 1)} °C MARGE`);
    kleur("cd_marge", marge < 1.5 ? K.OR : K.GR);
  }

  // 4.12 compass: rotating card, fixed lubber line
  function tekenKompas() {
    const x = doek("ko_canvas"); if (!x) return;
    const CX = 110, CY = 124, R = 104, h = M.koers;
    x.clearRect(0, 0, 222, 240);
    x.fillStyle = "#14394a"; x.beginPath(); x.arc(CX, CY, R, 0, 7); x.fill();
    x.strokeStyle = K.OR; x.lineWidth = 3; x.beginPath(); x.arc(CX, CY, R, 0, 7); x.stroke();
    for (let g = 0; g < 360; g += 5) {
      const a = deg(g - h - 90), len = g % 30 === 0 ? 14 : g % 10 === 0 ? 9 : 5;
      x.strokeStyle = g % 30 === 0 ? K.PE : "#6a8a9a"; x.lineWidth = g % 30 === 0 ? 2 : 1;
      x.beginPath(); x.moveTo(CX + (R - 3 - len) * Math.cos(a), CY + (R - 3 - len) * Math.sin(a));
      x.lineTo(CX + (R - 3) * Math.cos(a), CY + (R - 3) * Math.sin(a)); x.stroke();
    }
    x.textBaseline = "middle";
    ["N", "O", "Z", "W"].forEach((n, i) => { const a = deg(i * 90 - h - 90);
      tekst(x, n, CX + 72 * Math.cos(a), CY + 72 * Math.sin(a) - 1, 30, i === 0 ? "#ff8888" : "#ffffff", "center"); });
    ["NO", "ZO", "ZW", "NW"].forEach((n, i) => { const a = deg(45 + i * 90 - h - 90);
      tekst(x, n, CX + 76 * Math.cos(a), CY + 76 * Math.sin(a), 15, "#a8c8d8", "center"); });
    for (let g = 30; g < 360; g += 30) if (g % 90) { const a = deg(g - h - 90);
      tekst(x, String(g / 10), CX + 50 * Math.cos(a), CY + 50 * Math.sin(a), 15, "#7fb3c4", "center"); }
    x.textBaseline = "top";
    const an = deg(-h - 90);
    x.fillStyle = "#ff9999"; x.beginPath(); x.moveTo(CX + 64 * Math.cos(an), CY + 64 * Math.sin(an));
    x.lineTo(CX + 9 * Math.cos(an + 1.57), CY + 9 * Math.sin(an + 1.57)); x.lineTo(CX + 9 * Math.cos(an - 1.57), CY + 9 * Math.sin(an - 1.57)); x.fill();
    x.fillStyle = "#3399bb"; x.beginPath(); x.moveTo(CX - 64 * Math.cos(an), CY - 64 * Math.sin(an));
    x.lineTo(CX + 9 * Math.cos(an + 1.57), CY + 9 * Math.sin(an + 1.57)); x.lineTo(CX + 9 * Math.cos(an - 1.57), CY + 9 * Math.sin(an - 1.57)); x.fill();
    x.fillStyle = K.GEEL; x.beginPath(); x.arc(CX, CY, 6, 0, 7); x.fill();
    x.fillStyle = K.OR; x.beginPath(); x.moveTo(CX - 9, 2); x.lineTo(CX + 9, 2); x.lineTo(CX, 16); x.fill();
    x.fillRect(CX - 1, 18, 3, 18);
    if (KO.doel >= 0) { const a = deg(KO.doel - h - 90); x.fillStyle = K.BL; x.beginPath(); x.arc(CX + (R - 10) * Math.cos(a), CY + (R - 10) * Math.sin(a), 6, 0, 7); x.fill(); }
    const W16 = ["N", "NNO", "NO", "ONO", "O", "OZO", "ZO", "ZZO", "Z", "ZZW", "ZW", "WZW", "W", "WNW", "NW", "NNW"];
    zet("ko_graad", Math.round(h) % 360 + "°"); zet("ko_wind", W16[Math.round(h / 22.5) % 16]); zet("ko_veld", komma(19.1 + ruis(0.2), 1));
    if (KO.kal) { KO.kal = Math.min(6, KO.kal + 0.03); zet("ko_cal", `DRAAI LANGZAAM: ELKE KANT 1X OMHOOG · ${Math.floor(KO.kal)}/6`); kleur("ko_cal", K.OR); bar("ko_bar", KO.kal / 6 * 100);
      if (KO.kal >= 6) { KO.kal = 0; } }
    else { zet("ko_cal", "GEKALIBREERD"); kleur("ko_cal", K.GR); bar("ko_bar", 100); }
    if (KO.doel < 0) zet("ko_doel_l", "DOEL: TIK DOEL VAST");
    else { const dif = ((KO.doel - h + 540) % 360) - 180;
      zet("ko_doel_l", Math.abs(dif) < 3 ? `DOEL ${KO.doel}° · OP KOERS` : `DOEL ${KO.doel}° · ${Math.round(Math.abs(dif))}° ${dif > 0 ? "RECHTS" : "LINKS"}`); }
    ZIJ("p_kompas", 1, KO.doel < 0 ? "DOEL\nVAST" : "DOEL\nWIS");
  }

  // 4.3 laser
  let laLaatst = 0;
  function tekenLaser(nu) {
    const x = doek("la_canvas"); if (!x) return;
    const W = 392, BY = 42, X0L = 30, X1L = 380, PX = (X1L - X0L) / 4000;
    let mm = Math.max(0, M.afst * 1000);
    if (LA.achter) mm += 148;
    if (!LA.houd && nu - laLaatst > 200) { laLaatst = nu; push(hist.afst, mm, 50); LA.mn = Math.min(LA.mn, mm); LA.mx = Math.max(LA.mx, mm); }
    const toonMm = LA.houd ? hist.afst[hist.afst.length - 1] ?? mm : mm;
    x.clearRect(0, 0, W, 206);   // 392 x 206 as on the device: side view, readout 94..160, mode panel 162..206
    rond(x, 0, 0, W, 96, 6, "#0b1a24");
    for (let i = 0; i <= 8; i++) { const px = X0L + i * 500 * PX; x.strokeStyle = i % 2 ? K.GRIJS : K.PE; x.lineWidth = 1;
      x.beginPath(); x.moveTo(px, 84); x.lineTo(px, i % 2 ? 88 : 92); x.stroke();
      if (i % 2 === 0 && i > 0) tekst(x, `${i / 2} M`, px - 4, 76, 12, K.GRIJS, "right"); }
    rond(x, 2, 26, 24, 32, 6, K.OR); x.fillStyle = "#000"; x.beginPath(); x.arc(24, BY, 5, 0, 7); x.fill();
    x.fillStyle = K.RD; x.beginPath(); x.arc(24, BY, 3, 0, 7); x.fill();
    const tx = X0L + Math.min(toonMm, 4000) * PX, half = Math.min(46, (tx - X0L) * (LA.smal ? 0.13 : 0.24));
    x.fillStyle = "rgba(153,153,255,.16)"; x.beginPath(); x.moveTo(X0L - 4, BY); x.lineTo(tx, BY - half); x.lineTo(tx, BY + half); x.fill();
    x.strokeStyle = "rgba(153,153,255,.5)"; x.beginPath(); x.moveTo(X0L - 4, BY); x.lineTo(tx, BY - half); x.moveTo(X0L - 4, BY); x.lineTo(tx, BY + half); x.stroke();
    rond(x, tx, BY - half - 6, 5, 2 * half + 12, 2, K.GR);
    tekst(x, `VLEK Ø ${Math.round(toonMm * (LA.smal ? 0.26 : 0.48) / 10)} CM`, tx > 140 ? tx - 8 : tx + 10, 2, 12, K.PE, tx > 140 ? "right" : "left");
    if (!LA.houd) { const f = (nu / 40) % 24; x.strokeStyle = K.RD; x.beginPath(); x.moveTo(X0L - 4, BY); x.lineTo(tx, BY); x.stroke();
      x.fillStyle = K.RD; for (let px = X0L + f; px < tx; px += 24) { x.beginPath(); x.arc(px, BY, 2, 0, 7); x.fill(); } }
    const kref = LA.achter ? K.GEEL : K.RD;
    rond(x, LA.achter ? 0 : 25, 22, 3, 40, 1, kref); rond(x, 0, 66, 96, 20, 10, kref);
    tekst(x, LA.achter ? "VANAF ACHTER" : "VANAF VOOR", 48, 69, 12, "#000", "center");
    const gem = LA.precies === 2, v = gem ? hist.afst.slice(-25).reduce((a, b) => a + b, 0) / Math.max(1, hist.afst.slice(-25).length) : toonMm;
    tekst(x, komma(v / 1000, 3), 200, 94, 44, LA.houd ? K.PE : gem ? K.GR : K.BL, "right");
    tekst(x, "M", 204, 118, 24, K.BL);
    tekst(x, gem ? `GEMIDDELD 25X · ± 1 MM` : `${Math.round(v)} MM · VANAF ${LA.achter ? "ACHTER" : "VOOR"}`, 200, 142, 15, LA.achter && !gem ? K.GEEL : "#bbbbcc", "right");
    tekst(x, "STIL", 250, 96, 18, K.GR);
    tekst(x, LA.houd ? "VASTGEHOUDEN" : "GELDIGE METING", 250, 133, 12, LA.houd ? K.PE : K.GR);
    tekst(x, `SIGNAAL ${Math.round(9000 / (M.afst + 0.3))} · OMGEVING ${Math.round(S.lux / 6)}`, 250, 146, 12, K.GRIJS);
    rond(x, 0, 162, W, 44, 8, K.PANEEL);
    if (LA.modus === 0) {
      tekst(x, "AFSTAND · 10 S", 8, 163, 12, K.OR);
      if (isFinite(LA.mn)) tekst(x, `MIN ${komma(LA.mn / 1000, 3)} · MAX ${komma(LA.mx / 1000, 3)} M`, 386, 163, 12, K.LI, "right");
      lijnGrafiek(x, hist.afst, 8, 178, W - 16, 24, K.BL);
    } else {
      // measurement slots as on the device (78 x 38), the result on the right
      const namen = LA.modus === 3 ? ["SCHUIN", "RECHT"] : ["LENGTE", "BREEDTE", "HOOGTE"].slice(0, LA.modus === 2 ? 3 : 2);
      namen.forEach((n, i) => {
        const sx = 8 + i * 84, klaar = i < LA.n;
        rond(x, sx, 165, 78, 38, 8, klaar ? "#2a2a38" : "#10141c");
        if (i === LA.n) { x.strokeStyle = K.OR; x.lineWidth = 2; x.beginPath(); x.roundRect(sx + 1, 166, 76, 36, 8); x.stroke(); }
        tekst(x, n, sx + 39, 166, 12, i === LA.n ? K.OR : K.PE, "center");
        if (klaar) tekst(x, komma(M.afst * (1 + i * 0.3), 3), sx + 39, 180, 18, "#ffffff", "center");
      });
      if (LA.n >= namen.length) tekst(x, "TIK MEET VOOR OPNIEUW", W - 6, 191, 12, K.GRIJS, "right");
      else { tekst(x, `MIK OP DE ${namen[LA.n]}`, W - 6, 166, 15, K.PE, "right"); tekst(x, "EN TIK MEET", W - 6, 184, 15, K.OR, "right"); }
    }
  }

  // 4.14 CO2 gauge
  function tekenCo2() {
    const x = doek("co2_canvas"); if (!x) return;
    x.clearRect(0, 0, 392, 252);
    const CX = 120, CY = 132, R = 92, a0 = 135, a1 = 405, ppm = M.co2;
    const hoek = (v) => deg(a0 + (Math.max(400, Math.min(2400, v)) - 400) / 2000 * (a1 - a0));
    [[400, 800, K.GR], [800, 1200, "#ccdd44"], [1200, 2000, K.OR], [2000, 2400, K.RD]].forEach(([a, b, kl]) => {
      x.strokeStyle = kl; x.lineWidth = 12; x.beginPath(); x.arc(CX, CY, R, hoek(a), hoek(b)); x.stroke(); });
    for (let v = 400; v <= 2400; v += 100) { const a = hoek(v), l = v % 400 === 0 ? 12 : 6; x.strokeStyle = "#8899aa"; x.lineWidth = 2;
      x.beginPath(); x.moveTo(CX + (R + 10) * Math.cos(a), CY + (R + 10) * Math.sin(a)); x.lineTo(CX + (R + 10 + l) * Math.cos(a), CY + (R + 10 + l) * Math.sin(a)); x.stroke(); }
    [[400, "400"], [1200, "1200"], [2000, "2000"]].forEach(([v, t]) => { const a = hoek(v);
      tekst(x, t, CX + (R + 34) * Math.cos(a), CY + (R + 34) * Math.sin(a) - 7, 15, "#7fb3c4", "center"); });
    const a = hoek(ppm); x.fillStyle = "#ffffff"; x.strokeStyle = "#5aa0ff"; x.lineWidth = 3;
    x.beginPath(); x.arc(CX + R * Math.cos(a), CY + R * Math.sin(a), 8, 0, 7); x.fill(); x.stroke();
    const [zone, kl, adv] = ppm < 800 ? ["FRIS", K.GR, "LUCHT IS GOED"] : ppm < 1200 ? ["MATIG", "#ccdd44", "VENTILEREN AANBEVOLEN"] :
      ppm < 2000 ? ["SLECHT", K.OR, "VENTILEER NU"] : ["ZEER SLECHT", K.RD, "VENTILEER DIRECT"];
    tekst(x, String(Math.round(ppm)), CX, CY - 34, 44, "#ffffaa", "center"); tekst(x, "PPM CO2", CX, CY + 14, 15, "#ffffff", "center");
    tekst(x, zone, CX, CY + 36, 24, kl, "center");
    tekst(x, zone, 250, 6, 30, kl); tekst(x, adv, 250, 42, 15, "#ffffff");
    const tr = hist.co2.length > 10 ? (hist.co2[hist.co2.length - 1] - hist.co2[0]) / hist.co2.length * 300 : 0;
    tekst(x, hist.co2.length > 10 ? `${tr >= 0 ? "STIJGT" : "DAALT"} ${Math.abs(Math.round(tr))} PPM/MIN` : "TREND VOLGT", 250, 66, 15, K.BL);
    rond(x, 246, 130, 146, 116, 10, "#173f52"); tekst(x, "LAATSTE UUR", 254, 136, 12, "#ffffff");
    lijnGrafiek(x, hist.co2, 254, 160, 130, 76, "#ccdd44", 400, Math.max(1200, ...hist.co2));
  }

  // 4.13 light & spectrum
  function spectrum(nm) {
    const T = S.kelvin, c2 = 1.4388e7;
    const planck = (l) => 1 / (l ** 5 * (Math.exp(c2 / (l * T)) - 1));
    let v = planck(nm) / planck(2.898e6 / T > 700 ? 700 : Math.max(400, 2.898e6 / T));
    if (T < 4500) v = 0.25 * Math.exp(-(((nm - 450) / 14) ** 2)) + 0.9 * Math.exp(-(((nm - 600) / 75) ** 2));
    return Math.max(0, v);
  }
  function regenboog(nm) {
    const t = (nm - 400) / 300; const h = 270 - t * 270; return `hsl(${h},100%,${t > 0.85 ? 45 : 52}%)`;
  }
  function tekenSpectrum(nu) {
    const x = doek("sp_canvas"); if (!x) return;
    x.clearRect(0, 0, 392, 206);   // 392 x 206 as on the device (IJK − / IJK + are pills below)
    const lux = M.lux * (LI.led ? 1.6 : 1);
    tekst(x, `≈ ${Math.round(lux)} LUX`, 4, 0, 30, K.OR); tekst(x, `≈ ${S.kelvin} K`, 220, 4, 24, "#ffffff", "center");
    const kl = S.kelvin < 3500 ? "#ffcfa0" : S.kelvin < 5000 ? "#fff0dd" : "#dfe8ff";
    x.fillStyle = kl; x.beginPath(); x.arc(368, 18, 15, 0, 7); x.fill();
    const X0 = 8, Y0 = 44, B = 330, Hh = 102;
    rond(x, X0, Y0, B, Hh, 6, "#0f2238"); rond(x, X0 + B + 8, Y0, 44, Hh, 6, "#0f2238");
    let piek = 400, pv = 0;
    const pts = []; for (let nm = 400; nm <= 700; nm += 3) { const v = spectrum(nm) * (lux > 2 ? 1 : 0); pts.push([nm, v]); if (v > pv) { pv = v; piek = nm; } }
    const max = Math.max(...pts.map((p) => p[1]), 1e-9);
    pts.forEach(([nm, v], i) => { if (!i) return; const xa = X0 + (pts[i - 1][0] - 400) / 300 * B, xb = X0 + (nm - 400) / 300 * B;
      const h = v / max * (Hh - 26); x.fillStyle = regenboog(nm); x.fillRect(xa, Y0 + Hh - h, xb - xa + 1, h); });
    x.strokeStyle = "#ffffff"; x.lineWidth = 2; x.beginPath();
    pts.forEach(([nm, v], i) => { const px = X0 + (nm - 400) / 300 * B, py = Y0 + Hh - v / max * (Hh - 26); i ? x.lineTo(px, py) : x.moveTo(px, py); }); x.stroke();
    tekst(x, `PIEK ${piek} NM`, X0 + (piek - 400) / 300 * B, Y0 + 4, 12, "#ffffff", "center");
    const nir = S.kelvin < 4500 ? 0.12 : 0.5; x.fillStyle = "#552233"; x.fillRect(X0 + B + 14, Y0 + Hh - nir * 90, 32, nir * 90);
    [400, 450, 500, 550, 600, 650, 700].forEach((nm) => tekst(x, String(nm), X0 + (nm - 400) / 300 * B, Y0 + Hh + 4, 12, K.BL, "center"));
    tekst(x, "NIR", X0 + B + 30, Y0 + Hh + 4, 12, K.BL, "center");
    const g = x.createLinearGradient(40, 0, 340, 0); g.addColorStop(0, "#ff8a2a"); g.addColorStop(0.45, "#ffe8d0"); g.addColorStop(1, "#66ddff");
    x.fillStyle = g; x.fillRect(40, 176, 300, 8); tekst(x, "WARM", 4, 174, 12, K.OR); tekst(x, "KOEL", 388, 174, 12, K.BL, "right");
    const mk = 40 + (S.kelvin - 2000) / 6500 * 300; x.fillStyle = "#ffffff"; x.beginPath(); x.moveTo(mk - 5, 166); x.lineTo(mk + 5, 166); x.lineTo(mk, 174); x.fill();
    tekst(x, `LICHT ${Math.round(lux / 40)} % · IR ${Math.round(nir * 8)} % · FLIKKER ${LI.flikker ? "METEN ..." : "100 HZ: GEEN"}`, 4, 190, 12, K.PE);
  }

  // 4.1 spirit level (2D bubble), 4.2 angle, 4.8 vibration
  function tekenWaterpas() {
    const x = doek("wp_canvas"); if (!x) return;
    x.clearRect(0, 0, 392, 252);
    const CX = 126, CY = 126, R = 112;
    x.fillStyle = "#1d3a1d"; x.beginPath(); x.arc(CX, CY, R, 0, 7); x.fill();
    x.strokeStyle = K.GR; x.lineWidth = 2; [R, 60, 20].forEach((r) => { x.beginPath(); x.arc(CX, CY, r, 0, 7); x.stroke(); });
    x.beginPath(); x.moveTo(CX - R, CY); x.lineTo(CX + R, CY); x.moveTo(CX, CY - R); x.lineTo(CX, CY + R); x.stroke();
    const bx = CX + Math.max(-1, Math.min(1, S.tx / 10)) * (R - 18), by = CY + Math.max(-1, Math.min(1, S.ty / 10)) * (R - 18);
    const vlak = Math.hypot(S.tx, S.ty) < 0.4;
    x.fillStyle = vlak ? "#b6ff7a" : "#e8ff9a"; x.beginPath(); x.arc(bx, by, 16, 0, 7); x.fill();
    x.fillStyle = "rgba(255,255,255,.6)"; x.beginPath(); x.arc(bx - 5, by - 5, 5, 0, 7); x.fill();
    tekst(x, vlak ? "WATERPAS" : "SCHEEF", 262, 20, 30, vlak ? K.GR : K.OR);
    tekst(x, `LINKS/RECHTS ${komma(S.tx, 1)}°`, 262, 70, 18, K.PE); tekst(x, `VOOR/ACHTER ${komma(S.ty, 1)}°`, 262, 96, 18, K.PE);
    tekst(x, "BEWEEG DE MUIS", 262, 200, 12, K.GRIJS); tekst(x, "OF KANTEL JE TELEFOON", 262, 214, 12, K.GRIJS);
  }
  function tekenHoek() {
    const x = doek("hk_canvas"); if (!x) return;
    x.clearRect(0, 0, 392, 252);
    const CX = 196, CY = 220, R = 170, a = S.tx * 4.5;
    x.strokeStyle = K.PE; x.lineWidth = 3; x.beginPath(); x.arc(CX, CY, R, Math.PI, 0); x.stroke();
    for (let g = 0; g <= 180; g += 5) { const r = deg(180 + g), l = g % 30 === 0 ? 16 : g % 10 === 0 ? 10 : 5;
      x.strokeStyle = g % 30 === 0 ? K.PE : K.GRIJS; x.lineWidth = 1.5; x.beginPath();
      x.moveTo(CX + R * Math.cos(r), CY + R * Math.sin(r)); x.lineTo(CX + (R - l) * Math.cos(r), CY + (R - l) * Math.sin(r)); x.stroke();
      if (g % 30 === 0) tekst(x, String(Math.abs(g - 90)), CX + (R - 30) * Math.cos(r), CY + (R - 30) * Math.sin(r) - 7, 15, K.PE, "center"); }
    const r = deg(-90 + a); x.strokeStyle = K.OR; x.lineWidth = 4; x.beginPath(); x.moveTo(CX, CY); x.lineTo(CX + (R - 6) * Math.cos(r), CY + (R - 6) * Math.sin(r)); x.stroke();
    x.fillStyle = K.OR; x.beginPath(); x.arc(CX, CY, 8, 0, 7); x.fill();
    tekst(x, `${komma(Math.abs(a), 1)}°`, CX, CY - 80, 44, "#ffffff", "center");
    tekst(x, a > 0.2 ? "RECHTS OMHOOG" : a < -0.2 ? "LINKS OMHOOG" : "WATERPAS", CX, CY - 30, 15, K.LI, "center");
  }
  // ---- port of the Doek helpers (mars_teken.h): text in a box (x, y, width) with LVGL-style alignment
  const D2 = {
    rect(x, a, b, w, h, k, r = 0, opa = 1) { x.globalAlpha = opa; rond(x, a, b, w, h, r, typeof k === "number" ? hex(k) : k); x.globalAlpha = 1; },
    lijn(x, x1, y1, x2, y2, k, w = 2, r = false) { x.strokeStyle = typeof k === "number" ? hex(k) : k; x.lineWidth = w; x.lineCap = r ? "round" : "butt";
      x.beginPath(); x.moveTo(x1, y1); x.lineTo(x2, y2); x.stroke(); x.lineCap = "butt"; },
    cirkel(x, cx, cy, r, k) { x.fillStyle = typeof k === "number" ? hex(k) : k; x.beginPath(); x.arc(cx, cy, r, 0, 7); x.fill(); },
    ring(x, cx, cy, r, k, bw) { x.strokeStyle = typeof k === "number" ? hex(k) : k; x.lineWidth = bw; x.beginPath(); x.arc(cx, cy, r - bw / 2, 0, 7); x.stroke(); },
    drie(x, a, b, c, d, e, f, k, opa = 1) { x.globalAlpha = opa; x.fillStyle = typeof k === "number" ? hex(k) : k; x.beginPath(); x.moveTo(a, b); x.lineTo(c, d); x.lineTo(e, f); x.fill(); x.globalAlpha = 1; },
    straal(x, cx, cy, r0, r1, a, k, w = 2, r = false) { const t = deg(a); D2.lijn(x, cx + r0 * Math.cos(t), cy + r0 * Math.sin(t), cx + r1 * Math.cos(t), cy + r1 * Math.sin(t), k, w, r); },
    tekst(x, a, b, w, t, px, k, al = "left") { x.font = F(px); x.fillStyle = typeof k === "number" ? hex(k) : k; x.textAlign = al; x.textBaseline = "top";
      x.fillText(t, al === "right" ? a + w : al === "center" ? a + w / 2 : a, b); },
    midden(x, cx, cy, t, px, k) { x.font = F(px); x.fillStyle = typeof k === "number" ? hex(k) : k; x.textAlign = "center"; x.textBaseline = "middle"; x.fillText(t, cx, cy); x.textBaseline = "top"; },
  };
  const CK = { OR: 0xFF9900, PE: 0xFFCC99, LI: 0xCC99CC, BL: 0x9999FF, RD: 0xCC6666, ZW: 0x000000, PANEEL: 0x1C1C26,
               GROEN: 0x66CC66, GRIJS: 0x555566, WIT: 0xFFFFFF, DONKER: 0x2A2A38 };

  // 4.8 vibration: three axis strips (X / Y / Z, 50 samples/s, 5.4 s), RMS + frequency per axis, isometric 3D box
  const TR3_N = 270, AS_K = [0xFF7744, 0x66CC66, 0x7799FF], AS_N = ["X", "Y", "Z"];
  const TR = { buf: [new Float32Array(TR3_N), new Float32Array(TR3_N), new Float32Array(TR3_N)], kop: 0, som: [0, 0, 0], n: 0,
               rms: [0, 0, 0], piek: 0, kruis: [0, 0, 0], hz: [0, 0, 0], vorig: [0, 0, 0], t: 0, laatst: 0 };
  H["p_tril|WIS PIEK"] = () => { TR.piek = 0; };
  function trilMeet(nu) {
    if (!TR.laatst) TR.laatst = nu;
    while (TR.laatst < nu) {                     // 50 samples per second
      TR.laatst += 20; TR.t += 0.02;
      const a = Math.min(1, S.beweeg / 30);
      const v = [0.0009 * ruis(1) + a * 0.08 * Math.sin(TR.t * 2 * Math.PI * 12) * (0.7 + ruis(0.3)),
                 0.0009 * ruis(1) + a * 0.05 * Math.sin(TR.t * 2 * Math.PI * 7 + 1) * (0.7 + ruis(0.3)),
                 0.0012 * ruis(1) + a * 0.02 * Math.sin(TR.t * 2 * Math.PI * 25) * (0.7 + ruis(0.3))];
      for (let i = 0; i < 3; i++) {
        const d = v[i]; TR.buf[i][TR.kop] = d; TR.som[i] += d * d;
        if ((d > 0) !== (TR.vorig[i] > 0)) TR.kruis[i]++;
        TR.vorig[i] = d; TR.piek = Math.max(TR.piek, Math.abs(d));
      }
      TR.kop = (TR.kop + 1) % TR3_N;
      if (++TR.n >= 25) { for (let i = 0; i < 3; i++) { TR.rms[i] = Math.sqrt(TR.som[i] / TR.n); TR.hz[i] = TR.kruis[i] / 2 / 0.5; TR.som[i] = 0; TR.kruis[i] = 0; } TR.n = 0; }
    }
  }
  function tekenTril(nu) {
    trilMeet(nu);
    const x = doek("tr_canvas"); if (!x) return;
    const GW = 272, SH = 82, RX = GW + 8, st = [0.002, 0.005, 0.01, 0.02, 0.05, 0.1, 0.2, 0.5, 1, 2, 4];
    x.clearRect(0, 0, 392, 252);
    for (let i = 0; i < 3; i++) {
      const y0 = i * (SH + 2);
      D2.rect(x, 0, y0, GW, SH, CK.PANEEL, 6); D2.lijn(x, 18, y0 + SH / 2, GW - 2, y0 + SH / 2, CK.DONKER, 1);
      D2.rect(x, 0, y0, 16, SH, AS_K[i], 6); D2.tekst(x, 0, y0 + SH / 2 - 9, 16, AS_N[i], 15, CK.ZW, "center");
      let m = 0.002; for (let j = 0; j < TR3_N; j++) m = Math.max(m, Math.abs(TR.buf[i][j]));
      const sc = st.find((v) => m <= v) ?? 4;
      D2.tekst(x, GW - 70, y0 + 2, 66, `±${String(sc).replace(".", ",")} G`, 12, CK.GRIJS, "right");
      D2.tekst(x, 22, y0 + 2, 80, komma(TR.rms[i], 3), 15, AS_K[i]);
      if (TR.rms[i] > 0.003 && TR.hz[i] > 0.4) D2.tekst(x, 22, y0 + SH - 18, 80, `≈${Math.round(TR.hz[i])} HZ`, 12, CK.PE);
      // trace: oldest left, newest right
      const mid = y0 + SH / 2, half = SH / 2 - 4, kl = hex(AS_K[i]);
      x.strokeStyle = kl; x.lineWidth = 1; x.beginPath();
      for (let j = 0; j < GW - 20; j++) {
        const idx = (TR.kop + TR3_N - (GW - 20) + j) % TR3_N, v = TR.buf[i][idx] / sc;
        const y = mid - Math.max(-1, Math.min(1, v)) * half; j ? x.lineTo(18 + j, y) : x.moveTo(18 + j, y);
      }
      x.stroke();
    }
    // isometric 3D box, sides proportional to RMS (log scale)
    const ox = RX + 56, oy = 128, L = 46, lg = (v) => (v <= 0.001 ? 0 : Math.min(1, (Math.log10(v) + 3) / 3));
    const lx = lg(TR.rms[0]) * L, ly = lg(TR.rms[1]) * L, lz = lg(TR.rms[2]) * L, c30 = 0.866, s30 = 0.5;
    const xv = [c30, s30], yv = [-c30, s30], zv = [0, -1];
    [xv, yv, zv].forEach((v, i) => { D2.lijn(x, ox, oy, ox + v[0] * L, oy + v[1] * L, CK.DONKER, 2);
      D2.tekst(x, ox + v[0] * (L + 10) - 8, oy + v[1] * (L + 10) - 9, 16, AS_N[i], 15, AS_K[i], "center"); });
    const P = (a, b, c) => [ox + a * xv[0] + b * yv[0] + c * zv[0], oy + a * xv[1] + b * yv[1] + c * zv[1]];
    const pts = []; for (let i = 0; i < 8; i++) pts.push(P(i & 1 ? lx : 0, i & 2 ? ly : 0, i & 4 ? lz : 0));
    const tot = Math.hypot(...TR.rms);
    const kk = tot < 0.005 ? CK.GROEN : tot < 0.02 ? 0x99DD66 : tot < 0.1 ? CK.OR : CK.RD;
    D2.drie(x, ...pts[4], ...pts[5], ...pts[7], kk, 0.27); D2.drie(x, ...pts[4], ...pts[6], ...pts[7], kk, 0.27);
    [[0, 1], [0, 2], [1, 3], [2, 3], [4, 5], [4, 6], [5, 7], [6, 7], [0, 4], [1, 5], [2, 6], [3, 7]].forEach(([a, b]) => D2.lijn(x, ...pts[a], ...pts[b], kk, 2));
    const maxi = TR.rms[0] >= TR.rms[1] && TR.rms[0] >= TR.rms[2] ? 0 : TR.rms[1] >= TR.rms[2] ? 1 : 2;
    D2.tekst(x, RX, 0, 112, "3D-TRILLING", 12, CK.PE);
    D2.tekst(x, RX, 172, 112, `${komma(tot, 3)} G`, 24, kk);
    const niv = tot < 0.005 ? "STIL" : tot < 0.02 ? "LICHT" : tot < 0.1 ? "MERKBAAR" : "STERK";
    D2.tekst(x, RX, 204, 112, `${niv} · VOORAL ${tot < 0.003 ? "-" : AS_N[maxi]}`, 12, kk);
    D2.tekst(x, RX, 222, 112, `PIEK ${komma(TR.piek, 3)} G`, 12, CK.RD);
  }

  function tekenGeluid() {
    const x = doek("gm_canvas"); if (!x) return;
    x.clearRect(0, 0, 392, 252);
    const CX = 120, CY = 150, R = 110, d = M.db, hoek = (v) => deg(180 + (Math.max(30, Math.min(110, v)) - 30) / 80 * 180);
    [[30, 60, K.GR], [60, 85, K.OR], [85, 110, K.RD]].forEach(([a, b, kl]) => { x.strokeStyle = kl; x.lineWidth = 10; x.beginPath(); x.arc(CX, CY, R, hoek(a), hoek(b)); x.stroke(); });
    [30, 50, 70, 90, 110].forEach((v) => { const a = hoek(v); tekst(x, String(v), CX + (R - 24) * Math.cos(a), CY + (R - 24) * Math.sin(a) - 7, 12, K.PE, "center"); });
    const a = hoek(d); x.strokeStyle = "#ffffff"; x.lineWidth = 3; x.beginPath(); x.moveTo(CX, CY); x.lineTo(CX + (R - 8) * Math.cos(a), CY + (R - 8) * Math.sin(a)); x.stroke();
    tekst(x, `${Math.round(d)}`, CX, CY - 60, 44, "#ffffff", "center"); tekst(x, "DB(A) ≈", CX, CY - 14, 15, K.PE, "center");
    const nm = d < 35 ? "STIL" : d < 50 ? "RUSTIGE KAMER" : d < 65 ? "GESPREK" : d < 85 ? "DRUK / LUID" : "GEHOORSCHADE";
    tekst(x, nm, 250, 20, 24, d < 65 ? K.GR : K.OR); tekst(x, `PIEK ${Math.round(Math.max(...hist.db.slice(-50), d))} DB`, 250, 56, 15, K.PE);
    rond(x, 246, 100, 146, 140, 10, K.PANEEL); tekst(x, "LAATSTE 30 S", 254, 106, 12, "#ffffff");
    lijnGrafiek(x, hist.db.slice(-150), 254, 126, 130, 106, K.GR, 30, 100);
  }
  function tekenStem(nu) {
    const x = doek("st_canvas"); if (!x) return;
    x.clearRect(0, 0, 392, 278);
    const cent = Math.sin(nu / 900) * 18 + ruis(2);
    tekst(x, "A", 196, 10, 44, Math.abs(cent) < 5 ? K.GR : "#ffffff", "center"); tekst(x, "4", 220, 40, 18, K.PE);
    tekst(x, `${komma(440 * 2 ** (cent / 1200), 1)} HZ`, 196, 64, 18, K.PE, "center");
    const CX = 196, CY = 230, R = 130;
    for (let c = -50; c <= 50; c += 5) { const a = deg(-90 + c * 1.2), l = c % 25 === 0 ? 16 : 8;
      x.strokeStyle = c === 0 ? K.GR : K.GRIJS; x.lineWidth = 2; x.beginPath(); x.moveTo(CX + R * Math.cos(a), CY + R * Math.sin(a));
      x.lineTo(CX + (R - l) * Math.cos(a), CY + (R - l) * Math.sin(a)); x.stroke(); }
    const a = deg(-90 + cent * 1.2); x.strokeStyle = Math.abs(cent) < 5 ? K.GR : K.OR; x.lineWidth = 4;
    x.beginPath(); x.moveTo(CX, CY); x.lineTo(CX + (R - 6) * Math.cos(a), CY + (R - 6) * Math.sin(a)); x.stroke();
    tekst(x, Math.abs(cent) < 5 ? "ZUIVER" : cent > 0 ? `${Math.round(cent)} CENT TE HOOG` : `${Math.round(-cent)} CENT TE LAAG`, CX, 234, 18, Math.abs(cent) < 5 ? K.GR : K.OR, "center");
    ["E2", "A2", "D3", "G3", "B3", "E4"].forEach((n, i) => { rond(x, 8 + i * 64, 258, 56, 18, 9, n === "A2" ? K.OR : K.PANEEL);
      tekst(x, n, 36 + i * 64, 260, 12, n === "A2" ? "#000" : K.PE, "center"); });
  }
  // 4.9 altitude: tape around the current height, a house with floors and a little person, pressure + last hour
  const HO = { ref: null, hist: [] };
  for (let i = 0; i < 60; i++) HO.hist.push(1014.6 - i * 0.007 + ruis(0.03));
  H["p_hoogte|NUL"] = () => { HO.ref = HO.p ?? M.druk; };
  function tekenHoogte() {
    const x = doek("ho_canvas"); if (!x) return;
    const W = 392, Hh = 252, TW = 112, MID = Hh / 2, PXM = 34;
    if (HO.ref === null) HO.ref = S.druk;
    HO.p = HO.p === undefined ? M.druk : HO.p * 0.85 + M.druk * 0.15;
    const p = HO.p, dh = (HO.ref - p) * 8.3, hZee = 44330 * (1 - (p / 1013.25) ** 0.1903) + 74;
    x.clearRect(0, 0, W, Hh);
    D2.rect(x, 0, 0, TW, Hh, CK.PANEEL, 8); D2.rect(x, 124, 0, 122, Hh, CK.PANEEL, 8); D2.rect(x, 254, 0, 138, Hh, CK.PANEEL, 8);
    D2.tekst(x, 262, 2, 120, "LUCHTDRUK", 12, CK.PE); D2.tekst(x, 262, 92, 120, "LAATSTE UUR", 12, CK.PE);
    for (let i = -40; i <= 40; i++) {
      const m = Math.floor(dh * 10) / 10 + i * 0.1, y = MID - (m - dh) * PXM;
      if (y < 4 || y > Hh - 4) continue;
      const t10 = Math.round(m * 10), heel = t10 % 10 === 0, half = t10 % 5 === 0;
      D2.lijn(x, TW - (heel ? 30 : half ? 20 : 10), y, TW - 2, y, heel ? CK.WIT : half ? CK.PE : CK.GRIJS, heel ? 2 : 1);
      if (heel) D2.tekst(x, 6, y - 10, 60, (t10 >= 0 ? "+" : "") + t10 / 10, 18, CK.OR);
    }
    D2.rect(x, 2, MID - 22, TW - 4, 44, CK.ZW, 6);
    x.strokeStyle = hex(CK.OR); x.lineWidth = 2; x.beginPath(); x.roundRect(3, MID - 21, TW - 6, 42, 6); x.stroke();
    D2.drie(x, TW - 2, MID, TW + 8, MID - 8, TW + 8, MID + 8, CK.OR);
    D2.tekst(x, 4, MID - 18, TW - 26, (dh >= 0 ? "+" : "−") + komma(Math.abs(dh), 2), 30, CK.OR, "right");
    D2.tekst(x, TW - 22, MID - 4, 20, "M", 12, CK.PE);
    const VD = 2.7, FH = 52, vloer0 = Hh - 62, naam = ["KELDER", "BEGANE GROND", "1E", "2E"];
    for (let f = -1; f <= 2; f++) { const y = vloer0 - f * FH; D2.rect(x, 132, y, 106, 4, 0x3A4458); D2.tekst(x, 136, y - 16, 100, naam[f + 1], 12, CK.GRIJS); }
    D2.drie(x, 132, vloer0 - 3 * FH + 4, 185, vloer0 - 3 * FH - 24, 238, vloer0 - 3 * FH + 4, 0x3A4458);
    const yy = Math.max(10, Math.min(Hh - 10, vloer0 - dh / VD * FH - 10)), vd = Math.round(dh / VD);
    D2.cirkel(x, 214, yy, 8, CK.OR); D2.cirkel(x, 214, yy - 14, 5, CK.OR);
    D2.tekst(x, 128, 2, 116, vd === 0 ? "BEGANE GROND" : vd < 0 ? `${-vd} ONDER` : `≈ ${vd}E VERDIEPING`, 12, CK.OR, "center");
    D2.tekst(x, 262, 16, 120, komma(p, 1), 30, CK.BL); D2.tekst(x, 262, 52, 120, "HPA", 12, CK.PE);
    D2.tekst(x, 262, 68, 126, `≈ ${Math.round(hZee)} M BOVEN ZEE`, 12, 0xBBBBCC);
    const GX = 262, GY = 110, GW = 122, GH = 70;
    D2.rect(x, GX, GY, GW, GH, 0x0E1018, 4);
    const h2 = [...HO.hist, p]; let lo = Math.min(...h2), hi = Math.max(...h2);
    if (hi - lo < 1) { const m = (hi + lo) / 2; lo = m - 0.5; hi = m + 0.5; }
    x.strokeStyle = hex(CK.BL); x.lineWidth = 2; x.beginPath();
    h2.forEach((v, i) => { const px = GX + 2 + (GW - 4) * i / (h2.length - 1), py = GY + GH - 4 - (GH - 8) * (v - lo) / (hi - lo); i ? x.lineTo(px, py) : x.moveTo(px, py); });
    x.stroke();
    const perU = (p - HO.hist[0]) / 1, kt = perU > 1 ? CK.GROEN : perU < -1 ? CK.OR : CK.PE, hoek = Math.max(-60, Math.min(60, -perU * 30));
    const ax = 278, ay = 214, c = Math.cos(deg(hoek)), sn = Math.sin(deg(hoek));
    D2.lijn(x, ax - 12 * c, ay - 12 * sn, ax + 12 * c, ay + 12 * sn, kt, 4, true);
    D2.drie(x, ax + 16 * c, ay + 16 * sn, ax + 6 * Math.cos(deg(hoek - 35)), ay + 6 * Math.sin(deg(hoek - 35)), ax + 6 * Math.cos(deg(hoek + 35)), ay + 6 * Math.sin(deg(hoek + 35)), kt);
    D2.tekst(x, 298, 196, 92, perU > 1 ? "STIJGT" : perU < -1 ? "DAALT" : "STABIEL", 18, kt);
    D2.tekst(x, 298, 222, 92, `${perU >= 0 ? "+" : "−"}${komma(Math.abs(perU), 1)} HPA/U`, 12, 0xBBBBCC);
    D2.tekst(x, 262, 236, 126, perU > 1 ? "BETER WEER" : perU < -1 ? "SLECHTER WEER" : "", 12, kt);
  }

  // 4.10 stopwatch: 60 s dial with sweeping hand, 30 min sub-dial, digital time, laps as bars
  const stopFmt = (ms) => { const cs = Math.floor(ms / 10) % 100, s2 = Math.floor(ms / 1000) % 60, m = Math.floor(ms / 60000) % 60, h = Math.floor(ms / 3600000);
    const p2 = (v) => String(v).padStart(2, "0"); return h ? `${h}:${p2(m)}:${p2(s2)},${p2(cs)}` : `${p2(m)}:${p2(s2)},${p2(cs)}`; };
  function tekenStop() {
    const x = doek("sw_canvas"); if (!x) return;
    const t = swTijd(), loopt = SW.loopt, r = SW.rondes, CX = 100, CY = 100, R = 96, SX = CX, SY = CY + 40, SR = 22;
    x.clearRect(0, 0, 392, 200);
    D2.cirkel(x, CX, CY, R, CK.PANEEL); D2.ring(x, CX, CY, R, CK.BL, 3);
    for (let i = 0; i < 300; i++) { const a = i * 1.2 - 90;
      if (i % 25 === 0) D2.straal(x, CX, CY, R - 16, R - 3, a, CK.WIT, 2);
      else if (i % 5 === 0) D2.straal(x, CX, CY, R - 9, R - 3, a, CK.PE, 1);
      else if (i % 5 === 2) D2.straal(x, CX, CY, R - 5, R - 3, a, CK.GRIJS, 1); }
    for (let v = 5; v <= 60; v += 5) { const a = deg(v * 6 - 90); D2.midden(x, CX + (R - 28) * Math.cos(a), CY + (R - 28) * Math.sin(a), String(v), 15, CK.BL); }
    D2.cirkel(x, SX, SY, SR, 0x10141C); D2.ring(x, SX, SY, SR, 0x3A4458, 1);
    for (let m = 0; m < 30; m++) D2.straal(x, SX, SY, SR - (m % 5 === 0 ? 6 : 3), SR - 1, m * 12 - 90, m % 5 === 0 ? CK.PE : CK.GRIJS, 1);
    D2.rect(x, 212, 70, 180, 176, CK.PANEEL, 8); D2.tekst(x, 220, 72, 100, "RONDETIJDEN", 12, CK.PE);
    const sec = (t % 60000) / 1000, mn = (t % 1800000) / 60000;
    D2.straal(x, SX, SY, 0, SR - 4, mn * 12 - 90, CK.OR, 2, true); D2.cirkel(x, SX, SY, 3, CK.OR);
    const kh = loopt ? CK.OR : t > 0 ? CK.PE : CK.GRIJS;
    D2.straal(x, CX, CY, -18, R - 6, sec * 6 - 90, kh, 3, true); D2.cirkel(x, CX, CY, 7, kh); D2.cirkel(x, CX, CY, 3, CK.ZW);
    D2.tekst(x, 204, 0, 188, stopFmt(t), 44, loopt ? CK.OR : t > 0 ? CK.PE : CK.GRIJS, "right");
    D2.tekst(x, 204, 50, 188, loopt ? "LOOPT" : t > 0 ? "GESTOPT" : "KLAAR", 12, loopt ? CK.GROEN : CK.GRIJS, "right");
    const n = r.length;
    if (!n) { D2.tekst(x, 220, 100, 168, "TIK RONDE TERWIJL HIJ LOOPT", 12, CK.GRIJS); return; }
    const laps = r.map((v, i) => v - (i ? r[i - 1] : 0)), snel = Math.min(...laps), traag = Math.max(...laps);
    for (let i = n - 1, regel = 0; i >= 0 && regel < 6; i--, regel++) {
      const lap = laps[i], k = n > 1 && lap === snel ? CK.GROEN : n > 1 && lap === traag ? CK.RD : CK.PE, y = 90 + regel * 26;
      D2.tekst(x, 220, y, 34, `R${i + 1}`, 15, k); D2.tekst(x, 254, y, 130, stopFmt(lap), 15, CK.WIT, "right");
      D2.rect(x, 254, y + 19, Math.max(2, traag ? 130 * lap / traag : 0), 3, k, 1);
    }
  }

  // 4.11 ruler: cm (mm ticks) or inch (1/16) along the bottom and right edge, a calliper with two jaws (drag)
  const PX_MM = 480 / 73.44, LIN = { bek: [40, 300] };
  function tekenLiniaal() {
    const x = doek("lin_canvas"); if (!x) return;
    const W = 480, Hh = 320, inch = linInch;
    x.clearRect(0, 0, W, Hh); x.fillStyle = "#000"; x.fillRect(0, 0, W, Hh);
    D2.rect(x, 0, Hh - 40, W, 40, 0x101018); D2.rect(x, W - 40, 0, 40, Hh - 40, 0x101018);
    const PX_IN = PX_MM * 25.4;
    if (!inch) {
      for (let mm = 0; mm <= 73; mm++) { const px = Math.round(mm * PX_MM), h = mm % 10 === 0 ? 30 : mm % 5 === 0 ? 20 : 11;
        D2.rect(x, Math.min(px, W - 2), Hh - h, 2, h, mm % 10 === 0 ? CK.WIT : mm % 5 === 0 ? CK.PE : CK.GRIJS);
        if (mm % 10 === 0 && mm > 0 && mm < 73) D2.tekst(x, px - 20, Hh - h - 22, 40, String(mm / 10), 18, CK.OR, "center"); }
      for (let mm = 0; mm <= 42; mm++) { const y = Math.round(mm * PX_MM), h = mm % 10 === 0 ? 30 : mm % 5 === 0 ? 20 : 11; if (y > Hh - 42) break;
        D2.rect(x, W - h, Math.min(y, Hh - 2), h, 2, mm % 10 === 0 ? CK.WIT : mm % 5 === 0 ? CK.PE : CK.GRIJS);
        if (mm % 10 === 0 && mm > 0) D2.tekst(x, W - h - 30, y - 11, 24, String(mm / 10), 18, CK.OR, "right"); }
      D2.tekst(x, 8, Hh - 64, 120, "CM", 15, CK.PE);
    } else {
      const hT = (t) => (t % 16 === 0 ? 30 : t % 8 === 0 ? 24 : t % 4 === 0 ? 18 : t % 2 === 0 ? 13 : 8);
      for (let t = 0; t <= 46; t++) { const px = Math.round(t * PX_IN / 16), h = hT(t);
        D2.rect(x, Math.min(px, W - 2), Hh - h, 2, h, t % 16 === 0 ? CK.WIT : t % 4 === 0 ? CK.PE : CK.GRIJS);
        if (t % 16 === 0 && t > 0) D2.tekst(x, px - 20, Hh - h - 22, 40, String(t / 16), 18, CK.OR, "center"); }
      for (let t = 0; t <= 26; t++) { const y = Math.round(t * PX_IN / 16), h = hT(t); if (y > Hh - 42) break;
        D2.rect(x, W - h, Math.min(y, Hh - 2), h, 2, t % 16 === 0 ? CK.WIT : t % 4 === 0 ? CK.PE : CK.GRIJS);
        if (t % 16 === 0 && t > 0) D2.tekst(x, W - h - 30, y - 11, 24, String(t / 16), 18, CK.OR, "right"); }
      D2.tekst(x, 8, Hh - 64, 120, "INCH", 15, CK.PE);
    }
    const a = Math.min(...LIN.bek), z = Math.max(...LIN.bek);
    D2.rect(x, a, Hh - 40, z - a, 40, CK.BL, 0, 0.24);
    LIN.bek.forEach((bx, i) => { const k = i === 0 ? CK.OR : CK.LI;
      D2.lijn(x, bx, 128, bx, Hh, k, 2); D2.rect(x, bx - 14, 128, 28, 34, k, 8);
      [-5, 0, 5].forEach((dx) => D2.lijn(x, bx + dx, 136, bx + dx, 154, CK.ZW, 2)); });
    const mm = (z - a) / PX_MM, n64 = Math.round(mm / 25.4 * 64), heel = Math.floor(n64 / 64);
    let rest = n64 % 64, noemer = 64; while (rest && rest % 2 === 0) { rest /= 2; noemer /= 2; }
    const fr = rest === 0 ? `${heel}"` : heel === 0 ? `${rest}/${noemer}"` : `${heel} ${rest}/${noemer}"`;
    D2.tekst(x, 232, 12, 196, inch ? komma(mm / 25.4, 3) + '"' : (mm >= 10 ? komma(mm, 1) : komma(mm, 2)) + " MM", 44, CK.WIT, "right");
    D2.tekst(x, 232, 68, 196, inch ? `≈ ${fr} · = ${komma(mm, 1)} MM` : `= ${komma(mm / 25.4, 3)} INCH · ≈ ${fr}`, 15, CK.PE, "right");
  }
  if (ID.lin_canvas) {
    const sleep = (e) => {
      const r = ID.lin_canvas.getBoundingClientRect(), px = (e.clientX - r.left) / r.width * 480, py = (e.clientY - r.top) / r.height * 320;
      if (py < 120 || px > 440) return;
      const i = Math.abs(px - LIN.bek[0]) <= Math.abs(px - LIN.bek[1]) ? 0 : 1;
      LIN.bek[i] = Math.max(0, Math.min(438, px));
    };
    ID.lin_canvas.addEventListener("pointerdown", (e) => { sleep(e); ID.lin_canvas.setPointerCapture(e.pointerId); });
    ID.lin_canvas.addEventListener("pointermove", (e) => { if (e.buttons) sleep(e); });
  }
  const APS = [["THUIS-WIFI", 11, -58], ["THUIS-WIFI-GAST", 11, -66], ["BUREN-5G", 6, -77], ["GRATIS-WIFI", 1, -82], ["PRINTER-DIRECT", 6, -86], ["BUURMAN", 13, -80]];
  function tekenWfa() {
    const x = doek("wfa_canvas"); if (!x) return;
    x.clearRect(0, 0, 392, 252);
    const X = (k) => 20 + (k - 1) / 12 * 360, Y = (db) => 220 - (db + 95) / 60 * 200;
    x.strokeStyle = K.GRIJS; x.lineWidth = 1; for (let db = -90; db <= -40; db += 10) { x.beginPath(); x.moveTo(20, Y(db)); x.lineTo(380, Y(db)); x.stroke(); tekst(x, String(db), 16, Y(db) - 6, 12, K.GRIJS, "right"); }
    for (let k = 1; k <= 13; k++) tekst(x, String(k), X(k), 226, 12, K.PE, "center");
    APS.forEach(([n, k, db], i) => { const r = db + ruis(1.5), kl = ["#66ccff", "#99ff99", "#ffcc66", "#ff99cc", "#cc99ff", "#ff9966"][i];
      x.strokeStyle = kl; x.fillStyle = kl.replace(")", "") + "33"; x.lineWidth = 2; x.beginPath(); x.moveTo(X(k - 2), Y(-95));
      x.quadraticCurveTo(X(k), Y(r) - (Y(-95) - Y(r)), X(k + 2), Y(-95)); x.stroke();
      tekst(x, n, X(k), Y(r) - 18 - (i % 2) * 12, 12, kl, "center"); });
    tekst(x, "KANAAL 11 DRUK: 2 NETWERKEN · ADVIES KANAAL 1 OF 6", 196, 238, 12, K.PE, "center");
  }

  // watch canvas, tone wave
  function tekenBewaking(nu) {
    const x = doek("al_canvas"); if (!x) return;
    x.clearRect(0, 0, 392, 160);   // 392 x 160 as on the device: value, bar 88..114, history 120..160
    const d = M.db; push(hist.al, d, 120);
    if (AL.aan && d > AL.grens) { AL.alarm = true; ZIJ("p_alarm", 0, "STOP\nALARM"); }
    const knip = AL.alarm && Math.floor(nu / 400) % 2;
    tekst(x, "GELUID", 8, 4, 24, "#ffffff"); tekst(x, String(Math.round(d)), 8, 34, 44, d > AL.grens ? K.RD : K.GR); tekst(x, "DB", 70, 52, 24, "#ffffff");
    rond(x, 280, 4, 110, 30, 15, AL.alarm ? (knip ? K.ROOD : "#661111") : AL.aan ? K.GR : K.BL);
    tekst(x, AL.alarm ? "ALARM!" : AL.aan ? "AAN" : "UIT", 335, 9, 18, "#000", "center");
    tekst(x, `BOVEN ${AL.grens} DB`, 388, 44, 30, K.GEEL, "right");
    rond(x, 8, 90, 380, 22, 6, "#2a4a5a"); const f = (v) => 8 + (v - 30) / 70 * 380;
    rond(x, 8, 92, Math.max(2, f(d) - 8), 18, 5, d > AL.grens ? K.RD : K.GR); x.fillStyle = "#fff"; x.fillRect(f(AL.grens) - 1, 88, 3, 26);
    rond(x, 8, 120, 380, 40, 6, "#2a4a5a"); tekst(x, "LAATSTE 2 MINUTEN", 14, 121, 12, K.GRIJS);
    x.setLineDash([5, 4]); x.strokeStyle = K.GEEL; x.lineWidth = 1; const yg = 156 - (AL.grens - 30) / 70 * 30; x.beginPath(); x.moveTo(8, yg); x.lineTo(388, yg); x.stroke(); x.setLineDash([]);
    lijnGrafiek(x, hist.al, 12, 126, 372, 30, K.GR, 30, 100);
    alPillen();
  }
  // TOON / LICHT / NAAR HA: on/off pills under the drawing (on = colour + AAN, off = dark + UIT)
  function alPillen() {
    [["al_toon_k", "TOON", "toon", K.OR], ["al_licht_k", "LICHT", "licht", K.LI], ["al_ha_k", "NAAR HA", "ha", K.BL]].forEach(([id, naam, s, kl]) => {
      const el = ID[id]; if (!el) return;
      const aan = !!AL[s], l = el.querySelector(".lbl");
      el.style.background = aan ? kl : "#2a2a38"; el._bg = el.style.background;
      if (l) { l.textContent = `${naam} ${aan ? "AAN" : "UIT"}`; l.style.color = aan ? "#000" : "#8a8aa0"; }
    });
  }
  function tekenGolf(nu) {
    const x = doek("to_golf"); if (!x) return;
    x.clearRect(0, 0, 392, 46); x.strokeStyle = K.OR; x.lineWidth = 2; x.beginPath();
    for (let i = 0; i < 392; i++) { const y = 23 + Math.sin(i / 392 * 2 * Math.PI * 4 + nu / 200) * 18; i ? x.lineTo(i, y) : x.moveTo(i, y); } x.stroke();
  }

  // ------------------------------------------------------------------ per-page live values
  const PARAM_VAL = () => {
    const td = dauw(M.temp, M.rv);
    return [[komma(M.temp, 1), "°"], [komma(M.rv, 0), "%"], [komma(td, 1), "°"], [String(Math.round(M.co2)), "PPM"],
            [komma(M.druk, 1), "HPA"], [komma(M.afst, 2), "M"], [komma(30.4 + ruis(0.2), 1), "°"], [String(Math.round(M.db)), "DB"],
            [komma(Math.min(1, S.beweeg / 30) * 0.6, 3), "G"], [komma(M.lux / 40, 1), "%"]];
  };
  const LIVE = {
    p_hoofd: () => {
      const pct = Math.round(S.accu), laadt = S.usb && pct < 100;
      const kl = pct > 50 ? K.GR : pct > 20 ? K.OR : K.ROOD;
      if (ID.hm_bat_vul) { ID.hm_bat_vul.style.width = Math.max(2, 32 * pct / 100) + "px"; ID.hm_bat_vul.style.background = kl; }
      if (ID.hm_bat_rand) ID.hm_bat_rand.style.borderColor = kl;
      if (ID.hm_bat_pool) ID.hm_bat_pool.style.background = kl;
      zet("hm_bat_t", laadt ? `${pct} % · LAADT` : S.usb ? `${pct} % · USB` : `${pct} % · CA. ${Math.round(pct / 100 * 2000 / 230)} U`); kleur("hm_bat_t", kl);
      zet("hm_par", PAR.size ? [...PAR].sort((a, b) => a - b).map((i) => PAR_KORT[i]).join(" · ") : "GEEN PARAMETERS GEKOZEN");
      ZIJ("p_hoofd", 2, AL.alarm ? "BEWAKING\nALARM!" : AL.aan ? "BEWAKING\nAAN" : "BEWAKING\nUIT");
    },
    p_huis: () => { zet("hu_txt", S.ha ? "ALLES NOMINAAL · 0 UPDATES · BACK-UP OK · VEILIG" : "GEEN VERBINDING MET HOME ASSISTANT"); },
    p_data: () => {
      const v = [[komma(20.4 + ruis(0.02), 1) + "°", "DOEL 20,5°"], [komma(3.1, 1) + "°", "DAUWP. −1,5°"], [komma(13.9, 1) + "°", "RV 79 %"],
                 [komma(34.2, 1) + "°", "POMP DRAAIT"], [`${Math.round(412 + ruis(15))} W`, "NET"], ["51°", "MODULATIE 28 %"],
                 [komma(1.84, 2), "M³"], [komma(8.1, 1) + "°", "KELDER"], [`${[19, 7, 12, 4].reduce((s, w, i) => s + (BED.licht[i] ? w : 0), 0)} W`, "4 GROEPEN"], ["11", "VANDAAG"]];
      v.forEach(([a, b], i) => { zet("gd_v" + i, S.ha ? a : "--"); zet("gd_s" + i, b); });
    },
    p_tech: () => { ["GEEN", "OK · 03:10", "NOMINAAL", "VEILIG", "UIT", "6 OPEN"].forEach((t, i) => zet("te_s" + i, S.ha ? t : "--")); },
    p_act: () => {
      // same layout as act_lambda: 1-3 full width, 4-6 two columns, 7-10 two columns with smaller numbers
      const v = PARAM_VAL(), sel = [...PAR].sort((a, b) => a - b), n = sel.length, groot = n <= 6;
      const cols = n <= 3 ? 1 : 2, rows = Math.ceil(n / cols), h = rows ? Math.min(84, Math.floor((248 - (rows - 1) * 6) / rows)) : 0;
      const bw = cols === 1 ? 392 : 193;
      for (let q = 0; q < 10; q++) toonEl("ac_k" + q, false);
      sel.forEach((q, j) => {
        const k = ID["ac_k" + q]; if (!k) return;
        k.style.left = 84 + (j % cols) * (bw + 6) + "px"; k.style.top = 42 + Math.floor(j / cols) * (h + 6) + "px";
        k.style.width = bw + "px"; k.style.height = h + "px"; k.style.display = "";
        toonEl("ac_g" + q, groot); toonEl("ac_u" + q, groot); toonEl("ac_s" + q, !groot);
        zet("ac_g" + q, v[q][0]); zet("ac_s" + q, v[q][0] + " " + v[q][1]);
      });
      toonEl("ac_leeg", n === 0);
      zet("ac_info", `KLIMAAT ${M.rv < 30 ? "DROOG" : M.rv > 65 ? "VOCHTIG" : "PRIMA"} (RV ${Math.round(M.rv)} %) · KEUZE IN 2.1 PARAMETERS`);
    },
    p_graf: () => {
      const v = PARAM_VAL(); ["TEMP", "RV", "DAUWP", "CO2", "DRUK", "AFST", "IR"].forEach((n, i) => zet("gr_t" + i, `${n} ${v[i][0]}`));
      zet("gr_info", "LAATSTE 24 UUR · 1 MEETPUNT PER 2 MINUTEN");
    },
    p_reg: () => { zet("lb_accu", S.usb ? "USB" : `CA. ${Math.round(S.accu / 100 * 2000 / 230)} U`); kleur("lb_accu", S.usb ? K.GR : "#9999ff"); },
    p_rec: (nu) => {
      const t = REC.aan ? (nu - REC.t0) / 1000 : 0; zet("lb_rec", `${String(Math.floor(t / 60)).padStart(2, "0")}:${String(Math.floor(t % 60)).padStart(2, "0")}`);
      for (let i = 0; i < 32; i++) bar("rw_" + i, REC.aan ? 10 + Math.abs(Math.sin(i * 0.7 + nu / 120)) * 60 + ruis(20) : 4);
    },
    p_toon: (nu) => tekenGolf(nu),
    p_stream: () => zet("sr_status", zender < 0 ? "KIES EEN ZENDER" : `SPEELT: ${ID["sr_n" + zender]?.textContent || ""} · BUFFER 98 %`),
    p_anal: (nu) => {
      for (let i = 0; i < 48; i++) {
        const f = 50 * 2 ** (i / 48 * 8.6), basis = 70 - Math.abs(Math.log2(f / 250)) * 9 + (M.db - 40) * 0.8;
        const v = Math.max(2, Math.min(100, basis + ruis(8) + (Math.abs(f - 89) < 8 ? 18 : 0)));
        AN.piek[i] = AN.hold ? Math.max(AN.piek[i], v) : Math.max(v, AN.piek[i] - 1.5); bar("an_" + i, v);
      }
      const l1 = ID.an_piek?.querySelector(".lbl"), l2 = ID.an_niv?.querySelector(".lbl");
      if (l1) l1.textContent = `PIEK ${Math.round(89 + ruis(2))} HZ`; if (l2) l2.textContent = `NIVEAU ${Math.round(M.db)} DB`;
    },
    p_cond: (nu) => { tekenCond(nu); const l = ID.cd_oordeel?.querySelector(".lbl"); if (l) l.textContent = "GEEN CONDENSATIE"; },
    p_wb: (nu) => tekenWb(nu),
    p_kompas: () => tekenKompas(),
    p_laser: (nu) => tekenLaser(nu),
    p_co2: () => tekenCo2(),
    p_licht: (nu) => tekenSpectrum(nu),
    p_wp: () => tekenWaterpas(),
    p_hoek: () => tekenHoek(),
    p_tril: (nu) => tekenTril(nu),
    p_geluid: () => tekenGeluid(),
    p_stem: (nu) => tekenStem(nu),
    p_hoogte: () => tekenHoogte(),
    p_stop: () => tekenStop(),
    p_lin: () => tekenLiniaal(),
    p_wfa: () => tekenWfa(),
    p_alarm: (nu) => tekenBewaking(nu),
  };

  // ------------------------------------------------------------------ clock line, main loop
  const klokIds = Object.keys(ID).filter((k) => k.startsWith("clk_"));
  let laatsteKlok = 0, laatsteHist = 0;
  function tik(geforceerd) {
    const nu = Date.now();
    if (nu - laatsteKlok > 1000 || geforceerd) {
      laatsteKlok = nu;
      const d = new Date(), t = `${String(d.getHours()).padStart(2, "0")}:${String(d.getMinutes()).padStart(2, "0")}`;
      // as on the device: the time large in the elbow, Wi-Fi signal and HA small below it
      klokIds.forEach((k) => { zet(k, t); zet("net_" + k.slice(4), `WIFI -64${S.ha ? " · HA" : ""}`); });
    }
    if (nu - laatsteHist > 200) {
      laatsteHist = nu; S.druk = 1014.2 - (S.hoogte || 0) / 8.3; M = meting();
      push(hist.co2, M.co2, 300); push(hist.db, M.db, 300);
      S.beweeg *= 0.85;
    }
    if (huidig && LIVE[huidig]) LIVE[huidig](nu);
  }
  (function lus() { tik(false); requestAnimationFrame(lus); })();

  // ------------------------------------------------------------------ the control panel
  const fmt = { temp: (v) => komma(+v, 1) + " °C", rv: (v) => v + " %", co2: (v) => v + " PPM", afst: (v) => komma(+v, 3) + " M",
                koers: (v) => v + "°", hoogte: (v) => komma(+v, 1) + " M", lux: (v) => v + " LUX", kelvin: (v) => v + " K", db: (v) => v + " DB", accu: (v) => v + " %" };
  Object.keys(fmt).forEach((k) => {
    const el = document.getElementById("s_" + k), uitv = document.getElementById("v_" + k);
    const zetS = () => { S[k] = parseFloat(el.value); uitv.textContent = fmt[k](el.value); };
    el.addEventListener("input", zetS); zetS();
  });
  ["usb", "ha"].forEach((k) => { const el = document.getElementById("s_" + k); const z = () => { S[k] = el.checked; }; el.addEventListener("change", z); z(); });
  // tilt: mouse over the screen, or the phone's motion sensor
  let laatsteMuis = null;
  scherm.addEventListener("pointermove", (e) => {
    const r = scherm.getBoundingClientRect();
    S.tx = ((e.clientX - r.left) / r.width - 0.5) * 20; S.ty = ((e.clientY - r.top) / r.height - 0.5) * 20;
    if (laatsteMuis) S.beweeg = Math.min(60, S.beweeg + Math.hypot(e.clientX - laatsteMuis[0], e.clientY - laatsteMuis[1]) * 0.15);
    laatsteMuis = [e.clientX, e.clientY];
  });
  addEventListener("deviceorientation", (e) => { if (e.gamma == null) return; S.tx = Math.max(-10, Math.min(10, e.gamma)); S.ty = Math.max(-10, Math.min(10, e.beta - 30)); });

  // scale the 480x320 screen to the available width
  function schaal() {
    const beschikbaar = Math.min(window.innerWidth - (window.innerWidth < 760 ? 52 : 180), 960);
    const s = Math.max(0.6, Math.min(2, beschikbaar / 480));
    document.getElementById("houder").style.setProperty("--s", s);
  }
  addEventListener("resize", schaal); schaal();
  volToon(); instToon(); laZij();
  toon(D.start);
})();
