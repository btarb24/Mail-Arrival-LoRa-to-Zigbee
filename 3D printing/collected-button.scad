// Low-profile push button that defaults for a 6 x 6 mm tactile switch (Omron / Aratas B3F-1000) but can be adjusted for other sizes.
//
// Strain relief: each wire comes in through the side hole, bends around one side of the
// switch's cradle, is pinched between the cradle and a rib, and bends again to reach
// the two legs on the FAR side. 
//
// Three printed parts: mounting base, bezel, button (loose disc).
// Open in OpenSCAD, then View > Customizer. Units are millimeters.
// Pick "print_plate" (or one part), press F6 to render, F7 to export an STL.
//
// All three parts are laid out so that they print without supports.
// If a combination of sizes is too tight, the case is enlarged to the nearest size
// that works, and the console says so.

/* [What to show] */
part = "assembly"; // [assembly:Assembled, exploded:Exploded, section:Cut in half, print_plate:Everything on the print bed, base:Base only, bezel:Bezel only, button:Button only]

/* [Mounting] */
mounting = "flanges"; // [flanges:A - Flanges outside the case, internal:B - Two holes inside the case, none:C - No holes or flanges]
// Flanges: clearance hole. 4.5 suits a number 8 wood screw
flange_screw_d = 4.5; // [2.5:0.1:5]
// Flanges: width of the flat-head screw's head
flange_head_d = 9; // [5:0.1:10]
// Internal: clearance hole. 3.2 suits a number 4 wood screw. Bigger screws need a bigger case
inside_screw_d = 3.2; // [2:0.1:5]
// Internal: width of the flat-head screw's head
inside_head_d = 6; // [4:0.1:10]

/* [Lid lock] */
// Twist: turn clockwise to lock. Click: tabs snap into holes in the side. Push them in to release
lock = "twist"; // [twist:Twist lock, click:Click lock]
// Click lock: how far each tab catches in its hole. Less is easier to snap
click_catch = 0.4; // [0.2:0.05:0.7]
// Knurling: notches around the lid's edge, for grip. Works with either lock
knurling = true;
// Knurling: how deep each notch is
knurl_depth = 0.4; // [0.2:0.1:1]
// Knurling: how wide each notch is
knurl_width = 2.4; // [0.8:0.1:5]
// Knurling: distance from one notch to the next. Smaller gives more notches
knurl_spacing = 5; // [1.5:0.1:15]

/* [Button] */
// Diameter of the moving button. The case grows with it
button_d = 12; // [12:0.1:80]
// How far the button stands above the bezel. 0 is flush
button_height = 1.5; // [0:0.1:10]
// Depth stops: posts under the button that it lands on just after the click, so that it doesn't rock
depth_stops = true;
// Depth stops: how many, when they stand in a ring under the button's rim. 0 picks by size. Small buttons always get 4, around the switch
stop_count = 0; // [0:Auto, 4:4, 8:8, 12:12, 16:16]
// Depth stops: how far the button goes past the click before it lands. Raise it if the button lands without clicking
stop_past_click = 0.15; // [0:0.01:1]

/* [Case] */
// Fixed ring between the button and the outer edge of the case. Total width = button_d + 2 x bezel_size
bezel_size = 4.4; // [4.4:0.1:30]
// Height of the case's sides, from the wall to the face of the bezel. The least that fits is 9.3
side_height = 9.3; // [9.3:0.1:40]

/* [Switch] */
// Body width: across the two sides WITHOUT legs, which get the full walls
switch_width = 6; // [4:0.05:12]
// Body length: across the two sides WITH legs, from the wire side to the far side
switch_length = 6; // [4:0.05:12]
// Body height without its button
switch_body_h = 3.8; // [3:0.05:5]
// Total height with its button
switch_total_h = 4.25; // [3.5:0.05:10]
// Gap on each side of the switch. Raise it if the switch won't go in, lower it if it is loose
switch_fit = 0.1; // [0:0.05:0.4]
// Width of the two grips that go between the legs
leg_grip_w = 3; // [1.5:0.1:8]

/* [Wires] */
// Outside diameter of one wire, with its insulation
wire_d = 1.5; // [0.8:0.1:2]
// How much narrower than the wire the gap that pinches it is
wire_pinch = 0.3; // [0:0.05:0.8]

/* [Fine tuning for your printer] */
// Gap between the button and the bezel, on each side
button_gap = 0.1; // [0.01:0.01:1]
// Free play over the switch, so that it is never held down
button_play = 0.1; // [0:0.01:0.8]
// Gap between the bezel's lock ring or tabs and the base, on each side. Used by both locks
lock_gap = 0.05; // [0:0.01:0.5]
// How hard the twist lock clicks. 0 is no click
lock_click = 0.2; // [0:0.01:0.3]

/* [Hidden] */
$fn = 96;
eps = 0.01;

// Fixed sizes
floor_t    = 2;     // back plate
bezel_t    = 1.6;   // face of the bezel
rim_t      = 1.2;   // the button's hidden rim
rim_over   = 0.9;   // how far that rim reaches under the bezel
rim_gap    = 0.3;   // room around that rim
lip_t      = 1;     // bezel's downward ring
lip_h      = 4;
wall_t     = 1.6;   // case wall
lug_out    = 0.8;   // twist lock
lug_flat   = 1.2;
lug_w      = 20;    // degrees
twist      = 30;    // degrees
cradle_h   = 3;     // stays below the top of the switch body
cradle_t   = 1.2;
flange_t   = 3;     // flanges stay this size at any button diameter
flange_w   = 17;
flange_gap = 8.1;   // from the case to the screw's center
rib_t      = 1;     // ribs that pinch the wires
rib_w      = 2.4;
rib_h      = 3;
click_travel = 0.25; // the switch's own travel before it clicks (datasheet: 0.15 to 0.45)
stop_t     = 1.6;   // ring of depth stops, measured toward the center
stop_w     = 4;
near_stop  = 1;     // small buttons: how far the stop on the wire side reaches out. Leaves room for the wires
tab_t      = 0.8;   // click lock's springy tabs
tab_w      = 4;
lock_angles = [90, 210, 330];  // the wire hole is at 270, between two locks

// Vertical positions, measured from the wall
min_side = floor_t + switch_total_h + button_play + rim_t + bezel_t;
side_h   = max(side_height, min_side);
lift     = side_h - min_side < 0.1 ? 0 : side_h - min_side;                       // taller cases stand the switch on a pedestal
seat_z   = floor_t + lift;                          // underside of the switch
rest_z   = seat_z + switch_total_h + button_play;   // underside of the button
under_z  = side_h - bezel_t;                        // underside of the bezel, and top of the case wall

// Radii
button_r  = button_d / 2;
hole_r    = button_r + button_gap;
rim_r     = hole_r + rim_over;
cradle_in  = switch_width / 2 + switch_fit;    // x, half the pocket's width
cradle_y   = switch_length / 2 + switch_fit;   // y, half the pocket's length
cradle_r   = cradle_in + cradle_t;
rib_x      = cradle_r + max(0.4, wire_d - wire_pinch);   // inner face of each rib
pad_r      = inside_head_d / 2 + 0.8;
// Room that the lock ring must leave inside: the button's rim, the wires, and any screws
need_rim    = rim_r + rim_gap;
need_ribs   = norm([rib_x + rib_t, rib_w / 2]) + 0.3;
need_wires  = max(norm([cradle_r, cradle_y]) + wire_d + 0.1,
                  cradle_y + cradle_t + wire_d + 1);   // room for legs and wires at each end
need_screws = mounting == "internal" ? rib_x + 2 * pad_r + 0.3 : 0;
min_case_r  = max(need_rim, need_ribs, need_wires, need_screws) + lip_t + lock_gap + wall_t;
case_r   = max(button_r + bezel_size, min_case_r);
inner_r  = case_r - wall_t;
lip_out  = inner_r - lock_gap;
lip_in   = lip_out - lip_t;
lug_z    = under_z - lip_h;                         // bottom of the lock ring

// Depth stops. Posts from the floor, not the sidewall, since the lid's ring and tabs pass along the wall
stop_z   = rest_z - button_play - click_travel - stop_past_click;
stop_r   = rim_r - 0.3;                             // outer face, under the button's hidden rim
// A ring of posts, where it fits outside the wires
ring_fits  = stop_r - stop_t >= max(need_wires, need_ribs);
// Smaller buttons: the two ribs made taller, and a post behind each grip. At least 0.5 mm of each must be under the button
small_fits = max(rib_x, cradle_y + cradle_t) + 0.5 <= rim_r;
ring_stops  = depth_stops && ring_fits;
small_stops = depth_stops && !ring_fits && small_fits;
// why: a multiple of 4 leaves the wires, the far legs and any inside screws clear
stop_n   = stop_count > 0 ? stop_count : 4 * max(1, ceil(2 * PI * stop_r / 4 / 14));
stop_half = stop_w / 2 / stop_r * 180 / PI;
stop_angles = [for (i = [0:stop_n - 1]) let (a = 270 + (i + 0.5) * 360 / stop_n, c = (stop_r - stop_t / 2) * [cos(a), sin(a)])
    if (mounting != "internal" || min(norm(c - [rib_x + pad_r, 0]), norm(c + [rib_x + pad_r, 0])) > pad_r + 2.4) a];

// Click lock: bottom of the tabs.
// why: with flanges, the release holes sit just above them, so the flanges stay whole (Bill's choice)
tab_z    = mounting == "flanges" ? flange_t + 0.1 : floor_t + 0.3;
tab_deg  = tab_w / lip_out * 180 / PI;
hook_out = lock_gap + click_catch;

flange_x = case_r + flange_gap;
inside_x = rib_x + pad_r;

if (side_h > side_height + 0.001)
    echo(str("NOTE: side_height raised to ", side_h, " mm, the least that holds this switch."));
if (case_r > button_r + bezel_size + 0.001)
    echo(str("NOTE: bezel_size raised to ", case_r - button_r, " mm to make room inside the case."));
echo(str("Case ", 2 * case_r, " mm across, ", side_h, " mm tall, ", side_h + button_height, " mm to the top of the button."));
// Rough bending strain of a snap tab. Printed PETG across its layers is comfortable below about 1.5 %
tab_strain = 150 * tab_t * click_catch / pow(under_z - tab_z - 1.2, 2);
easy_side = ceil(10 * (tab_z + 1.2 + bezel_t + sqrt(150 * tab_t * click_catch / 1.25))) / 10;
if (lock == "click") echo(str("Click tabs bend about ", round(tab_strain * 10) / 10, " %",
    tab_strain > 1.5 ? str(". NOTE: that is stiff. Raise side_height to about ", easy_side, " or lower click_catch.") : ", which is comfortable for PETG."));
if (ring_stops || small_stops) echo(str(ring_stops ? len(stop_angles) : 4, " depth stops. The button lands on them after ", rest_z - stop_z, " mm of travel."));
if (depth_stops && !ring_fits && !small_fits) echo("NOTE: no room for depth stops under a button this small with this switch and wire.");
if (mounting == "flanges") echo(str("Wall screws ", 2 * flange_x, " mm apart, ", 2 * (flange_x + flange_w / 2), " mm over the flanges."));
if (mounting == "internal") echo(str("Wall screws ", 2 * inside_x, " mm apart."));

// ---------- helpers ----------

// A pie slice from angle a to angle b
module slice2d(a, b, r) {
    n = 12;
    // why: starts 1 mm out, since slices that meet in a point don't render
    polygon(concat([[cos(b), sin(b)], [cos(a), sin(a)]], [for (i = [0:n]) let (t = a + (b - a) * i / n) r * [cos(t), sin(t)]]));
}

module countersunk(t, screw_d, screw_head_d) {
    translate([0, 0, -eps]) cylinder(d = screw_d, h = t + 2 * eps);
    cone = (screw_head_d - screw_d) / 2;
    translate([0, 0, t - cone]) cylinder(d1 = screw_d, d2 = screw_head_d + 2 * eps, h = cone + eps);
}

// The lock's section: a flat tab with a 45 degree top, so both parts print without supports
// Its sloping top is measured from the bezel's own lug, so 'grow' is the vertical play.
module lug_ring(out, grow) {
    rotate_extrude(convexity = 10)
        polygon([[lip_in + 0.3, lug_z - grow], [out, lug_z - grow],
                 [out, lug_z + lug_flat + grow - (out - lip_out - lug_out)],
                 [lip_in + 0.3, lug_z + lug_flat + grow + (lip_out + lug_out - lip_in - 0.3)]]);
}

// Click lock: one tab's section, with a hook whose top slopes so it prints without supports
module tab_ring() {
    rotate_extrude(convexity = 10) polygon([[lip_out - tab_t, tab_z], [lip_out, tab_z], [lip_out + hook_out, tab_z + 0.9],
        [lip_out + hook_out, tab_z + 1.5], [lip_out, tab_z + 1.85], [lip_out, under_z + eps], [lip_out - tab_t, under_z + eps]]);
}

module sectors(angles, half, r) { for (a = angles) slice2d(a - half, a + half, r); }

// Click lock: the release holes in the case wall
module click_holes() {
    w = tab_deg / 2 + 0.4 / lip_out * 180 / PI;
    translate([0, 0, tab_z + 0.1]) linear_extrude(1.75, convexity = 10) difference() {
        sectors(lock_angles, w, case_r + 3);
        circle(r = inner_r - 0.3);
    }
}

// ---------- base ----------

module plate2d() {
    if (mounting == "flanges")
        offset(r = -6) offset(r = 6) {
            circle(r = case_r);
            hull() for (s = [-1, 1]) translate([s * flange_x, 0]) circle(d = flange_w);
        }
    else circle(r = case_r);
}

// The cradle's walls, seen from above
module cradle2d() {
    // Full walls on the two sides without legs
    for (s = [-1, 1]) translate([s * (cradle_in + cradle_t / 2), 0]) square([cradle_t + eps, 2 * cradle_y], center = true);
    // Narrow grips between the legs
    for (s = [-1, 1]) translate([0, s * (cradle_y + cradle_t / 2)]) square([leg_grip_w, cradle_t + eps], center = true);
}

module cradle() {
    // Pedestal for a taller case
    if (lift > 0.1) translate([0, 0, floor_t - eps]) linear_extrude(lift + 2 * eps, convexity = 10) {
        square([2 * cradle_in + eps, 2 * cradle_y + eps], center = true);
        cradle2d();
    }
    translate([0, 0, seat_z - eps]) difference() {
        linear_extrude(cradle_h, convexity = 10) cradle2d();
        // Lead-in at the top
        translate([0, 0, cradle_h - 0.5]) linear_extrude(0.5 + eps, scale = [(cradle_in + 0.4) / cradle_in, (cradle_y + 0.4) / cradle_y], convexity = 10)
            square([2 * cradle_in, 2 * cradle_y], center = true);
    }
}

// Each wire is pressed down between the cradle's side and one of these
module ribs() {
    for (s = [-1, 1]) translate([s * (rib_x + rib_t / 2), 0, floor_t - eps])
        linear_extrude(small_stops ? max(rib_h, stop_z - floor_t + eps) : rib_h, convexity = 10) square([rib_t, rib_w], center = true);
}

// Posts that the button lands on
module depth_stop_posts() {
    translate([0, 0, floor_t - eps]) linear_extrude(stop_z - floor_t + eps, convexity = 10)
        if (ring_stops) intersection() {
            difference() { circle(r = stop_r); circle(r = stop_r - stop_t); }
            sectors(stop_angles, stop_half, case_r * 2);
        }
        else {
            // One behind each grip. The far one passes between the two soldered legs
            y0 = cradle_y + cradle_t - 0.3;
            w = min(leg_grip_w, 1.6);
            translate([-w / 2, y0]) square([w, max(near_stop + 0.3, stop_r - 0.2 - y0)]);
            translate([-w / 2, -y0 - near_stop - 0.3]) square([w, near_stop + 0.3]);
        }
}

module base() {
    difference() {
        union() {
            linear_extrude(floor_t, convexity = 10) circle(r = case_r);
            if (mounting == "flanges") linear_extrude(flange_t, convexity = 10) difference() {
                plate2d();
                circle(r = case_r - 0.5);
            }
            // Case wall
            linear_extrude(under_z, convexity = 10) difference() { circle(r = case_r); circle(r = inner_r); }
            if (mounting == "internal") for (s = [-1, 1]) translate([s * inside_x, 0, 0])
                cylinder(r = pad_r, h = flange_t);
            ribs();
        }
        // Screws
        if (mounting == "flanges") for (s = [-1, 1]) translate([s * flange_x, 0, 0]) countersunk(flange_t, flange_screw_d, flange_head_d);
        if (mounting == "internal") for (s = [-1, 1]) translate([s * inside_x, 0, 0]) {
            countersunk(flange_t, inside_screw_d, inside_head_d);
            translate([0, 0, flange_t]) cylinder(d = inside_head_d + 0.4, h = 20);   // way in for the screw
        }
        // Twist lock: a way in from the top, then a groove
        if (lock == "click") click_holes();
        else for (a = lock_angles) {
            intersection() {
                lug_ring(lip_out + lug_out + lock_gap, 0.1);
                linear_extrude(100, convexity = 10) slice2d(a - lug_w / 2 - 1.5, a + twist + lug_w / 2 + 1.5, case_r * 2);
            }
            translate([0, 0, lug_z - 0.1]) linear_extrude(100, convexity = 10) intersection() {
                // why: open in the middle, so that this cut can't shorten the ribs
                difference() { circle(r = lip_out + lug_out + lock_gap); circle(r = lip_in - 0.1); }
                slice2d(a + twist - lug_w / 2 - 1.5, a + twist + lug_w / 2 + 1.5, case_r * 2);
            }
        }
        // Wires leave here, at the bottom when mounted
        hole_h = min(2 * wire_d + 0.4, under_z - floor_t - 1);
        translate([0, -inner_r + 1, floor_t]) rotate([90, 0, 0]) linear_extrude(wall_t + 3, convexity = 10) hull() {
            translate([-(wire_d + 0.2), 0]) square([2 * wire_d + 0.4, 0.1]);
            for (s = [-1, 1]) translate([s * (wire_d + 0.2 - 0.6), hole_h - 0.6]) circle(r = 0.6, $fn = 24);
        }
    }
    // Bumps that the locks click over
    if (lock == "twist" && lock_click > 0) for (a = lock_angles) rotate(a + lug_w / 2 + 1 + 0.4 / lip_out * 180 / PI)
        translate([lip_out + lug_out + lock_gap + 0.4 - lock_gap - lock_click, 0, lug_z - 0.1])
            cylinder(r = 0.4, h = lug_flat, $fn = 24);
    cradle();
    if (ring_stops || small_stops) depth_stop_posts();
}

// ---------- bezel ----------

module bezel() {
    difference() {
        union() {
            // Face
            translate([0, 0, under_z]) cylinder(r = case_r, h = bezel_t - 0.6);
            translate([0, 0, side_h - 0.6 - eps]) cylinder(r1 = case_r, r2 = case_r - 0.6, h = 0.6 + eps);
            if (lock == "click") {
                intersection() {
                    tab_ring();
                    linear_extrude(100, convexity = 10) sectors(lock_angles, tab_deg / 2, case_r * 2);
                }
                // Short arcs between the tabs keep the lid centered
                translate([0, 0, under_z - 1]) linear_extrude(1 + eps, convexity = 10) intersection() {
                    difference() { circle(r = lip_out); circle(r = lip_in); }
                    sectors([30, 150, 270], 20, case_r * 2);
                }
            }
            // Three arcs of the lock ring, with their lugs
            else difference() {
                union() {
                    translate([0, 0, lug_z]) cylinder(r = lip_out, h = lip_h + eps);
                    intersection() {
                        lug_ring(lip_out + lug_out, 0);
                        linear_extrude(100, convexity = 10) for (a = lock_angles) slice2d(a - lug_w / 2, a + lug_w / 2, case_r * 2);
                    }
                }
                translate([0, 0, lug_z - 1]) cylinder(r = lip_in, h = lip_h + 2);
                translate([0, 0, lug_z - 1]) linear_extrude(lip_h + 1, convexity = 10) difference() {
                    circle(r = case_r + 5);
                    for (a = lock_angles) slice2d(a - 29, a + 29, case_r * 3);
                }
            }
        }
        translate([0, 0, under_z - 10]) cylinder(r = hole_r, h = 30);
        translate([0, 0, side_h - 0.4]) cylinder(r1 = hole_r, r2 = hole_r + 0.4 + eps, h = 0.4 + eps);
        if (knurling) {
            n = max(3, 3 * round(2 * PI * case_r / 3 / knurl_spacing));
            // why: leaves a strip of edge between notches, so the lid keeps its size
            w = min(knurl_width, 0.8 * 2 * PI * case_r / n);
            if (w < knurl_width) echo(str("NOTE: knurl_width reduced to ", w, " mm to fit the spacing."));
            // A circle that cuts w wide and knurl_depth deep
            kr = (w * w / 4 + knurl_depth * knurl_depth) / (2 * knurl_depth);
            for (i = [0:n - 1]) rotate((i + 0.5) * 360 / n) translate([case_r - knurl_depth + kr, 0, under_z - 1])
                cylinder(r = kr, h = bezel_t + 2, $fn = 48);
        }
    }
}

// ---------- button ----------

module button() {
    edge = min(0.6, button_height > 0 ? 0.6 : 0.3);
    top = side_h + button_height;
    translate([0, 0, rest_z]) {
        cylinder(r = rim_r, h = rim_t);
        cylinder(r = button_r, h = top - rest_z - edge);
        translate([0, 0, top - rest_z - edge - eps]) cylinder(r1 = button_r, r2 = button_r - edge, h = edge + eps);
    }
}

// ---------- the bought switch, for show ----------

module switch() {
    translate([0, 0, seat_z]) {
        color("#333") translate([0, 0, switch_body_h / 2]) cube([switch_width, switch_length, switch_body_h], center = true);
        color("#777") cylinder(d = 3.5, h = switch_total_h);
        color("silver") for (x = [-2.25, 2.25]) translate([x, switch_length / 2 + 1.4, 0.5])
            cube([0.7, 2.8, 0.3], center = true);
        // The two legs nearest the wire hole, cut short
        color("silver") for (x = [-2.25, 2.25]) translate([x, -switch_length / 2 - 0.2, 0.5]) cube([0.7, 0.4, 0.3], center = true);
    }
}

// ---------- layout ----------

module assembled(gap = 0) {
    color("#e9e4d8") base();
    translate([0, 0, gap]) switch();
    translate([0, 0, 2 * gap]) color("#2f6db5") button();
    translate([0, 0, 3 * gap]) color("#e9e4d8") bezel();
}

module bezel_flat()  { translate([0, 0, side_h]) rotate([180, 0, 0]) bezel(); }
module button_flat() { translate([0, 0, -rest_z]) button(); }

if (part == "assembly") assembled();
else if (part == "exploded") assembled(12);
else if (part == "section") difference() { assembled(); translate([0, -200, -1]) cube(400); }
else if (part == "base") base();
else if (part == "bezel") bezel_flat();
else if (part == "button") button_flat();
else if (part == "switch") switch();
else if (part == "raw_bezel") bezel();
else if (part == "raw_button") button();
else {
    base();
    step = (mounting == "flanges" ? max(case_r, flange_w / 2) : case_r) + 5;
    translate([-case_r - 2.5, step + case_r, 0]) bezel_flat();
    translate([rim_r + 2.5, step + case_r, 0]) button_flat();
}
