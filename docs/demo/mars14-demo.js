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
    ZIJ("p_laser", 3, ["PRECIES", "PRECIES\n•", "GEMID-\nDELD"][LA.precies]);
    ZIJ("p_laser", 4, LA.smal ? "BUNDEL\nSMAL" : "BUNDEL\nBREED");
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
  laKnop(0, laserKnop); laKnop(1, laserKnop); laKnop(2, laserKnop); laKnop(3, laserKnop); laKnop(4, laserKnop);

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
  const AL = { aan: false, alarm: false, test: 0, grens: 60 };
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
  H["p_alarm|TEST"] = () => { AL.alarm = true; setTimeout(() => { AL.alarm = false; ZIJ("p_alarm", 0, AL.aan ? "UIT-\nSCHAKELEN" : "WAPENEN"); }, 3000); };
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
  H["p_stop|RONDE"] = () => { if (SW.loopt) SW.rondes.unshift(swTijd()); };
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
      zet("wf_nu", "VERBONDEN MET THUIS-WIFI · -64 DBM");
      const n = [["THUIS-WIFI", "-64 · SLOT"], ["THUIS-WIFI-GAST", "-70 · SLOT"], ["BUREN-5G", "-79 · SLOT"],
                 ["GRATIS-WIFI", "-83 · OPEN"], ["PRINTER-DIRECT", "-85 · SLOT"], ["MOBIELE HOTSPOT", "-88 · OPEN"]];
      n.forEach(([a, b], i) => { zet("wf_n" + i, a); zet("wf_r" + i, b); });
      zet("wf_st", "TIK OP EEN OPEN NETWERK OM TE VERBINDEN");
    },
    p_reg: () => {
      zet("lb_duur", "1 U"); zet("lb_int", "10 S"); zet("lb_met", "360"); zet("lb_sd", "29,8 GB VRIJ");
      zet("lb_nodig", "28 KB"); zet("lb_reg_info", "KLAAR VOOR START · 5 PARAMETERS");
    },
    p_toon: () => { TOON.f.forEach((d, i) => zet("to_d" + i, String(d))); zet("to_noot", "A4"); zet("to_cent", "+0 CENT"); },
    p_stream: () => zet("sr_status", zender < 0 ? "KIES EEN ZENDER" : "SPEELT: " + (ID["sr_n" + zender]?.textContent || "")),
    p_dev: () => zet("dev_naam", "IN ONTWIKKELING"),
  };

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
    x.clearRect(0, 0, W, 252);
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
    tekst(x, komma(v / 1000, 3), 200, 100, 44, LA.houd ? K.PE : gem ? K.GR : K.BL, "right");
    tekst(x, "M", 204, 124, 24, K.BL);
    tekst(x, gem ? `GEMIDDELD 25X · ± 1 MM` : `${Math.round(v)} MM · VANAF ${LA.achter ? "ACHTER" : "VOOR"}`, 200, 150, 15, LA.achter && !gem ? K.GEEL : "#bbbbcc", "right");
    tekst(x, "STIL", 250, 100, 18, K.GR);
    tekst(x, LA.houd ? "VASTGEHOUDEN" : "GELDIGE METING", 250, 142, 12, LA.houd ? K.PE : K.GR);
    tekst(x, `SIGNAAL ${Math.round(9000 / (M.afst + 0.3))} · OMGEVING ${Math.round(S.lux / 6)}`, 250, 156, 12, K.GRIJS);
    rond(x, 0, 172, W, 80, 8, K.PANEEL);
    tekst(x, LA_MODI[LA.modus], 8, 174, 15, K.OR);
    if (LA.modus === 0) {
      if (isFinite(LA.mn)) tekst(x, `MIN ${komma(LA.mn / 1000, 3)} · MAX ${komma(LA.mx / 1000, 3)} M`, 386, 176, 12, K.LI, "right");
      lijnGrafiek(x, hist.afst, 8, 196, W - 16, 50, K.BL);
    } else {
      const namen = LA.modus === 3 ? ["SCHUIN", "RECHT"] : ["LENGTE", "BREEDTE", "HOOGTE"].slice(0, LA.modus === 2 ? 3 : 2);
      namen.forEach((n, i) => tekst(x, `${n}: ${i < LA.n ? komma(M.afst * (1 + i * 0.3), 3) + " M" : "MEET ..."}`, 8, 196 + i * 16, 15, i < LA.n ? K.PE : K.GRIJS));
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
    x.clearRect(0, 0, 392, 252);
    const lux = M.lux * (LI.led ? 1.6 : 1);
    tekst(x, `≈ ${Math.round(lux)} LUX`, 4, 0, 30, K.OR); tekst(x, `≈ ${S.kelvin} K`, 220, 4, 24, "#ffffff", "center");
    const kl = S.kelvin < 3500 ? "#ffcfa0" : S.kelvin < 5000 ? "#fff0dd" : "#dfe8ff";
    x.fillStyle = kl; x.beginPath(); x.arc(368, 18, 15, 0, 7); x.fill();
    const X0 = 8, Y0 = 44, B = 330, Hh = 150;
    rond(x, X0, Y0, B, Hh, 6, "#0f2238"); rond(x, X0 + B + 8, Y0, 44, Hh, 6, "#0f2238");
    let piek = 400, pv = 0;
    const pts = []; for (let nm = 400; nm <= 700; nm += 3) { const v = spectrum(nm) * (lux > 2 ? 1 : 0); pts.push([nm, v]); if (v > pv) { pv = v; piek = nm; } }
    const max = Math.max(...pts.map((p) => p[1]), 1e-9);
    pts.forEach(([nm, v], i) => { if (!i) return; const xa = X0 + (pts[i - 1][0] - 400) / 300 * B, xb = X0 + (nm - 400) / 300 * B;
      const h = v / max * (Hh - 26); x.fillStyle = regenboog(nm); x.fillRect(xa, Y0 + Hh - h, xb - xa + 1, h); });
    x.strokeStyle = "#ffffff"; x.lineWidth = 2; x.beginPath();
    pts.forEach(([nm, v], i) => { const px = X0 + (nm - 400) / 300 * B, py = Y0 + Hh - v / max * (Hh - 26); i ? x.lineTo(px, py) : x.moveTo(px, py); }); x.stroke();
    tekst(x, `PIEK ${piek} NM`, X0 + (piek - 400) / 300 * B, Y0 + 4, 12, "#ffffff", "center");
    const nir = S.kelvin < 4500 ? 0.12 : 0.5; x.fillStyle = "#552233"; x.fillRect(X0 + B + 14, Y0 + Hh - nir * 100, 32, nir * 100);
    [400, 450, 500, 550, 600, 650, 700].forEach((nm) => tekst(x, String(nm), X0 + (nm - 400) / 300 * B, Y0 + Hh + 4, 12, K.BL, "center"));
    tekst(x, "NIR", X0 + B + 30, Y0 + Hh + 4, 12, K.BL, "center");
    const g = x.createLinearGradient(40, 0, 340, 0); g.addColorStop(0, "#ff8a2a"); g.addColorStop(0.45, "#ffe8d0"); g.addColorStop(1, "#66ddff");
    x.fillStyle = g; x.fillRect(40, 214, 300, 8); tekst(x, "WARM", 4, 212, 12, K.OR); tekst(x, "KOEL", 388, 212, 12, K.BL, "right");
    const mk = 40 + (S.kelvin - 2000) / 6500 * 300; x.fillStyle = "#ffffff"; x.beginPath(); x.moveTo(mk - 5, 204); x.lineTo(mk + 5, 204); x.lineTo(mk, 212); x.fill();
    tekst(x, `LICHT ${Math.round(lux / 40)} % · IR ${Math.round(nir * 8)} % · FLIKKER ${LI.flikker ? "METEN ..." : "100 HZ: GEEN"}`, 4, 234, 12, K.PE);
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
  function tekenTril(nu) {
    const x = doek("tr_canvas"); if (!x) return;
    const amp = Math.min(1, S.beweeg / 30);
    push(hist.al, amp, 300);
    x.clearRect(0, 0, 392, 252); rond(x, 0, 0, 392, 170, 8, "#0d1a14");
    x.strokeStyle = "#2b4a3a"; x.lineWidth = 1; for (let y = 20; y < 170; y += 30) { x.beginPath(); x.moveTo(0, y); x.lineTo(392, y); x.stroke(); }
    x.strokeStyle = K.GR; x.lineWidth = 1.5; x.beginPath();
    for (let i = 0; i < 392; i++) { const k = Math.floor(i / 392 * hist.al.length), a = (hist.al[k] || 0) * 70 + 1.5;
      const y = 85 + Math.sin(i * 0.9 + nu / 30) * a * Math.random(); i ? x.lineTo(i, y) : x.moveTo(i, y); } x.stroke();
    const g = amp * 0.6;
    tekst(x, `${komma(g, 3)} G`, 8, 182, 44, "#ffffff"); tekst(x, g < 0.02 ? "RUSTIG" : g < 0.15 ? "TRILLING" : "STERKE TRILLING", 210, 186, 24, g < 0.02 ? K.GR : K.OR);
    tekst(x, "RMS PER 0,5 S · ZWAARTEKRACHT ERAF GEFILTERD", 210, 220, 12, K.PE);
  }

  // 4.6 sound level, 4.7 tuner, 4.9 altitude, 4.10 stopwatch, 4.11 ruler, 4.15 Wi-Fi analyser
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
  function tekenHoogte() {
    const x = doek("ho_canvas"); if (!x) return;
    x.clearRect(0, 0, 392, 252);
    const h = 44330 * (1 - (M.druk / 1013.25) ** 0.1903) + 74;
    rond(x, 20, 10, 40, 232, 8, K.PANEEL);
    for (let i = 0; i <= 10; i++) { const y = 230 - i * 21; x.strokeStyle = K.GRIJS; x.beginPath(); x.moveTo(60, y); x.lineTo(72, y); x.stroke();
      tekst(x, `${i * 20}`, 78, y - 7, 12, K.PE); }
    const y = 230 - Math.max(0, Math.min(200, h)) / 200 * 210; rond(x, 22, y, 36, 230 - y + 10, 6, K.BL);
    tekst(x, `${komma(h, 1)} M`, 150, 40, 44, "#ffffff"); tekst(x, "BOVEN ZEENIVEAU (STANDAARDATMOSFEER)", 150, 92, 12, K.PE);
    tekst(x, `LUCHTDRUK ${komma(M.druk, 1)} HPA`, 150, 130, 18, K.BL); tekst(x, "NUL ZETTEN = RELATIEVE HOOGTE (TRAP, LADDER)", 150, 160, 12, K.GRIJS);
  }
  function tekenStop() {
    const x = doek("sw_canvas"); if (!x) return;
    x.clearRect(0, 0, 392, 200);
    const t = swTijd(), s = t / 1000, mm = Math.floor(s / 60), ss = s % 60;
    x.strokeStyle = K.PANEEL; x.lineWidth = 10; x.beginPath(); x.arc(90, 100, 80, 0, 7); x.stroke();
    x.strokeStyle = K.OR; x.beginPath(); x.arc(90, 100, 80, -Math.PI / 2, -Math.PI / 2 + (ss / 60) * 2 * Math.PI); x.stroke();
    tekst(x, `${String(mm).padStart(2, "0")}:${komma(ss, 2).padStart(5, "0")}`, 280, 50, 44, "#ffffff", "center");
    tekst(x, SW.loopt ? "LOOPT" : t ? "GESTOPT" : "KLAAR", 280, 104, 18, SW.loopt ? K.GR : K.PE, "center");
    SW.rondes.slice(0, 3).forEach((r, i) => tekst(x, `RONDE ${SW.rondes.length - i}: ${komma(r / 1000, 2)} S`, 280, 134 + i * 18, 15, K.LI, "center"));
  }
  function tekenLiniaal() {
    const x = doek("lin_canvas"); if (!x) return;
    x.clearRect(0, 0, 480, 320); x.fillStyle = "#000"; x.fillRect(0, 0, 480, 320);
    const pxmm = 480 / 73.4;
    x.strokeStyle = K.PE; x.lineWidth = 1;
    for (let mm = 0; mm * pxmm <= 480; mm++) { const px = mm * pxmm, l = mm % 10 === 0 ? 28 : mm % 5 === 0 ? 18 : 10;
      x.beginPath(); x.moveTo(px, 0); x.lineTo(px, l); x.stroke(); if (mm % 10 === 0 && mm) tekst(x, String(mm / 10), px, 32, 18, K.PE, "center"); }
    for (let i = 0; i * pxmm * 25.4 / 16 <= 480; i++) { const px = i * pxmm * 25.4 / 16, l = i % 16 === 0 ? 26 : i % 8 === 0 ? 18 : i % 4 === 0 ? 12 : 7;
      x.strokeStyle = K.BL; x.beginPath(); x.moveTo(px, 320); x.lineTo(px, 320 - l); x.stroke(); if (i % 16 === 0 && i) tekst(x, `${i / 16}"`, px, 320 - 46, 18, K.BL, "center"); }
    tekst(x, "CM", 8, 60, 24, K.OR); tekst(x, "INCH", 8, 236, 24, K.BL); tekst(x, "4.11 · LINIAAL · TIK = TERUG", 240, 150, 15, K.GRIJS, "center");
  }
  ID.lin_canvas && ID.lin_canvas.addEventListener("click", () => toon("p_meet"));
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
    x.clearRect(0, 0, 392, 196);
    const d = M.db; push(hist.al, d, 120);
    if (AL.aan && d > AL.grens) { AL.alarm = true; ZIJ("p_alarm", 0, "STOP\nALARM"); }
    const knip = AL.alarm && Math.floor(nu / 400) % 2;
    tekst(x, "GELUID", 8, 4, 24, "#ffffff"); tekst(x, String(Math.round(d)), 8, 34, 44, d > AL.grens ? K.RD : K.GR); tekst(x, "DB", 70, 52, 24, "#ffffff");
    rond(x, 280, 4, 110, 30, 15, AL.alarm ? (knip ? K.ROOD : "#661111") : AL.aan ? K.GR : K.BL);
    tekst(x, AL.alarm ? "ALARM!" : AL.aan ? "AAN" : "UIT", 335, 9, 18, "#000", "center");
    tekst(x, `BOVEN ${AL.grens} DB`, 388, 44, 30, K.GEEL, "right");
    rond(x, 8, 90, 380, 22, 6, "#2a4a5a"); const f = (v) => 8 + (v - 30) / 70 * 380;
    rond(x, 8, 92, Math.max(2, f(d) - 8), 18, 5, d > AL.grens ? K.RD : K.GR); x.fillStyle = "#fff"; x.fillRect(f(AL.grens) - 1, 88, 3, 26);
    rond(x, 8, 120, 380, 72, 6, "#2a4a5a"); tekst(x, "LAATSTE 2 MINUTEN", 14, 124, 12, K.GRIJS);
    x.setLineDash([5, 4]); x.strokeStyle = K.GEEL; x.lineWidth = 1; const yg = 188 - (AL.grens - 30) / 70 * 64; x.beginPath(); x.moveTo(8, yg); x.lineTo(388, yg); x.stroke(); x.setLineDash([]);
    lijnGrafiek(x, hist.al, 12, 124, 372, 64, K.GR, 30, 100);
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
      klokIds.forEach((k) => zet(k, `${t} · WIFI -64${S.ha ? " · HA" : ""}`));
    }
    if (nu - laatsteHist > 200) {
      laatsteHist = nu; M = meting();
      push(hist.co2, M.co2, 300); push(hist.db, M.db, 300);
      S.beweeg *= 0.85;
    }
    if (huidig && LIVE[huidig]) LIVE[huidig](nu);
  }
  (function lus() { tik(false); requestAnimationFrame(lus); })();

  // ------------------------------------------------------------------ the control panel
  const fmt = { temp: (v) => komma(+v, 1) + " °C", rv: (v) => v + " %", co2: (v) => v + " PPM", afst: (v) => komma(+v, 3) + " M",
                koers: (v) => v + "°", lux: (v) => v + " LUX", kelvin: (v) => v + " K", db: (v) => v + " DB", accu: (v) => v + " %" };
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
