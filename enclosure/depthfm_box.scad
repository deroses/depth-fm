// Depth FM enclosure: a two-part snap-fit PLA box.
//
//   Lid:  holds the SparkFun Qwiic Mini ToF Imager (SEN-19013) rigidly under an open window.
//   Base: an open tub. The XIAO, the Dupont wires and the USB plug just get pushed in.
//   Seam: a slot that clamps the flat USB cable when the lid snaps on, plus a pry notch.
//
// Export:  openscad -D 'part="lid"'  -o lid.stl  depthfm_box.scad
//          openscad -D 'part="base"' -o base.stl depthfm_box.scad
// Preview: part = "assembled" | "section" | "lid_underside"
//
// Sensor numbers come from SparkFun's board file (github.com/sparkfun/SparkFun_Qwiic_ToF_Imager_VL53L5CX-Mini).

part = "assembled";
$fn = 64;

/* ---------- things you might tune ---------- */
flat_w   = 5.5;    // flat USB cable width (the slot is this + 0.6)
flat_t   = 1.8;    // flat USB cable thickness. Clamp gap = this - clamp_bite
clamp_bite = 0.4;  // how hard the lid squeezes the cable (0 = no squeeze)
base_extra = 10;   // extra base height for the wiring (the lid doesn't change)
fit      = 0.1;    // clearance between the lid skirt and the base lip, per side: smaller = tighter
bead     = 0.55;   // snap bead on the base lip: bigger = firmer snap (max ~0.6, the groove is 0.62 deep)
groove   = 0.4;    // the lid's snap groove. Keep at 0.4 to match lids printed from earlier versions.
peg_d    = 3.0;    // sensor pegs, into the board's 3.3 mm holes

/* ---------- box ---------- */
L = 56; W = 36; H = 32 + base_extra;  // outside size
wall = 2; floor_t = 1.6; top_t = 1.2; r = 4;
seam = 14 + base_extra;      // base wall height; the lid (18 mm) covers the rest
lip_t = 1.2; lip_h = 4;      // lip on the base that the lid skirt slides over
base_wall = wall + fit + lip_t;  // base wall is thicker than the lid's, so the lip stands on it

/* ---------- sensor board (SEN-19013) ---------- */
sb = [25.4, 12.7, 1.6];      // board
chip = [6.4, 3.0, 1.5];      // VL53L5CX, centered lengthwise, 3.81 mm from the long edge opposite the pins
chip_from_center = 2.54;     // chip offset from the board's center, away from the pin edge
hole_dx = 10.16;             // M3 holes at ±10.16 mm from center, 3.81 mm from center toward the pin edge
hole_dy = -3.81;
win = [13, 6]; chamfer = 45; // window at the plate's underside; widens outward at 45°. Wider only along
                             // the board: across it, the ledge under the board's far edge starts 3.1 mm out.
standoff = chip.z + 0.25;    // gap between plate and board front, for the chip
// In assembled coordinates the chip is at x=y=0, so the board center is at y = -chip_from_center.
bc = [0, -chip_from_center];
z_u = H - top_t;             // underside of the lid plate
z_front = z_u - standoff;    // board front face (chip side, facing up)
z_back = z_front - sb.z;

/* ---------- helpers ---------- */
module rrect(s, rad) { translate([-s.x/2, -s.y/2, 0]) hull() for (x = [rad, s.x - rad], y = [rad, s.y - rad]) translate([x, y, 0]) cylinder(r = rad, h = s.z); }

/* ---------- base ---------- */
lip_o = [L - 2*wall - 2*fit, W - 2*wall - 2*fit];      // lip outer size (fits inside the lid skirt)
bead_z = seam + lip_h - 1.6;
module base() {
  difference() {
    union() {
      rrect([L, W, seam], r);
      translate([0, 0, seam - 0.01]) rrect([lip_o.x, lip_o.y, lip_h + 0.01], r - wall);
      // snap beads on the long sides of the lip
      // profile: 45° underside so it prints without sagging, gentler top as a lead-in for the lid
      for (s = [-1, 1]) translate([0, s * lip_o.y/2, bead_z]) mirror([0, s < 0 ? 1 : 0, 0])
        rotate([90, 0, 90]) linear_extrude(height = 22, center = true)
          polygon([[-0.01, -bead - 0.05], [bead, -0.05], [bead, 0.1], [-0.01, 0.8]]);
    }
    // hollow
    // hollow: the lip's inner face is flush with the wall's inner face, so the lip prints on solid wall
    translate([0, 0, floor_t]) rrect([L - 2*base_wall, W - 2*base_wall, H], r - base_wall);
    // flat cable slot at the seam, on the −X end: through the wall and the lip
    translate([-L/2 - 1, -(flat_w + 0.6)/2, seam - flat_t]) cube([base_wall + 2, flat_w + 0.6, flat_t + lip_h + 1]);
    // pry notch on the +X end
    translate([L/2 - 1.2, -4, seam - 1.4]) cube([2, 8, 2]);
    // recesses for 4 stick-on rubber feet (8 mm)
    for (x = [-L/2 + 7, L/2 - 7], y = [-W/2 + 7, W/2 - 7]) translate([x, y, -0.01]) cylinder(d = 8.4, h = 0.6);
  }
}

/* ---------- lid ---------- */
module lid() {
  difference() {
    translate([0, 0, seam]) rrect([L, W, H - seam], r);
    // hollow under the plate
    translate([0, 0, seam - 0.01]) rrect([L - 2*wall, W - 2*wall, H - seam - top_t + 0.01], r - wall);
    // window, chamfered outward
    e = tan(chamfer) * top_t;
    translate([0, 0, z_u - 0.01]) hull() {
      translate([-win.x/2, -win.y/2, 0]) cube([win.x, win.y, 0.01]);
      translate([-win.x/2 - e, -win.y/2 - e, top_t + 0.01]) cube([win.x + 2*e, win.y + 2*e, 0.01]);
    }
    // snap grooves matching the beads
    for (s = [-1, 1]) translate([0, s * (W/2 - wall), bead_z]) rotate([0, 90, 0]) scale([1, (groove + 0.15) / 0.8, 1]) cylinder(d = 1.8, h = 24, center = true, $fn = 24);
  }
  // cable clamp: a rib on the skirt's bottom edge that presses the cable into the slot
  translate([-L/2, -flat_w/2, seam - clamp_bite]) cube([wall, flat_w, clamp_bite + 0.01]);

  // sensor mount, all hanging from the plate's underside
  translate([bc.x, bc.y, 0]) {
    for (s = [-1, 1]) translate([s * hole_dx, hole_dy, 0]) {
      translate([0, 0, z_front]) cylinder(d = 5.0, h = standoff + 0.01);           // standoff pad (clears the pin pads)
      translate([0, 0, z_back - 2.5]) cylinder(d = peg_d, h = z_front - z_back + 2.51); // peg, 2.5 mm past the board's back
    }
    // ledge along the far long edge (0.7 mm wide: clear of the resistors 1 mm in)
    translate([-sb.x/2 + 3, sb.y/2 - 0.7, z_front]) cube([sb.x - 6, 0.7, standoff + 0.01]);
    // rim around the board so it can't rotate: 1 mm walls, 0.2 mm clearance
    difference() {
      translate([0, 0, z_back]) rrect([sb.x + 2.4, sb.y + 2.4, z_u - z_back + 0.01], 1.2);
      translate([0, 0, z_back - 1]) cube([sb.x + 0.4, sb.y + 0.4, 50], center = true);
      // gap in the rim along the pin edge, where solder joints and the header spacer sit
      translate([-sb.x/2 + 4, -sb.y/2 - 3, z_back - 1]) cube([sb.x - 8, 4, 10]);
    }
  }
}

/* ---------- stand-ins for previews ---------- */
module sensor_board() {
  translate([bc.x, bc.y, 0]) difference() {
    color("#c0392b") translate([-sb.x/2, -sb.y/2, z_back]) cube(sb);
    for (s = [-1, 1]) translate([s * hole_dx, hole_dy, z_back - 1]) cylinder(d = 3.3, h = 5);
  }
  color("#111") translate([-chip.x/2, -chip.y/2, z_front]) cube(chip);
  // Dupont housings on the back of the pin row (GND, 3V3, SDA, SCL)
  color("#222") for (i = [0:3]) translate([bc.x + 6.35 - 2.54*i - 1.27, bc.y - sb.y/2 + 1.27 - 1.27, z_back - 16.5]) cube([2.5, 2.5, 16.5]);
}

C_BASE = "#d9d9d4"; C_LID = "#3b3d42";
if (part == "base") base();
else if (part == "lid") translate([0, 0, H]) rotate([180, 0, 0]) lid();     // print orientation: top face down
else if (part == "assembled") { color(C_BASE) base(); color(C_LID) lid(); sensor_board(); }
else if (part == "exploded") { color(C_BASE) base(); translate([0, 0, 22]) { color(C_LID) lid(); sensor_board(); } }
else if (part == "lid_underside") { rotate([180, 0, 0]) { color(C_LID) lid(); sensor_board(); } }
else if (part == "section") intersection() { union() { color(C_BASE) base(); color(C_LID) lid(); sensor_board(); } translate([-100, bc.y + hole_dy, -10]) cube([200, 100, 100]); }
