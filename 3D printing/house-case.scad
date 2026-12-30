// House receiver case (LoRa mailbox sensor): ESP32-C6-DEV-KIT-N8 + stock Wio-E5 mini
// Screws to the face of a 2x4 (89 mm wide): antenna out of the TOP, USB cable into the BOTTOM.
// Seen from the front, the Wio is on the left and the ESP32 on the right.
// Sizes in mm. Change them in the Customizer, F6 to render, F7 to export.

/* [What to show] */
part = "assembly"; // [assembly:Assembled, open:Open case with boards, base:Base only, lid:Lid only]

/* [Case] */
wall = 2.4;
floor_t = 2.4;
lid_t = 2.4;
// Room above the boards for wires and resistors
above_boards = 11;
corner_r = 3;
lid_gap = 0.2;

/* [Boards] */
// Post height. Must be more than the pins stick out under the boards
post_h = 10;
board_t = 1.6;
// Space between the two boards, for the wiring
board_gap = 6;
// Pilot hole for M2 screws straight into the plastic
m2_pilot = 1.6;

/* [Lid screws] */
m3_pilot = 2.7;
m3_clear = 3.4;
// Countersink width for M3 flat heads. 0 = plain holes
lid_csk_d = 6.5;

/* [Antenna jack] */
sma_hole = 7.4;
// Recess outside, so the antenna can screw all the way on
sma_recess_d = 13;
// Wall left at the bottom of that recess
sma_skin = 1.2;

/* [USB opening] */
// Oversized, so the plastic body of almost any USB-C plug fits through
usb_hole_w = 16;
usb_hole_h = 10;

/* [Wall flanges] */
flange_t = 4;
flange_w = 17;
// Same as the collected buttons: #8 flat-head wood screws
flange_screw_d = 4.5;
flange_head_d = 9;
// Holes in from the inside corners. Keeps the screws clear of the antenna and USB cable
flange_inset = 5;

/* [USB cable clip] */
// Small clip on the bottom flange, left of the USB port. Its slot opens up and
// toward you, and narrows downward, so the cable's weight wedges it tighter.
clip_on = true;
// Slot width at the bottom and at the mouth
clip_min = 2.2;
clip_max = 6.8;
clip_depth = 12;
clip_w = 10;
clip_arm = 2.8;
// Distance from the case's left inside wall to the middle of the clip
clip_x = 22;
clip_rib = 0.4;

/* [Vents] */
slit = 0.6;
slit_pitch = 2.6;
slit_count = 9;

/* [Hidden] */
$fn = 48;
e = 0.01;
P = 2.54;
// Wio-E5 mini, from Seeed's board file. Along = from the USB end.
wio_l = 49.97; wio_w = 22.99;
wio_holes = [[12.52,2.50],[12.52,20.47],[47.51,2.62],[47.51,20.47]];
wio_pin1 = 16.19;                        // 12 pins per side
wio_rows = [2.67,20.45];
wio_sma = 9.33;                          // jack centre from the board's right edge
sma_flange = 2.16;                       // jack's square body past the board edge
sma_barrel = 9.96;                       // end of the jack past the board edge
// ESP32-C6-DEV-KIT, from Waveshare's drawing
esp_l = 55; esp_w = 25.4;
esp_holes = [for (a=[1.77,55-1.77], c=[1.8,23.6]) [a,c]];
esp_pin1 = 12;                           // 16 pins per side
esp_usb = 1;                             // socket past the board edge
// ---- layout: X = left to right, Y = up the wall, Z = out from the wall ----
boss = 7;
side = boss + 0.5;
wio_x = side;
esp_x = wio_x + wio_w + board_gap;
W = esp_x + esp_w + side;
esp_y = esp_usb + 0.5;
L = esp_y + esp_l + 1.5;
wio_y = L - 0.3 - sma_flange - wio_l;
bz = floor_t + post_h;                   // underside of the boards
bt = bz + board_t;
H = bt + above_boards;
sma_x = wio_x + wio_w - wio_sma;
sma_z = bz + board_t/2;
usb_x = esp_x + esp_w/2;
usb_z = bt + 1.6;
bosses = [for (x=[boss/2-.1,W-boss/2+.1], y=[boss/2-.1,L-boss/2+.1]) [x,y]];
function wpt(h) = [wio_x + wio_w - h[1], wio_y + h[0]];
function ept(h) = [esp_x + h[1], esp_y + h[0]];
echo(str("Case ", W+2*wall, " wide x ", L+2*wall, " tall x ", H+lid_t, " deep; with flanges ", L+2*wall+2*flange_w, " tall"));

module rbox(x0,y0,x1,y1,z0,z1,r) translate([0,0,z0]) linear_extrude(z1-z0)
  translate([x0+r,y0+r]) offset(r) square([x1-x0-2*r,y1-y0-2*r]);
module ybar(x,z,d,y0,y1) translate([x,y0,z]) rotate([-90,0,0]) cylinder(d=d,h=y1-y0);

// Board post. Trimmed on the side facing the header pins (toward = +1 up, -1 down).
module post(p, toward, near) translate([p[0],p[1],0]) difference() {
  translate([-2.6, toward>0 ? -2.6 : -near, 1]) cube([5.2, 2.6+near, bz-1]);
  translate([0,0,floor_t]) cylinder(d=m2_pilot,h=bz,$fn=24);
}
module posts() {
  for (i=[0:3]) post(wpt(wio_holes[i]), i<2 ? 1 : -1, i<2 ? 2.1 : 1.8);
  // The two ESP32 posts at the USB end have no pins nearby
  for (i=[0:3]) post(ept(esp_holes[i]), i<2 ? 1 : -1, i<2 ? 2.6 : 1.6);
}
module flange(s) {                       // s = -1 bottom, 1 top
  y0 = s<0 ? -wall-flange_w : L+wall-2*corner_r-1;
  fy = s<0 ? -wall-flange_w/2-0.5 : L+wall+flange_w/2+0.5;
  difference() {
    rbox(-wall, y0, W+wall, y0+flange_w+2*corner_r+1, 0, flange_t, corner_r);
    // nothing inside the case
    rbox(0,0,W,L,-1,H,0.8);
    for (x=[flange_inset,W-flange_inset]) translate([x,fy,0]) {
      translate([0,0,-1]) cylinder(d=flange_screw_d,h=9);
      translate([0,0,flange_t-(flange_head_d-flange_screw_d)/2]) cylinder(d1=flange_screw_d,d2=flange_head_d+0.02,h=(flange_head_d-flange_screw_d)/2+0.01);
    }
  }
}
// Clip profile: u = along the slot from its bottom, v = across it (+ toward the arm)
clip_y = -wall-flange_w+3.9+0.71*(clip_arm-2.4);
clip_z = flange_t+0.6+0.71*clip_min/2;
function cp(u,v) = [clip_y+(u-v)*sqrt(0.5), clip_z+(u+v)*sqrt(0.5)];
module clip_part(pts,w) translate([clip_x-w/2,0,0]) rotate([90,0,90]) linear_extrude(w) polygon(pts);
module clip() {
  a = clip_min/2; b = clip_max/2; t = clip_arm; d = clip_depth;
  clip_part([
    cp(0,-a), cp(d,-b), [cp(d,-b)[0],1], [cp(0,a+t)[0],1], cp(0,a+t), cp(d-0.8,b+t-0.3), cp(d,b+t-1.2), cp(d,b+0.6), cp(d-0.8,b-0.25), cp(0,a)], clip_w);
  // ribs across the cable, on both faces of the slot
  for (x=[-3,0,3], m=[-1,1]) translate([clip_x+x,0,0]) hull() for (q=[[0.5,a],[d-1.5,a+(b-a)*(d-1.5)/d]])
    translate([0,cp(q[0],m*q[1])[0],cp(q[0],m*q[1])[1]]) rotate([45,0,0]) rotate([0,45,0]) cube([clip_rib*1.41,0.2,clip_rib*1.41],center=true);
}
module base() difference() {
  union() {
    difference() { rbox(-wall,-wall,W+wall,L+wall,0,H,corner_r); rbox(0,0,W,L,floor_t,H+1,0.8); }
    for (s=[-1,1]) flange(s);
    if (clip_on) clip();
    for (b=bosses) translate([b[0],b[1],1]) {
      cylinder(d=boss,h=H-1);
      translate([b[0]>W/2?0:-boss/2,-boss/2,0]) cube([boss/2,boss,H-1]);
      translate([-boss/2,b[1]>L/2?0:-boss/2,0]) cube([boss,boss/2,H-1]);
    }
    posts();
  }
  for (b=bosses) translate([b[0],b[1],H-10]) cylinder(d=m3_pilot,h=11);
  // antenna notch, open at the top so the Wio drops straight in
  hull() for (z=[sma_z,H+9]) ybar(sma_x,z,sma_hole,L-e,L+wall+e);
  ybar(sma_x,sma_z,sma_recess_d,L+sma_skin,L+wall+1);
  // USB
  hull() for (s=[-1,1], t=[-1,1]) ybar(usb_x+s*(usb_hole_w/2-2),usb_z+t*(usb_hole_h/2-2),4,-wall-e,e);
  // vents, left and right
  for (x=[-wall-1,W-1], i=[0:slit_count-1])
    translate([x, L/2+(i-(slit_count-1)/2)*slit_pitch-slit/2, flange_t+4]) cube([wall+2,slit,H-flange_t-9]);
}
module lid() difference() {
  union() {
    rbox(-wall,-wall,W+wall,L+wall,H,H+lid_t,corner_r);
    // lip inside each wall
    g = lid_gap; b = boss+0.6;
    translate([b,g,H-2]) cube([W-2*b,1.4,2+e]);
    translate([g,b,H-2]) cube([1.4,L-2*b,2+e]);
    translate([W-g-1.4,b,H-2]) cube([1.4,L-2*b,2+e]);
    translate([b,L-g-1.4,H-2]) cube([W-2*b,1.4,2+e]);
    // tongue that closes the antenna notch, with a wider plate behind it
    translate([sma_x-sma_hole/2+g,L-g,sma_z]) cube([sma_hole-2*g,wall+g,H-sma_z+e]);
    translate([sma_x-sma_hole/2-2,L-g-1.4,sma_z+4.2]) cube([sma_hole+4,1.4,H-sma_z-4.2+e]);
  }
  ybar(sma_x,sma_z,sma_hole,L-3,L+wall+1);
  ybar(sma_x,sma_z,sma_recess_d,L+sma_skin,L+wall+1);
  for (b=bosses) translate([b[0],b[1],H]) {
    translate([0,0,-1]) cylinder(d=m3_clear,h=lid_t+2);
    if (lid_csk_d>0) translate([0,0,lid_t-(lid_csk_d-m3_clear)/2]) cylinder(d1=m3_clear,d2=lid_csk_d+0.02,h=(lid_csk_d-m3_clear)/2+0.01);
  }
}
// ---- stand-ins for the real parts (preview and fit checks) ----
module header(x,y,n) { translate([x-1.27,y-1.27,bz-2.54]) cube([2.54,n*P,2.54]);
  for (i=[0:n-1]) translate([x-.32,y+i*P-.32,bz-8.6]) cube([.64,.64,8.6+board_t+1.4]); }
module drilled(o,s,hs) difference() { translate(o) cube(s); for (h=hs) translate([h[0],h[1],bz-1]) cylinder(d=2,h=4,$fn=24); }
module p_wio() {
  color("#1d2a44") drilled([wio_x,wio_y,bz],[wio_w,wio_l,board_t],[for(h=wio_holes) wpt(h)]);
  color("#222") for (r=wio_rows) header(wio_x+wio_w-r, wio_y+wio_pin1, 12);
  color("silver") translate([wpt([27.9,17.5])[0],wio_y+27.9,bt]) cube([12,12,2.5]);
  color("silver") translate([wio_x+wio_w-11.6-4.5,wio_y-1.2,bt]) cube([9,7.3,3.2]);
}
module p_sma() color("gold") { translate([sma_x-3.25,wio_y+wio_l,sma_z-3.25]) cube([6.5,sma_flange,6.5]);
  ybar(sma_x,sma_z,6.35,wio_y+wio_l+sma_flange,wio_y+wio_l+sma_barrel); }
module p_antenna() color("#333") ybar(sma_x,sma_z,11,L+sma_skin+0.3,L+75);
module p_esp() {
  color("#151515") drilled([esp_x,esp_y,bz],[esp_w,esp_l,board_t],[for(h=esp_holes) ept(h)]);
  color("#222") for (r=[1.27,esp_w-1.27]) header(esp_x+r, esp_y+esp_pin1, 16);
  color("silver") translate([usb_x-4.5,esp_y-esp_usb,bt]) cube([9,7.5,3.2]);
  color("silver") translate([usb_x-9,esp_y+29.5,bt]) cube([18,18,3.2]);
  color("#444") translate([usb_x-9,esp_y+47.5,bt]) cube([18,7.5,0.8]);
}
module p_plug() color("#666") { translate([usb_x-7.5,-wall-20,usb_z-4.5]) cube([15,20+wall+esp_y-esp_usb-0.2,9]); }
cable_d = 4.5;                           // example cable
clip_u = (cable_d-clip_min)/(clip_max-clip_min)*clip_depth;
function bez(a,b,c,d,t) = pow(1-t,3)*a+3*pow(1-t,2)*t*b+3*(1-t)*t*t*c+t*t*t*d;
module run(pts) for (i=[0:len(pts)-2]) hull() for (j=[0,1]) translate(pts[i+j]) sphere(d=cable_d,$fn=20);
function cbl(x,y) = [x,y,cp(clip_u,0)[1]];
module p_cable() color("#666") { cy = cp(clip_u,0)[0]; r = clip_x+clip_w/2; l = clip_x-clip_w/2;
  run([for (t=[0:0.05:1.001]) bez([usb_x,-wall-20,usb_z],[usb_x+20,-120,usb_z],cbl(r+6,-120),cbl(r+8,cy-15),t)]);
  run([for (t=[0:0.1:1.001]) bez(cbl(r+8,cy-15),cbl(r+8,cy-3),cbl(r+5,cy),cbl(r,cy),t)]);
  p_cable_grip();
  run([for (t=[0:0.1:1.001]) bez(cbl(l,cy),cbl(l-5,cy),cbl(l-8,cy-3),cbl(l-8,cy-15),t)]);
  run([cbl(l-8,cy-15),cbl(l-8,-130)]);
}
module p_cable_grip() run([cbl(clip_x+clip_w/2+1,cp(clip_u,0)[0]),cbl(clip_x-clip_w/2-1,cp(clip_u,0)[0])]);
module p_wires() translate([wio_x+2,wio_y+1,bt+3.3]) cube([esp_x+esp_w-wio_x-4,L-wio_y-8,above_boards-3.3-2.2]);
module innards() { p_wio(); p_sma(); p_esp(); }

if (part=="base") base();
else if (part=="lid") translate([0,L,H+lid_t]) rotate([180,0,0]) lid();
else if (part=="open") { color("lightsteelblue") base(); innards(); }
else if (part=="assembly") { color("lightsteelblue") base(); color("slategray") lid(); innards(); }
else if (part=="demo") { color("lightsteelblue") base(); color("slategray") lid(); innards(); p_antenna(); p_plug(); }
// used for fit checks
else if (part=="lid_inplace") lid();
else if (part=="p_wio") p_wio();
else if (part=="p_sma") p_sma();
else if (part=="p_esp") p_esp();
else if (part=="p_plug") p_plug();
else if (part=="p_antenna") p_antenna();
else if (part=="p_wires") p_wires();
else if (part=="p_driver") for (x=[flange_inset,W-flange_inset], y=[-wall-flange_w/2-0.5,L+wall+flange_w/2+0.5]) translate([x,y,flange_t]) cylinder(d=9,h=60);
else if (part=="p_cable_grip") p_cable_grip();
else if (part=="p_cable") p_cable();
else if (part=="stud") { color("burlywood") translate([W/2-44.5,-135,-38]) cube([89,L+200,38]); color("lightsteelblue") base(); color("slategray") lid(); innards(); p_antenna(); p_plug(); p_cable(); }
else if (part=="gripview") { color("lightsteelblue") base(); color("slategray") lid(); p_plug(); p_cable(); }
