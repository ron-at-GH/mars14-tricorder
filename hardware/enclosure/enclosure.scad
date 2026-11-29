// =====================================================================
//  M.A.R.S. 14 – Multiple Atmospheric & Radiometric Sensors
//  LCARS-inspired handheld for Home Assistant
//  Enclosure v1.1 – TUB + LID, 148 x 70 x 28 mm (v1.0 + fixes after the first test print, 26-11-2026)
//    * everything (board, sensors, battery, speaker, wiring) lives in the front TUB;
//      the LID (back, 3 mm) only has holes, posts, pockets and wire clips – no wire crosses the split
//    * board: glass on a 0.8 mm foam ring against the front plate, screwed through the lid
//      into its brass standoffs (4x M2x12) – the foam takes up print tolerance, no stress on the glass
//    * lid on the tub with 4x M3x8 countersunk into M3 heat-set inserts (4.3 x 5.8 mm)
//    * every sensor has a holder: slide-in guides (boards standing on a wall) or screw posts
//      with M2x6 (boards hanging under the front plate); the lid holds the guided boards in
//    * wiring: groove in the side wall under the board + slot in the divider, both open to
//      the lid side; clips on the lid keep the wires in the groove
//    * small boxed speaker in a lid pocket, far from the microphone (echo); mic via a
//      chimney with gasket through the lid
//    * 148 mm long: room in the sensor chamber for one STEMMA QT plug per standing board
//      (window in the slide-in guide at the divider end); the boards are wired from a small
//      I2C splice / Qwiic hub, not daisy-chained
//    * SCD40 (generic board, no holes) in a collar under its vent slots, pressed up by a post
//      on the lid (with a foam pad); stops keep the sensor cap 0.8 mm under the front plate
//  Measured: board (Waveshare Rev2.0), battery, VL53L1X, MLX90640 (Waveshare), QMC5883P,
//            speaker, AS7341, SHT45, DPS310 (Adafruit 4494, 25.5 x 18.0), SCD40 board (13.4 x 21.8).
//  v1.1 (test print 26-11): PWR pin goes in from OUTSIDE after the board (head in a counterbore, snap barb,
//       printed lying), laser board 2 mm off the end wall (room for the chip) + larger window, thicker
//       MLX guides, hole for the AS7341 LED (7.5 mm from the light sensor, board side); compass (GY-271)
//       0.5 mm deeper, thin lips, guides stop 1.5 mm above it (AS7341 hangs free); DPS310 / SHT45 without
//       plugs (no windows).
//  License: CC BY-SA 4.0 (see hardware/LICENSE)
//  Render : openscad -D view=0..5 --preview ...   Export: -D part=1 (tub) / 2 (lid) / 3 (PWR pin)
//  (Comments partly in Dutch.)
// =====================================================================

view = 0;    // 0 assembled · 1 exploded · 2 tub only · 3 tub + parts (from the back) · 4 lid only · 5 head close-up
part = 0;    // 1 kuip (voorkant op het bed) · 2 deksel (buitenkant op het bed) · 3 PWR-drukstiftje
$fn  = 48;

// ---------- hoofdmaten ----------
L = 148;  W = 70;  H = 28;          // lengte, breedte, dikte (v1.0: +6 lang voor de STEMMA-stekkertjes in de kamer)
RL = 12;  RR = 6;  re = 2;          // hoekradius links / rechts, afronding randen
wt = 2.4;                           // wanddikte
lid_t = 3;                          // deksel = z 0..3 (de deling); 3 mm voor stijfheid en verzonken M3-koppen
fp = 2;  zf = H - fp;               // voorplaat; zf = binnenkant voorplaat (26)
foam = 0.8;                         // foamring tussen glas en voorplaat (vangt tolerantie op, geen spanning op het glas)

// ---------- accu (gemeten) ----------
aL = 55.2; aW = 33.5; aT = 10; ax0 = 29; ay0 = (W-aW)/2;      // ligt op het deksel, z 3..13

// ---------- bord (Waveshare-tekening + gemeten Rev2.0) ----------
bx = 9;  bL = 93.6;  bW = 61.2;  by = (W-bW)/2;               // holte voor het glas
gx0 = bx + (bL-92.44)/2;  gy0 = by + (bW-61)/2;              // hoek van het glas
function bp(u,v) = [gx0+u, gy0+v];                            // maten uit het achteraanzicht (bord 180° gedraaid)
gz = zf - foam;                                               // voorkant glas (25,2)
pcb_z = gz - 8;  sz = gz - 12;  hdr_z = pcb_z - 5.3;         // achterkant print 17,2 · busjes 13,2 · header 11,9
bholes  = [bp(10.22,6.25), bp(82.22,6.25), bp(10.22,54.75), bp(82.22,54.75)];   // M2, 72 x 48,5
usb_c   = bp(0,30.5);  usb_z = pcb_z - 1.6;
knoppen = [bp(21.22,0)[0], bp(29.72,0)[0], bp(38.22,0)[0]];  // PWR, RESET, BOOT
knop_z  = pcb_z - 1.0;  knop_y = gy0 + 7.5;
mic     = bp(9.2,48.25);                                     // MEMS-kapje, gaatje naar achteren
wL = 76; wW = 51; wx = bx + (bL-wL)/2; wy = (W-wW)/2;        // schermvenster

// ---------- sensorkamer ----------
cx0 = bx + bL + 2;  cx1 = L - wt;  cy0 = wt;  cy1 = W - wt;  // 104,6 .. 139,6 · 2,4 .. 67,6
// lasermeter VL53L1X (CJMCU-531, gemeten): plat tegen de eindwand, chip op halve hoogte
tofL = 24.5; tofH = 12.8; tofHole = 20; tofDz = 1.25;
tof_y = 18.5;  tof_z0 = H/2 - tofH/2 - tofDz;  tof_cz = tof_z0 + tofH/2 + tofDz;
tof_afst = 2.0;   // v1.1: print 2 mm van de eindwand, de chip (± 1,6 hoog) zit ertussen
// warmtebeeld MLX90640 (Waveshare, gemeten): print 28,4 x 16, lens Ø 9,5 steekt 11,2 uit
mlxL = 28.4; mlxH = 16; mlx_off = 7; mlx_d = 9.5; mlx_h = 11.2;
mlx_y1 = 61.4;  mlx_y0 = mlx_y1 - mlxL;  mlx_ly = mlx_y1 - mlx_off;     // lens op y 54,4
mlx_z0 = H/2 - mlxH/2;  mlx_cz = mlx_z0 + mlxH/2;  mlx_x = L - mlx_h;   // voorkant print op x 130,8
// AS7341 (Adafruit, GEMETEN 20-11: 25,7 x 18,0) hangt aan 4 schroefpaaltjes onder het lichtvenster, chip naar voren;
// de 2 STEMMA QT-stekkers zitten aan de korte kanten aan de chipzijde (± 3 mm hoog); wit LEDje ± 6 mm naast de chip
as_x = 107.5;  as_y = 7;  asL = 18.0;  asW = 25.7;  as_z = zf - 4.6;    // bovenkant print 21,4
as_c = [as_x + asL/2, as_y + asW/2];
// SCD40 (generiek paars printje, GEEN montagegaten): GEMETEN 13,4 x 21,8 mm (24-11).
// Pinnen (GND VDD SCL SDA) aan het ene eind, sensorkapje 10,1 x 10,1 x 6,5 aan het andere eind (± 2,3 van de rand).
// Ligt in een kokertje onder de voorplaat, kapje naar de sleuven; een paaltje op het deksel (met foam) drukt
// het omhoog tegen twee aanslagen, zodat het kapje 0,8 mm onder de voorplaat blijft.
scdW = 13.4;  scdL = 21.8;  scd_x = 108;  scd_y = 36;          // print x 108..121,4, y 36..57,8 (pinnen bij y 36)
scd_kap = 10.1;  scd_kh = 6.5;  scd_rand = 2.3;
scd_s  = [scd_x + scdW/2, scd_y + scdL - scd_rand - scd_kap/2];  // midden van het kapje
scd_top = zf - 0.8 - scd_kh;                                    // bovenkant print 18,7
// staande printjes in schuifgleuven (onderkant net boven het deksel: het deksel houdt ze tegen)
qmc  = [7, 21.6, lid_t+0.7, lid_t+14.2];     // kompas QMC5883P (gemeten 14,6 x 13,5) op de tussenwand: y0,y1,z0,z1 (v1.1: 0,5 dieper)
// DPS310 en SHT45 staan tegen de -y- en +y-wand; aan de kant van de tussenwand ± 7 mm voor de stekker
bmp  = [cx0+9.4, cx0+9.4+25.5, lid_t+0.2, lid_t+18.2];   // DPS310 (gemeten 25,5 x 18,0): x0,x1,z0,z1
sht  = [cx0+9.4, cx0+9.4+25.5, lid_t+0.2, lid_t+18];     // SHT45 (gemeten 25,5 x 17,8): x0,x1,z0,z1
function stemma_venster(z) = [lid_t-1, z[3]-4.5];       // venster voor de stekker: open tot de dekselkant (print zonder overhang)
function adafruit(x0,y0,lx,ly) = [[x0+2.54,y0+2.54],[x0+lx-2.54,y0+2.54],[x0+2.54,y0+ly-2.54],[x0+lx-2.54,y0+ly-2.54]];

// ---------- speaker (meegeleverd kastluidsprekertje, gedraaid: 11,2 langs x, 15,4 langs y; rooster naar het deksel) ----------
spL = 11.2; spW = 15.4; spH = 4.3; spx = 88.5; spy = 34;

// ---------- schroeven deksel: M3 + kartel-inzetmoer ----------
m3 = [[5.5,8],[5.5,W-8],[100.5,8],[100.5,56]];   // rechtsboven op y 56: ruimte voor de kabelsleuf langs de wand
ins_d = 4.0; ins_h = 6.3;
m2s = 1.8;                                       // gat voor M2x6 in de schroefpaaltjes van de sensoren
// ---------- kabels: goot langs de +y-wand onder het bord + sleuf in de tussenwand ----------
goot = [30, cx0-2, 2.0, 7];                      // x0, x1, diepte in de wand, hoogte boven het deksel
sleuf = [W-wt-7.2, 9];                           // y-begin (tot de wand), hoogte boven het deksel

// LCARS-kleuren (alleen voor de onderdelen in de weergave)
C_BODY = "#45454d"; C_OR = "#FF9900";

// =====================================================================
//  hulpvormen
// =====================================================================
module puck(R, z) translate([0,0,z]) rotate_extrude() translate([R-re,0]) circle(re);
module rbox() hull() {
    for (p = [[RL,RL,RL],[RL,W-RL,RL],[L-RR,RR,RR],[L-RR,W-RR,RR]])
        translate([p[0],p[1],0]) { puck(p[2], re); puck(p[2], H-re); }
}
module rrect(l, w, r, h) linear_extrude(h) offset(r) offset(-r) square([l,w]);
// binnenomtrek van de kamer (afgeronde hoeken aan de eindkant)
module kamer_2d() intersection() {
    translate([cx0, cy0]) square([cx1-cx0, cy1-cy0]);
    offset(-wt) hull() for (p = [[RL,RL,RL],[RL,W-RL,RL],[L-RR,RR,RR],[L-RR,W-RR,RR]]) translate([p[0],p[1]]) circle(p[2]);
}

// schuifgleuven voor een printje dat plat tegen een wand staat.
// Lokaal: u = langs de wand, n = loodrecht de ruimte in (wand op n = 0), z = hoogte.
// Het printje (u0..u1, z0..z1, dikte t) schuift er van achteren (lage z) in tot de stop.
// ven = [zlo, zhi]: venster in beide gleuven voor een STEMMA QT-stekker (leeg = geen venster)
// afst = afstand van het printje tot de wand (ruimte voor onderdelen op de wandkant, bijv. de laserchip)
// ztop = waar de gleuf ophoudt (standaard tot de voorplaat); lager = met een schuine (45°) bovenkant tegen de wand
module gleuven(u0, u1, z0, z1, t=1.6, lip=1.5, post=1.8, ven=[], afst=0, ztop=zf) {
    for (e = [0,1]) {
        ue = e == 0 ? u0 : u1;  s = e == 0 ? -1 : 1;
        dn = afst+t+0.3+lip;
        difference() {
            union() {
                translate([min(ue + s*(0.3+post), ue - s*lip), -0.01, lid_t]) cube([post+0.3+lip, dn+0.01, ztop-lid_t+0.01]);
                if (ztop < zf)   // 45° wedge back to the wall
                    hull() {
                        translate([min(ue + s*(0.3+post), ue - s*lip), -0.01, ztop]) cube([post+0.3+lip, dn+0.01, 0.01]);
                        translate([min(ue + s*(0.3+post), ue - s*lip), -0.01, ztop + dn]) cube([post+0.3+lip, 0.01, 0.01]);
                    }
            }
            translate([min(ue + s*0.3, ue - s*(lip+1)), afst-0.05, lid_t-1]) cube([0.3+lip+1, t+0.3+0.05, z1+0.15-lid_t+1]);
            if (len(ven) == 2)
                translate([min(ue + s*(0.3+post+1), ue - s*(lip+1)), -1, ven[0]]) cube([post+0.3+lip+2, afst+t+0.3+lip+2, ven[1]-ven[0]]);
        }
    }
}
// schroefpaaltjes onder de voorplaat (printje hangt eronder, chip naar voren; M2x6 van achteren)
module paaltjes(gaten, zb, d=5) for (h = gaten) translate([h[0],h[1],zb]) cylinder(d=d, h=zf-zb+0.01);
module paaltjes_gaten(gaten, zb) for (h = gaten) translate([h[0],h[1],zb-1]) cylinder(d=m2s, h=zf-zb+1+fp-0.8, $fn=16);

// =====================================================================
//  KUIP (alles zit hierin)
// =====================================================================
module kuip_ruw() difference() {
    intersection() { rbox(); translate([-5,-5,lid_t]) cube([L+10, W+10, H]); }
    // bordholte (van het deksel tot de voorplaat; het glas rust tegen de voorplaat)
    translate([bx, by, lid_t-1]) cube([bL, bW, zf-lid_t+1]);
    // sensorkamer
    translate([0,0,lid_t-1]) linear_extrude(zf-lid_t+1) kamer_2d();
    // schermvenster
    translate([wx, wy, zf-1]) rrect(wL, wW, 2, 5);
    // kabelgoot: groef in de +y-wand onder het bord, van de header naar de tussenwand
    translate([goot[0], by+bW-0.01, lid_t-1]) cube([goot[1]-goot[0]+0.01, goot[2]+0.01, goot[3]+1]);
    // kabelsleuf in de tussenwand, open aan de dekselkant: draadjes erin leggen, het deksel sluit hem af
    translate([cx0-2.5, sleuf[0], lid_t-1]) cube([3, W-wt-sleuf[0]+0.01, sleuf[1]+1]);
    // USB-C in de linker eindwand (ruim voor de stekker)
    translate([-1, usb_c[1], usb_z]) rotate([0,90,0]) linear_extrude(gx0+2) offset(1.5) offset(-1.5) square([7.4,13], center=true);
    // PWR (drukstiftje) en speldgaatjes RESET / BOOT in de onderrand
    translate([knoppen[0], -1, knop_z]) rotate([-90,0,0]) cylinder(d=3.8, h=by+1.5, $fn=24);
    translate([knoppen[0], -1, knop_z]) rotate([-90,0,0]) cylinder(d=6.0, h=1+1.6, $fn=32);   // v1.1: verzinking voor de kop
    for (k = [1,2]) translate([knoppen[k], -1, knop_z]) rotate([-90,0,0]) cylinder(d=1.5, h=by+1.5, $fn=12);
    // sensorkop: lens warmtebeeld + venster lasermeter
    translate([cx1-1, mlx_ly, mlx_cz]) rotate([0,90,0]) cylinder(d=mlx_d+0.4, h=wt+2);
    translate([L-wt-1, tof_y-5, tof_cz-3.5]) cube([wt+2, 10, 7]);   // v1.1: ruimer (chip niet precies in het midden)
    // lichtvenster AS7341 + verdieping voor de diffuser
    translate([as_c[0], as_c[1], zf-1]) linear_extrude(H) offset(1.5) offset(-1.5) square([7,7], center=true);
    translate([as_c[0], as_c[1], H-1.2]) linear_extrude(2) offset(1) offset(-1) square([10.4,10.4], center=true);
    // v1.1: gaatje voor het witte LEDje (7,5 mm van de lichtsensor, naar de bordkant), wandje ertussen
    translate([as_c[0]-7.5, as_c[1], zf-1]) cylinder(d=3.2, h=H, $fn=24);
    // ventilatie voorplaat boven de SCD40 en langs de SHT45
    for (i = [-1:1]) translate([scd_s[0]-4, scd_s[1]-1.1+i*3.4, zf-1]) rrect(8, 2.2, 1, 5);
    translate([110, cy1-4, zf-1]) rrect(14, 2.2, 1, 5);
    // inzetmoeren M3
    for (p = m3) translate([p[0], p[1], lid_t-0.01]) cylinder(d=ins_d, h=ins_h+0.5);
}
module kuip_extra() {
    // M3-bussen aan de tussenwand (onder het overstekende glas; schuine bovenkant = print zonder support)
    for (p = [m3[2], m3[3]]) hull() {
        translate([p[0], p[1], lid_t]) cylinder(d=8, h=9);
        translate([cx0-2, p[1]-4, lid_t]) cube([2, 8, 15]);
    }
    // gleuven: lasermeter tegen de eindwand
    multmatrix([[0,-1,0,cx1],[1,0,0,0],[0,0,1,0]]) gleuven(tof_y-tofL/2, tof_y+tofL/2, tof_z0, tof_z0+tofH, afst=tof_afst);
    // gleuven: warmtebeeld (print staat los in de kamer; aan de lenskant voor- en achterlip)
    mlx_gleuven();
    // gleuven: kompas op de tussenwand, BMP390 tegen de -y-wand, SHT45 tegen de +y-wand
    // kompas (GY-271): dunne lipjes (componentjes aan de rand) en de gleuf stopt 1,5 mm boven het printje,
    // zodat de AS7341 erboven vrij hangt
    multmatrix([[0,1,0,cx0],[1,0,0,0],[0,0,1,0]])  gleuven(qmc[0], qmc[1], qmc[2], qmc[3], lip=0.8, ztop=qmc[3]+1.5);
    // DPS310 en SHT45 zonder stekkers (draadjes gesoldeerd): geen vensters nodig
    multmatrix([[1,0,0,0],[0,1,0,cy0],[0,0,1,0]])  gleuven(bmp[0], bmp[1], bmp[2], bmp[3]);
    multmatrix([[1,0,0,0],[0,-1,0,cy1],[0,0,1,0]]) gleuven(sht[0], sht[1], sht[2], sht[3]);
    // paaltjes: AS7341 onder het lichtvenster
    paaltjes(adafruit(as_x, as_y, asL, asW), as_z);
    // SCD40: kokertje (open aan de pinnenkant) + twee aanslagen voor de print
    scd_koker();
}
module scd_koker() {
    sp = 0.3;  wd = 1.2;  zb = scd_top - 1.6 - 0.8;       // tot net onder de print
    difference() {
        translate([scd_x-sp-wd, scd_y+3, zb]) cube([scdW+2*(sp+wd), scdL-3+sp+wd, zf-zb+0.01]);
        translate([scd_x-sp, scd_y+3-1, zb-1]) cube([scdW+2*sp, scdL-3+sp+1, zf-zb+2]);
    }
    // aanslagen: dwarslatje tussen pinnen en kapje, en een langs de verre rand
    translate([scd_x-sp, scd_y+4, scd_top]) cube([scdW+2*sp, 2, zf-scd_top+0.01]);
    translate([scd_x-sp, scd_y+scdL-1.6, scd_top]) cube([scdW+2*sp, 1.6+sp, zf-scd_top+0.01]);
}
// v1.1: dikkere geleiders (het dunne staafje brak af): 2,4 mm lippen, 3 mm buiten de printrand
module mlx_gleuven() for (e = [0,1]) {
    ye = e == 0 ? mlx_y0 : mlx_y1;  s = e == 0 ? -1 : 1;
    lens = e == 1;                                  // aan de lenskant ook een lip aan de voorkant (aan de andere kant zit de stekker)
    dl = 2.4;  buiten = 3.0;  grijp = 1.2;          // lipdikte, breedte buiten de print, hoe ver de lip over de print valt
    x0 = mlx_x - 1.6 - 0.15 - dl;  x1 = lens ? mlx_x + 0.15 + dl : mlx_x - 1.6 - 0.15 + 0.01;
    difference() {
        translate([x0, min(ye + s*(0.3+buiten), ye - s*grijp), lid_t]) cube([x1 - x0, 0.3 + buiten + grijp, zf - lid_t]);
        translate([mlx_x-1.6-0.15, min(ye + s*0.3, ye - s*(grijp+1)), lid_t-1]) cube([1.9, grijp + 1.3, mlx_z0+mlxH+0.15-lid_t+1]);
    }
}
module kuip() difference() {
    union() { kuip_ruw(); kuip_extra(); }
    for (p = m3) translate([p[0], p[1], lid_t-0.01]) cylinder(d=ins_d, h=ins_h+0.5);
    paaltjes_gaten(adafruit(as_x, as_y, asL, asW), as_z);
}

// =====================================================================
//  DEKSEL
// =====================================================================
module deksel() difference() {
    union() {
        intersection() { rbox(); translate([-5,-5,-1]) cube([L+10, W+10, lid_t+1]); }
        // paaltjes onder de messing busjes van het bord
        for (p = bholes) translate([p[0], p[1], lid_t-0.01]) cylinder(d=5.5, h=sz-lid_t+0.01, $fn=32);
        // accu-kuiltje en speaker-kuiltje (lage randjes)
        translate([0,0,lid_t-0.01]) linear_extrude(7) difference() {   // v1.1: rand 7 mm hoog (was 3)
            translate([ax0-1.7, ay0-1.7]) square([aL+3.4, aW+3.4]); translate([ax0-0.5, ay0-0.5]) square([aL+1, aW+1]); }
        translate([0,0,lid_t-0.01]) linear_extrude(spH-0.3) difference() {
            translate([spx-1.7, spy-1.7]) square([spL+3.4, spW+3.4]); translate([spx-0.5, spy-0.5]) square([spL+1, spW+1]); }
        // drukblokjes onder lasermeter en warmtebeeld (houden ze in hun gleuven)
        translate([cx1-1.6-tof_afst, tof_y-4, lid_t-0.01]) cube([1.6+tof_afst, 8, tof_z0-lid_t+0.01]);
        translate([mlx_x-1.6, mlx_y0+9, lid_t-0.01]) cube([1.6, 10, mlx_z0-lid_t+0.01]);
        // drukpaaltje SCD40 (1 mm foam erop): duwt de print tegen de aanslagen
        translate([scd_x+scdW/2, 49.4, lid_t-0.01]) cylinder(d=6, h=scd_top-1.6-1-lid_t+0.01, $fn=32);
        // microfoonschoorsteen (met een ringetje foam tegen het kapje)
        translate([mic[0], mic[1], lid_t-0.01]) cylinder(d=6, h=pcb_z-1.4-lid_t, $fn=32);
        // lipjes die de draadjes in de kabelgoot houden als het deksel dicht gaat
        // v1.1: 2 mm dik met een schuine steunvoet (de dunne vinnetjes van 1,2 mm braken af op de laagnaad)
        for (x = [45, 65, 85]) hull() {
            translate([x-3, by+bW-2.2, lid_t-0.01]) cube([6, 2.0, goot[3]-1]);
            translate([x-3, by+bW-4.2, lid_t-0.01]) cube([6, 4.0, 0.01]);
        }
    }
    // schroeven deksel: M3 verzonken
    for (p = m3) translate([p[0], p[1], -1]) { cylinder(d=3.4, h=lid_t+2, $fn=24); translate([0,0,0.99]) cylinder(d1=6.6, d2=3.2, h=1.7, $fn=32); }
    // bordschroeven M2x12 (kop verzonken in het paaltje)
    for (p = bholes) translate([p[0], p[1], -1]) { cylinder(d=2.3, h=sz+2, $fn=20); cylinder(d=4.4, h=4.5, $fn=28); }
    // speakerrooster
    for (i = [0:1], j = [0:3]) translate([spx+3.6+i*4, spy+3.2+j*3, -1]) cylinder(d=1.8, h=lid_t+2, $fn=16);
    // ventilatie onder de sensorkamer
    for (i = [0:5]) translate([cx0+5, 10+i*8.5, -1]) rrect(14, 2.2, 1, lid_t+2);
    // microfoon: kanaaltje door de schoorsteen + groefje naar de rand (ook vrij als hij op tafel ligt)
    translate([mic[0], mic[1], -1]) cylinder(d=1.8, h=pcb_z, $fn=16);
    translate([-1, mic[1]-1, -0.01]) cube([mic[0]+1, 2, 0.8]);
}

// v1.1: drukstiftje voor de PWR-knop, gaat er VAN BUITENAF in nadat het bord erin zit.
// Liggend printen (2,4 mm dik): kop 5 x 2,4 in de verzinking (Ø 6, 1,6 diep; 0,5 mm slag), schacht 2,8 x 2,4
// door het gat Ø 3,8, en een gespleten weerhaakje (4,4 breed) dat achter de wand klikt (de veertjes buigen
// in het printvlak, dus langs de lagen: breekt niet). Lengtes langs x, vanaf de buitenkant van de kop.
module pwr_stift() {
    dz = 2.4;  kop = 1.0;  bs = by + 0.3 - 0.1;  lp = knop_y - 0.3;
    difference() {
        union() {
            translate([0, -2.5, 0]) cube([kop, 5, dz]);                    // kop
            translate([kop - 0.01, -1.4, 0]) cube([lp - kop + 0.01, 2.8, dz]);   // schacht tot tegen de knop
            linear_extrude(dz) polygon([[bs, -2.2], [bs + 1.6, -1.4], [bs + 1.6, 1.4], [bs, 2.2]]);   // weerhaak
        }
        translate([bs - 2.0, -0.4, -1]) cube([4.6, 0.8, dz + 2]);           // spleet: de helften veren in
    }
}

// =====================================================================
//  onderdelen (alleen voor de weergave)
// =====================================================================
module board() {
    pz = pcb_z;
    color("#0a0a10") translate([gx0,gy0,gz-1.1]) linear_extrude(1.1) offset(6) offset(-6) square([92.44,61]);
    color("#222")    translate([gx0+1.4,gy0+2,pz+1.6]) cube([88,57,gz-1.1-pz-1.6]);
    // foamring tussen glas en voorplaat
    color("#d8d8d8") translate([0,0,gz]) linear_extrude(foam) difference() {
        translate([gx0+1, gy0+1]) square([92.44-2, 61-2]); translate([wx-0.5, wy-0.5]) square([wL+1, wW+1]); }
    color("#1f4fa0") translate([gx0+7.3,gy0+3.3,pz]) cube([92.44-14.6,61-6.7,1.6]);
    for (p = bholes) color("#c9a227") translate([p[0],p[1],sz]) cylinder(d=4,h=pz-sz,$fn=6);
    color("#aaa")    translate([gx0+6,usb_c[1]-4.5,usb_z-1.6]) cube([7.3,9,3.2]);
    for (k = knoppen) color("#eee") translate([k-1.5,knop_y,knop_z-1]) cube([3,2,2]);
    color("#111")    translate([bp(26,51)[0],bp(26,51)[1],hdr_z]) cube([43,6,pz-hdr_z]);
    color("#ccc")    translate([mic[0]-1,mic[1]-1.3,pz-1]) cube([2,2.6,1]);
}
module battery() color("#7f93a8") translate([ax0,ay0,lid_t]) cube([aL,aW,aT]);
module speaker() { color("#e8e8e8") translate([spx,spy,lid_t]) cube([spL,spW,spH]); color("#555") translate([spx+2,spy+1.5,lid_t-0.01]) cube([spL-4,spW-3,0.3]); }
module sensors() {
    // lasermeter
    color("#151515") translate([cx1-1.6-tof_afst, tof_y-tofL/2, tof_z0]) cube([1.6, tofL, tofH]);
    color("#c9a227") translate([cx1, tof_y-2.45, tof_cz-1.25]) cube([0.01, 4.9, 2.5]);
    // warmtebeeld: print + lens + stekker
    color("#1f4fa0") translate([mlx_x-1.6, mlx_y0, mlx_z0]) cube([1.6, mlxL, mlxH]);
    color("#111")    translate([mlx_x, mlx_ly, mlx_cz]) rotate([0,90,0]) cylinder(d=mlx_d, h=mlx_h);
    color("#eee")    translate([mlx_x, mlx_y0+0.5, mlx_cz-4]) cube([5.5, 6, 8]);
    // AS7341 + chip naar voren
    color("#1d1d1d") translate([as_x, as_y, as_z-1.6]) cube([asL, asW, 1.6]);
    color("#c9a227") translate([as_c[0]-1.5, as_c[1]-1, as_z]) cube([3, 2, 0.8]);
    // SCD40 (paars) + kapje naar voren
    color("#7a2a8a") translate([scd_x, scd_y, scd_top-1.6]) cube([scdW, scdL, 1.6]);
    color("#c8c8c8") translate([scd_s[0]-scd_kap/2, scd_s[1]-scd_kap/2, scd_top]) cube([scd_kap, scd_kap, scd_kh]);
    // staande printjes
    color("#3a3a8a") translate([cx0, qmc[0], qmc[2]]) cube([1.6, qmc[1]-qmc[0], qmc[3]-qmc[2]]);
    color("#151515") translate([bmp[0], cy0, bmp[2]]) cube([bmp[1]-bmp[0], 1.6, bmp[3]-bmp[2]]);   // DPS310
    color("#eee") translate([bmp[0]-0.5, cy0+1.6, (bmp[2]+bmp[3])/2-3]) cube([4, 3, 6]);              // stekker
    color("#6a2a9a") translate([sht[0], cy1-1.6, sht[2]]) cube([sht[1]-sht[0], 1.6, sht[3]-sht[2]]);   // SHT45
    color("#eee") translate([sht[0]-0.5, cy1-1.6-3, (sht[2]+sht[3])/2-3]) cube([4, 3, 6]);
}
module onderdelen() { board(); battery(); speaker(); sensors();
    color(C_OR) translate([knoppen[0], 0.1, knop_z - 1.2]) rotate([0,0,90]) pwr_stift(); }

// =====================================================================
//  uitvoer
// =====================================================================
if (part == 1)      translate([0, W, H]) rotate([180,0,0]) kuip();       // voorkant op het bed
else if (part == 2) deksel();                                           // buitenkant op het bed
else if (part == 3) pwr_stift();
else if (view == 0) { color(C_BODY) kuip(); color(C_BODY) deksel();
                      color("#05050a") translate([wx+0.5, wy+0.5, gz-0.2]) cube([wL-1, wW-1, 0.1]); }
else if (view == 1) { color(C_BODY) translate([0,0,-30]) deksel(); onderdelen(); color(C_BODY) translate([0,0,40]) kuip(); }
else if (view == 2) color(C_BODY) kuip();
else if (view == 3) { color(C_BODY) kuip(); onderdelen(); }
else if (view == 4) color(C_BODY) deksel();
else if (view == 5) { color(C_BODY) kuip(); sensors(); }
