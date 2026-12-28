// Package hut electronics box (LoRa mailbox sensor)
// FRONT = USB, LEDs, wake button.  REAR = antenna and JST plugs.
// The perfboard hangs copper side UP, with the Wio, JSTs and parts underneath.
// Seen from the front, left to right: USB, speaker, LEDs, wake button.
// Sizes in mm. Change them in the Customizer, F6 to render, F7 to export.

/* [What to show] */
part = "assembly"; // [assembly:Assembled preview with parts inside, open:Open box with parts inside, base:Base only, lid:Lid only, template:Perfboard drill template, plug:USB port plug (TPU), bottom:Underside preview]

/* [Case] */
wall = 2.4;
floor_t = 2.4;
lid_t = 2.4;
// Clear height inside, floor to lid
inside_h = 28;
corner_r = 3;
// Gap between the lid's lip or tongues and the base
lid_gap = 0.2;

/* [Screws] */
// 2.7 = M3 screw straight into PETG. 4.0 = typical M3 heat-set insert
m3_pilot = 2.7;
// Clearance hole for M3
m3_clear = 3.4;
// Lid countersink width, for M3 flat-head (90 degree) screws. 0 = plain holes
lid_csk_d = 6.5;

/* [Perfboard and Wio] */
board_len = 90.3;
// Not measured yet. Only affects the preview and drill template
board_w = 44;
board_t = 1.6;
// Column 16 pin line to the inside of the rear wall
rear_gap = 8.4;
// Empty space between the Wio's USB jack and the front wall
usb_gap = 1.0;
// Perfboard to the centre of the antenna jack
sma_z = 3.3;
sma_hole = 7.4;
// JST sockets as measured: height, and pins to the open edge
jst_h = 5.8;
jst_reach = 7;
// Column the JST pins are soldered in. The same print fits 16 or 17
jst_col = 17; // [16, 17]
// Gap around the JST sockets
jst_gap = 0.4;
usb_hole_w = 14;
usb_hole_h = 8.5;

/* [Wake button] */
button_hole = 16.1;
// Nut, flat to flat
nut_af = 19;

/* [LEDs] */
led_hole = 3.25;
// Pocket on the inside for the LED's rim
led_rim = 4.0;
// Yellow above, green below
led_spacing = 10;

/* [Battery holder] */
batt_len = 34;
batt_w = 16.5;
batt_hole_spacing = 15;
batt_pad_h = 5.6;

/* [Speaker] */
// The speaker stands on edge, pins up, facing the grille
buz_len = 19.25;
buz_w = 15.25;
buz_pcb_t = 1.6;
// Top of the speaker to the back of its PCB
buz_h = 11;
// Room in front of the speaker, needed to tilt it in
buz_front = 3.5;
// Room behind the PCB for solder joints
buz_back = 3;
// Clips: thickness (springiness), hook size, and gap to the PCB
clip_t = 1.6;
clip_hook = 0.8;
clip_gap = 0.15;

/* [Speaker light walls] */
light_wall = 1.2;
// Third wall, between the speaker and the battery
speaker_back_wall = true;
// Radius of the round grille
grille_r = 8;
grille_pitch = 2.4;

/* [Vents] */
// Width of the vent slits. 0.6 is about the thinnest that prints open
slit = 0.6;
slit_pitch = 2.6;

/* [Keyholes] */
// Entry hole, must pass the screw head (#8 pan head is about 8.2)
key_head = 9.5;
// Slot, must pass the screw shank (#8 is about 4.2)
key_slot = 4.8;
// Room for the screw head's height
key_head_h = 3.6;
key_travel = 9;
key_spacing = 100;

/* [Hidden] */
$fn = 48;
e = 0.01;
P = 2.54;
// ---- layout ----
// Worked out from the wake button's end, then everything is mirrored at the
// bottom of the file, so the button ends up on the right seen from the front.
// Origin = inside front corner at the button end, z = 0 is the underside.
D = rear_gap + 11*P + 17.4 + usb_gap;    // inside depth, set by the Wio
boss = 7;                                // lid screw boss
post_d = 7;
post_out = 7;                            // post centre, past the last row of holes
nut_r = nut_af/2/cos(30);
bezel_r = 17.75/2;
btn_x = boss + 1.2 + nut_r;
// The LEDs sit exactly halfway between the button's rim and the nearest slit
led_room = 7.5;                          // LED centre to either one
led_x = btn_x + bezel_r + led_room;
grille_edge = 3*grille_pitch + slit/2;
buz_cx = led_x + led_room + grille_edge; // speaker centre line
buz_side = buz_w/2 + clip_gap + clip_t + 1.4;   // half the chamber: clip plus room to spring
wall_a = buz_cx - buz_side - light_wall; // light wall, LED side
wall_b = buz_cx + buz_side;              // light wall, board side
buz_yb = buz_front + buz_h;              // back face of the speaker PCB
wall_c = buz_yb + buz_back;              // light wall, battery side
batt_y = wall_c + light_wall + 0.6;
board_x = wall_b + light_wall + 1;       // perfboard, row 1 end
row1 = board_x + (board_len - 27*P)/2;
rear_boss_x = board_x - 0.9 - boss/2;    // middle rear lid screw, in the gap beside the perfboard
batt_cx = rear_boss_x - boss/2 - 0.8 - batt_w/2;
W = board_x + board_len + 0.7 + boss;    // inside width
H = floor_t + inside_h;                  // top of base walls
mid = (H + lid_t)/2;                     // middle of the closed case
btn_z = mid;
// The USB sits lower than the antenna jack on the Wio itself, so the pair is
// centred: one ends up just above the middle and the other just below.
usb_drop = P + 1.6 + 1.6;                // perfboard to centre of USB jack
bf = mid + (sma_z + usb_drop)/2;         // underside (part side) of perfboard
bt = bf + board_t;                       // copper side
sma_h = bf - sma_z;
usb_z = bf - usb_drop;
function rx(n) = row1 + (n-1)*P;
function cy(n) = D - rear_gap + (n-16)*P;
sma_x = rx(21) + 10.9;
usb_x = rx(21) + 8.75;
jst_x0 = rx(5.5) - 7.5/2;  jst_x1 = rx(15) + 15/2;
collar = 2.6;                            // how far the JST collar reaches inward
key_y = D/2;
key_x1 = 9;                              // resting position of one screw
posts = [for (x=[rx(1)-post_out, rx(28)+post_out], c=[2,16]) [x, cy(c)]];
bosses = [[boss/2-.1,boss/2-.1],[W-boss/2+.1,boss/2-.1],[boss/2-.1,D-boss/2+.1],[W-boss/2+.1,D-boss/2+.1]];
// Middle lid screws, hung from the long walls: [x, screw centre from wall, reach from wall, rear?]
// The front one is shallower because the perfboard passes in front of it.
mid_bosses = [[W/2,2.5,5.2,false],[rear_boss_x,boss/2-.1,boss,true]];
lid_screws = concat(bosses, [for (m=mid_bosses) [m[0], m[3] ? D-m[1] : m[1]]]);
batt_holes = [for (s=[-1,1]) [batt_cx, batt_y + batt_len/2 + s*batt_hole_spacing/2]];
echo(str("Outside size: ", W+2*wall, " wide x ", D+2*wall, " deep x ", H+lid_t, " tall"));
echo(str("Case middle ", mid, ", antenna centre ", sma_h, ", USB centre ", usb_z));

echo(str("LED centre to button rim ", led_x-btn_x-bezel_r, ", LED centre to nearest slit ", buz_cx-grille_edge-led_x));

module rbox(x0,y0,x1,y1,z0,z1,r) translate([0,0,z0]) linear_extrude(z1-z0)
  translate([x0+r,y0+r]) offset(r) square([x1-x0-2*r,y1-y0-2*r]);
module ybar(x,z,d,y0,y1) translate([x,y0,z]) rotate([-90,0,0]) cylinder(d=d,h=y1-y0);

// Post for a middle lid screw. The 45 degree underside prints without supports.
module mid_boss(m) translate([m[0],m[3]?D:0,0]) mirror([0,m[3]?1:0,0]) translate([-boss/2,0,0]) rotate([90,0,90])
  linear_extrude(boss) polygon([[-1,H],[m[2],H],[m[2],H-10.5],[0,H-10.5-m[2]],[-1,H-10.5-m[2]]]);
module keypocket(x) {                    // solid shell around a keyhole
  translate([x-key_slot/2-2.4-key_head/4, key_y-key_head/2-1.6, 0])
    cube([key_travel+key_head+key_slot/2+3.0, key_head+3.2, floor_t+key_head_h+1.6]);
}
module keycut(x) {
  // entry hole through the floor, slot, then head room above them
  translate([x+key_travel,key_y,-e]) cylinder(d=key_head,h=floor_t+2*e);
  hull() for (d=[0,key_travel]) translate([x+d,key_y,-e]) cylinder(d=key_slot,h=floor_t+2*e);
  hull() for (d=[0,key_travel]) translate([x+d,key_y,floor_t]) cylinder(d=key_head,h=key_head_h);
  // weep slits at floor level, through both long sides of the pocket
  for (i=[0:4]) translate([x+i*2.4-slit/2,key_y-key_head/2-3,floor_t]) cube([slit,key_head+6,2.4]);
}
module slitrow(n) for (i=[0:n-1]) translate([(i-(n-1)/2)*slit_pitch,0,0]) children();

module openings() {                      // rear wall notches, open at the top
  translate([jst_x0-jst_gap,D-collar-1,bf-jst_h-jst_gap]) cube([jst_x1-jst_x0+2*jst_gap,wall+collar+2,H]);
  hull() for (z=[sma_h,H+5]) ybar(sma_x,z,sma_hole,D-e,D+wall+e);
}
module sma_recess() ybar(sma_x,sma_h,14,D+wall-0.8,D+wall+1);

module lightwalls() difference() {
  union() {
    for (x=[wall_a,wall_b]) translate([x,-0.5,1]) cube([light_wall,wall_c+light_wall+0.5,H-1.3]);
    if (speaker_back_wall) translate([wall_a,wall_c,1]) cube([wall_b-wall_a+light_wall,light_wall,H-1.3]);
  }
  // gap at the top for the two speaker wires, on the board side
  translate([wall_b-1,wall_c-4,H-4]) cube([light_wall+2,4,5]);
}

module speaker_mount() {
  yf = buz_yb - buz_pcb_t;               // front face of the PCB
  w = buz_w/2 + clip_gap;
  // groove for the PCB's bottom edge, opened toward the front so it can tilt
  translate([buz_cx-w-0.5,0,0]) rotate([90,0,90]) linear_extrude(2*w+1) {
    polygon([[yf-1.9,1],[yf-1.9,floor_t+1.4],[yf-0.9,floor_t+1.4],[yf-0.15,floor_t+0.1],[yf-0.15,1]]);
    translate([buz_yb+0.16,1]) square([1.2,floor_t+1.2]);
  }
  for (m=[0,1]) translate([buz_cx,0,0]) mirror([m,0,0]) {
    // rib on the wall that the PCB's back corner rests against
    translate([buz_w/2-2.6,buz_yb+0.1,1]) cube([2,buz_back+0.2,floor_t+buz_len-1]);
    // springy clip, standing free from the floor beside the PCB
    translate([w,buz_yb-buz_pcb_t-2.2,1]) cube([clip_t,buz_pcb_t+4.2,H-6]);
    // hook: sloped underneath to print, sloped in front to guide the PCB in
    hull() {
      translate([w,yf-2.2,floor_t+buz_len-4.4]) cube([0.01,2.2-clip_gap,4.4]);
      translate([w-clip_hook-clip_gap,yf-0.75,floor_t+buz_len-3.2]) cube([1,0.6,2.2]);
    }
    // catch over the PCB's top corner, sloped above so the speaker clicks in from the top
    hull() {
      translate([w-clip_hook,yf-0.1,floor_t+buz_len+0.2]) cube([1,buz_pcb_t+0.1,0.5]);
      translate([w,yf-0.1,floor_t+buz_len+0.2]) cube([1,buz_pcb_t+0.1,2.2]);
    }
  }
}

module base() difference() {
  union() {
    difference() {
      rbox(-wall,-wall,W+wall,D+wall,0,H,corner_r);
      rbox(0,0,W,D,floor_t,H+1,0.8);
    }
    for (p=bosses) translate([p[0],p[1],1]) {
      cylinder(d=boss,h=H-1);
      // square the boss into its corner
      sx = p[0]<W/2 ? -1 : 1; sy = p[1]<D/2 ? -1 : 1;
      translate([sx>0?0:-boss/2, -boss/2,0]) cube([boss/2,boss,H-1]);
      translate([-boss/2, sy>0?0:-boss/2,0]) cube([boss,boss/2,H-1]);
    }
    for (m=mid_bosses) mid_boss(m);
    for (p=posts) translate([p[0],p[1],1]) { cylinder(d=post_d,h=bf-1); translate([0,0,floor_t-1]) cylinder(d1=12,d2=post_d,h=4); }
    for (p=batt_holes) translate([p[0],p[1],1]) cylinder(d=9,h=floor_t+batt_pad_h-1);
    for (s=[-1,1]) translate([batt_cx-6, batt_y+batt_len/2+s*(batt_len/2-2.5)-1.2,1]) cube([12,2.4,floor_t+batt_pad_h-1]);
    // collar around the JST sockets, so the gap stays closed where they sit
    translate([jst_x0-jst_gap-1.6,0,0]) rotate([90,0,90]) linear_extrude(jst_x1-jst_x0+2*jst_gap+3.2)
      polygon([[D+0.5,bf],[D-collar,bf],[D-collar,bf-jst_h-jst_gap-1.4],[D,bf-jst_h-jst_gap-1.4-collar],[D+0.5,bf-jst_h-jst_gap-1.4-collar]]);
    speaker_mount();
    lightwalls();
    keypocket(key_x1); keypocket(key_x1+key_spacing);
  }
  openings(); sma_recess();
  for (p=lid_screws) translate([p[0],p[1],H-10]) cylinder(d=m3_pilot,h=11);
  for (p=posts) translate([p[0],p[1],bf-9]) cylinder(d=m3_pilot,h=10);
  for (p=batt_holes) translate([p[0],p[1],1]) cylinder(d=m3_pilot,h=30);
  keycut(key_x1); keycut(key_x1+key_spacing);
  // front wall
  ybar(btn_x,btn_z,button_hole,-wall-e,e);
  for (s=[-1,1]) { ybar(led_x,mid+s*led_spacing/2,led_hole,-wall-e,e); ybar(led_x,mid+s*led_spacing/2,led_rim,-1,e); }
  translate([usb_x,-wall-e,usb_z]) rotate([-90,0,0]) linear_extrude(wall+2*e) offset(2.5) square([usb_hole_w-5,usb_hole_h-5],center=true);
  // round speaker grille made of vertical slits
  for (i=[-3:3]) let (h=2*sqrt(max(1,pow(grille_r,2)-pow(i*grille_pitch,2))))
    translate([buz_cx+i*grille_pitch-slit/2,-wall-e,mid-h/2]) cube([slit,wall+2*e,h]);
  // vents, both ends
  for (x=[-wall-e,W-e]) translate([x,D/2,floor_t+5]) rotate([0,0,90]) translate([0,-wall-2*e,0])
    slitrow(13) translate([-slit/2,0,0]) cube([slit,wall+2*e,17]);
}

module lid() difference() {
  union() {
    hull() { rbox(-wall,-wall,W+wall,D+wall,H,H+lid_t-0.8,corner_r); rbox(-wall+.8,-wall+.8,W+wall-.8,D+wall-.8,H,H+lid_t,corner_r-.8); }
    difference() {                       // lip
      rbox(lid_gap,lid_gap,W-lid_gap,D-lid_gap,H-2.2,H+0.5,0.8);
      rbox(1.6,1.6,W-1.6,D-1.6,H-3,H,0.5);
      for (p=bosses) translate([p[0]-boss/2-.4,p[1]-boss/2-.4,H-5]) cube([boss+.8,boss+.8,5]);
      for (m=mid_bosses) translate([m[0]-boss/2-.4, m[3]?D-m[2]-.4:-1, H-5]) cube([boss+.8,m[2]+1.4,5]);
      for (x=[wall_a,wall_b]) translate([x-0.4,-1,H-5]) cube([light_wall+.8,4,5]);
    }
    // tongues that close the rear notches, with a wider backing inside
    difference() {
      union() {
        translate([jst_x0-jst_gap+lid_gap,D-1.6,bf+0.3]) cube([jst_x1-jst_x0+2*jst_gap-2*lid_gap,wall+1.55,H-bf-0.3+0.5]);
        translate([jst_x0-3,D-collar,bf+0.3]) cube([jst_x1-jst_x0+6,collar-0.05-lid_gap,H-bf-0.3+0.5]);
        translate([sma_x-sma_hole/2+lid_gap,D-1.6,sma_h+2.2]) cube([sma_hole-2*lid_gap,wall+1.55,H-sma_h-2.2+0.5]);
        translate([sma_x-sma_hole/2-2.4,D-1.6,sma_h+4.2]) cube([sma_hole+4.8,1.55-lid_gap,H-sma_h-4.2+0.5]);
      }
      ybar(sma_x,sma_h,sma_hole-0.4,D-e,D+wall+1);
      translate([sma_x-10,D-5,sma_h-6]) cube([20,5,9.8]);   // clears the jack's square body
      sma_recess();
    }
  }
  for (p=lid_screws) translate([p[0],p[1],H-5]) cylinder(d=m3_clear,h=20);
  // 90 degree countersinks, carried on past the top face for a clean cut
  if (lid_csk_d > m3_clear) let (dep=(lid_csk_d-m3_clear)/2) for (p=lid_screws)
    translate([p[0],p[1],H+lid_t-dep]) cylinder(d1=m3_clear,d2=lid_csk_d+1,h=dep+0.5);
}

module template() {
  end_w = 7.6; side_w = 3.6; brace = 11;  // frame widths and corner triangles
  gx = (board_len-27*P)/2; gy = (board_w-16*P)/2;
  linear_extrude(2) difference() {
    square([board_len,board_w]);
    // middle opening with its four corners cut off, which leaves the triangles
    polygon([[end_w+brace,side_w],[board_len-end_w-brace,side_w],[board_len-end_w,side_w+brace],[board_len-end_w,board_w-side_w-brace],
             [board_len-end_w-brace,board_w-side_w],[end_w+brace,board_w-side_w],[end_w,board_w-side_w-brace],[end_w,side_w+brace]]);
    translate([gx,gy]) {
      for (r=[0,27], c=[0,16]) translate([r*P,c*P]) circle(d=1.3);
      for (x=[-post_out,27*P+post_out], c=[1,15]) translate([x,c*P]) circle(d=3.3);
    }
  }
}

module plug() {
  translate([0,0,0]) linear_extrude(1.8) offset(3) square([usb_hole_w-2,usb_hole_h-2],center=true);
  translate([0,0,1.7]) linear_extrude(wall+0.1) offset(2.4) square([usb_hole_w-5,usb_hole_h-5],center=true);
  hull() { translate([0,0,1.8+wall]) linear_extrude(.3) offset(2.8) square([usb_hole_w-5,usb_hole_h-5],center=true);
           translate([0,0,1.8+wall+.6]) linear_extrude(.1) offset(2.1) square([usb_hole_w-5,usb_hole_h-5],center=true); }
  translate([-3,usb_hole_h/2+1,0]) cube([6,5,1.4]);  // pull tab
}

// ---- stand-ins for the real parts (never exported) ----
// Drawn with the parts hanging under the board, as they do in the box.
module p_board() translate([board_x,cy(9)-board_w/2,bf]) difference() {
  cube([board_len,board_w,board_t]);
  for (p=posts) translate([p[0]-board_x,p[1]-cy(9)+board_w/2,-1]) cylinder(d=3.4,h=5);
}
module p_pads() for (r=[1:28], c=[1:17]) translate([rx(r)-.8,cy(c)-.8,bt]) cube([1.6,1.6,0.15]);
module p_wio() { translate([rx(21)-2.6,cy(5)-15.9,bf-P-1.6]) cube([23,49.5,1.6]);
  translate([usb_x-4.5,cy(5)-17.4,usb_z-1.6]) cube([9,7.3,3.2]);
  translate([rx(21)+5,cy(9),bf-P-3.8]) cube([11,11.5,2.2]);
  for (r=[21,28]) translate([rx(r)-1.2,cy(5)-1.2,bf-P]) cube([2.4,11*P+2.4,P]); }
module p_sma() { translate([sma_x-3.1,cy(16)+5.8,sma_h-3.1]) cube([6.2,2.2,6.2]); ybar(sma_x,sma_h,6.35,cy(16)+8,cy(16)+15.8); }
module p_jst() for (j=[[5.5,7.5],[9.5,12.5],[15,15]]) translate([rx(j[0])-j[1]/2+0.05,cy(jst_col)+jst_reach-9.3,bf-jst_h]) cube([j[1]-0.1,9.3,jst_h]);
module p_button() { ybar(btn_x,btn_z,17.75,-wall-2.5,-wall); ybar(btn_x,btn_z,15.75,-wall,-wall+22);
  translate([btn_x,0,btn_z]) rotate([-90,0,0]) cylinder(d=2*nut_r,h=3,$fn=6);
  for (s=[-1,1]) ybar(btn_x+s*3.5,btn_z,2,-wall+22,-wall+45); }
module p_led(s) translate([led_x,0,mid+s*led_spacing/2]) { rotate([-90,0,0]) { translate([0,0,-wall-1.5]) cylinder(d=3.1,h=wall+.5); translate([0,0,-1]) cylinder(d=3.5,h=1); for (d=[-1.27,1.27]) translate([d,0,0]) cylinder(d=.6,h=9); }
  translate([0,-wall-1.5,0]) sphere(d=3.1); }
module p_batt() { translate([batt_cx-batt_w/2,batt_y,floor_t+batt_pad_h]) difference(){ cube([batt_w,batt_len,14]); translate([2,2,2]) cube([batt_w-4,batt_len-4,20]); }
  ybar(batt_cx,floor_t+batt_pad_h+9.5,14.5,batt_y+4,batt_y+29); }
module p_buz() translate([buz_cx,buz_yb,floor_t]) {
  translate([-buz_w/2,-buz_pcb_t,0]) cube([buz_w,buz_pcb_t,buz_len]);
  ybar(0,buz_len-10,12,-buz_h,-buz_pcb_t);
  for (i=[-1:1]) translate([i*P-.3,-buz_pcb_t-1.6,buz_len-2]) cube([.6,.6,9]);
  translate([-3.8,-buz_pcb_t-2.5,buz_len-2.5]) cube([7.6,2.5,2.5]);
}
module p_misc() translate([rx(1),cy(1),bf-9]) cube([18*P,14*P,9]);   // room kept for loose parts, rows 1-19
module p_wires() translate([board_x+9,cy(1),bt]) cube([board_len-18,16*P,6.5]);  // room kept for wiring on top
module innards() { color("tan") p_board(); color("#b87333") p_pads(); color("#222") p_wio(); color("gold") p_sma(); color("ivory") p_jst(); color("red") p_button(); color("yellow") p_led(1); color("lime") p_led(-1); color("steelblue") p_batt(); color("#444") p_buz(); }
module flip() translate([W,0,0]) mirror([1,0,0]) children();

if (part=="base") flip() base();
else if (part=="lid") translate([0,D,H+lid_t]) rotate([180,0,0]) flip() lid();
else if (part=="template") template();
else if (part=="plug") plug();
else if (part=="open") flip() { color("silver") base(); innards(); }
else if (part=="bottom") rotate([180,0,0]) flip() color("silver") base();
else if (part=="assembly") flip() { color("silver") base(); color("slategray") lid(); innards(); }
// used for fit checks
else flip() {
  if (part=="lid_inplace") lid();
  if (part=="p_board") p_board();
  if (part=="p_pads") p_pads();
  if (part=="p_wio") p_wio();
  if (part=="p_sma") p_sma();
  if (part=="p_jst") p_jst();
  if (part=="p_button") p_button();
  if (part=="p_yel") p_led(1);
  if (part=="p_grn") p_led(-1);
  if (part=="p_batt") p_batt();
  if (part=="p_buz") p_buz();
  if (part=="p_misc") p_misc();
  if (part=="p_wires") p_wires();
}
