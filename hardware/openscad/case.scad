// 
// BUG: More tolerance for pin and knob
// BUG: Case is very hard to print
//
// changes are:
// * added tolerances for front plate and for M2 screw holes
// * made support for mounting LCD module securely and squarely
// * recessed LCD into front plate, moving it closer to the glass
// * made mount for glass, avoiding the use of glue 
// * changed USB contacts BUG: revise
// * removed recess for bezel in front plate
// * BUG: recesses for cabinet feet?
// * support for one knob to operate the button on the module
//

//import("../stl/Bezel.stl");
//import("../stl/Front Plate.stl");
//import("../stl/Case and mounting points.stl");

tol = 0.1;
stol = 0.2; // tolerance for screws

// watch glass dimensions. can be domed or flat 
glass_dia = 34.0;
glass_hgt = 1.0;

M2 = 2.0+2*stol;
M2insert = 3.5; // was 3.1. M2 inserts exist as 3.2 and 3.5
M2thread = 2.0-0.05;
M2head = 4.0+2*tol;

cwall = 2.5; // case wall
bmxy = 14.37; // bezel mounting screws
fmxy = 5; // front mounting screws from edge
fx = 60; // front size
fy = 50;
pad_dia = 6.0;

rdc = 0.8; // case corner radius
rfr = 2.0; // radius front lip

// LCD dimensions
lcd_aperture = 33.6; // (was 32.92, 33.2)
lcd_dia = 36.4; // (was 35.4, 35.8, 36.0)
lcd_hgt = 2.0; // height of recess
lcd_pdw = 16.9; // contact pad (was 17.0)
lcd_pdd = 39.0;
pcb_dia = 38.0; // with some margin (was 38.0)
pcb_dia2 = 37.4; // fine tuning of pcb_dia
pcb_hgt = 6.3; // includng lcd_hgt
button_dx = 11.6; // was 12
button_dy = 10.0; // was 9

// knob on front panel, 0 if disable
knob_dia = 5.0;
knob_offset = 6.0; // for aestetics

// internal lever
lvw = 3.5; 
lvh = 4.0;
lva = -121;
//lvl = 46.2;
lvl = lvw + (fx/2-fmxy + button_dx) / -sin(lva); // align with mounying screw
axle = 2.5;

// BUG: USB may need fine tuning
usbm = 16; // distance between mounting holes
usbx = 10.5;
usby = 4.0+2*tol;

dd = 1*0.01;

if (0) { // ALL
    translate([0,0,9.1+cwall]) case(); 
    translate([-60,50,0]) bezel(); 
    translate([0,50,2.5-2.0]) rotate([180,0,0]) front(); 
    translate([60,50,0]) rotate([180,0,0]) backplate(); 
    translate([60,0,19]) lever();
}

if (0) case();

translate([0,-15.98,23.32]) rotate([70,0,0]) {
    if (0) bezel(); 
    if (1) front(); 
    if (0) backplate(); 
    if (0) lever();
    if (0) knob();
}

    
module case() {
    if (1) difference () {
        case_front();
        case_front(0);
    }
    if (1) {
        difference () {
            case_rear();
            case_rear(0);
        }    
        case_add();
    }
}

module rcylinder(r, h) 
{
    translate([0, 0, r]) {
        sphere(r=r, $fn=30);
        cylinder(r=r, h=h-2*r, $fn=30);
    }
    translate([0, 0, h-r]) {
        sphere(r=r, $fn=30);
    }
}

module case_front (w = cwall) {
    // full volume
    translate([-60/2-w,0,0]) {
            hull() { // front half
            translate([0, -25+rdc, -9.1-w]) 
                translate([0,-rdc+(w==0?dd:0),0]) cube([w+fx+w, 2*rdc, w+6.55+w]); // seperator
            translate([0, -29.5+rdc, -9.1-w+rdc]) 
                rotate([0,90,0]) cylinder(r=rdc, h=w+fx+w, $fn=30);
            if (w > 0) {
                translate([0, -34-w+rfr, -2.8+w-rfr]) 
                    rotate([0,90,0]) cylinder(r=(w>0)?rfr:0.1, h=w+fx+w, $fn=120);
            } else {
                translate([0, -34, -2.8]) 
                    rotate([0,90,0]) cylinder(r=dd, h=w+60+w, $fn=120);
            }
        }
    }
    if (w==0) { 
        pads(); 
        
        // make sure the front fits
        translate([0,-15.98,23.32]) rotate([70,0,0]) 
                translate([-fx/2, -fy/2, -2]) cube([fx, fy, 2.5]);
        
        // hole for knob
        if (knob_dia > 0.0) 
          translate([-button_dx-knob_offset, -30.0, -cwall-0.3]) 
            cylinder(d = knob_dia+2*tol, h  = 5, $fn = 60);
    }
}

module pads() {
    for (dx = [-1, 1]) for (dy = [-1, 1]) translate([dx*fx*0.4, dy*31.8/2-7.5, -11.3]) rotate([180,0,0]) cylinder(d=6+2*tol, h=2.0, $fn=60);
}

module knob() {   
   color("RED") 
    if (knob_dia > 0.0) 
    translate([-button_dx, button_dy, 0]) rotate([0,0,lva]) translate([0, lvl-lvw, 0]) {
           translate([0, 0, 1]) scale([1,1,0.3]) sphere(d = knob_dia, $fn = 60);
           translate([0, 0, 1-9]) cylinder(d=knob_dia, h=9+dd, $fn=60);
        z = 6.5; // 
        translate([0, 0, 1-4-z]) cylinder(d=knob_dia+1, h=z-4, $fn=60);
    }
}


module case_rear (w = cwall) {   
      // full volume
      union () {
        translate([-60/2-w,0,0]) hull() { // rear half
            // front panel full wall, special case
            translate([0, -25+rdc-(w==0?2*dd:0), 0.1-rdc]) 
                rotate([70,0,0]) translate([0,0,-rdc]) cube([w+60+w, 50.03+w, 2*rdc]); 
             // seperator wall (front/rear case)
            translate([0, -25+rdc, -9.1-w]) 
                translate([0,-rdc-(w==0?dd:0),0]) cube([w+60+w, 2*rdc, w+9.05]);
            // two rear corners
            translate([0, 13.95+w-rdc, 40.83-rdc]) 
                rotate([0,90,0]) cylinder(r=rdc, h=w+60+w, $fn=30);
            translate([0, 13.95+w-rdc, -9.1-w+rdc]) 
                rotate([0,90,0]) cylinder(r=rdc, h=w+60+w, $fn=30);
        }

        // subtract these from full case
        if (w==0) {
            pads();
        
            usb();
        }
    }
}

module case_add() {
    lever_support();
    
    // mounting pads for front plate
    sx = 10;
    sy = 10;
    sd = 5;
    translate([0,-15.98,23.32]) rotate([70,0,0]) 
    for (dx = [-1, 1]) for (dy = [-1, 1]) 
    translate([dx*(fx/2-sx/2), dy*(fy/2-sy/2), -2]) difference() {
        translate([-sx/2, -sy/2, -sd]) cube([sx, sy, sd]);
        translate([0, 0, -sd-dd]) cylinder(d=M2insert, h=dd+sd+dd, $fn=60);
    }
}

module front () {   
//color("BLUE") 
    difference () {
        union () {
            translate([-fx/2+tol, -fy/2+tol, -2]) cube([fx-2*tol, fy-2*tol, 2.5]);

            // front knob sleeve
            if (knob_dia > 0) translate([-button_dx, button_dy, 0])
                rotate([0,0,lva]) 
          translate([0, lvl-lvw, -(2+4.5)])  cylinder(d=knob_dia+2*1.5, h=4.5+dd, $fn=60);
 
        }
        
        // central hole
        translate([0,0,-2-dd]) cylinder(d=lcd_aperture, h=dd+2.5+dd, $fn=120);
        
        // recess for lcd
        translate([0,0,-2-dd]) {
            cylinder(d=lcd_dia+2*tol, h=dd+lcd_hgt, $fn=100);
            translate ([-lcd_pdw/2, -lcd_pdd+lcd_dia/2, 0]) 
              cube([lcd_pdw, 8, dd+lcd_hgt]);
        }
        
        // front recess for bezel, removed since it is difficult to print
        // translate([0,0,0]) cylinder(d=46.5, h=0.5+dd, $fn=100);
        
        // bezel screws
        for (dx = [-1,1]) for (dy = [-1,1]) 
        translate([dx*bmxy, dy*bmxy, -2-dd]) {
            cylinder(d=M2, h=dd+2.5+dd, $fn=60);
        }
        // backplate screws
        for (dx = [-1,1]) translate([dx*(lcd_dia/2+3), dx*4.5, -2-1]) {
            cylinder(d=M2thread, h=dd+2.5+dd, $fn=60);
        }
        
        // case screws
        for (dx = [-1,1]) for (dy = [-1,1]) 
        translate([dx*(fx/2-fmxy), dy*(fy/2-fmxy),-2-dd]) {
            cylinder(d=M2, h=dd+2.5+dd, $fn=60);
            translate([0,0,dd+1.5]) {
                cylinder(d=M2head, h=2.5+dd, $fn=60);
                translate([0,0,-0.8]) cylinder(d1=M2head, d2=M2, h=0.8, $fn=60);
            }
        }
        // for front button
        if (knob_dia > 0) translate([-button_dx, button_dy, 0]) rotate([0,0,lva]) 
          translate([0, lvl-lvw, 1-10])  cylinder(d=knob_dia+4*tol, h=10, $fn=60);
    }

    // frame around pcb part of lcd module
    h1 = pcb_hgt-lcd_hgt;
    translate([0, 0, -2]) difference () { 
        difference () {
            union () {
                translate([0, 0, -h1]) cylinder(d=pcb_dia + 2*2.5, h=h1, $fn=60);
                // pegs
                for (r = [-20, 30, 160]) rotate([0, 0, r])
                  translate([pcb_dia/2+3/2, 0, -h1-1.0]) {
                    cylinder(d=2, h=h1+1.0, $fn=30);
                    sphere(d=2, $fn=30);
                }
                // bezel screws
                for (dx = [-1,1]) for (dy = [-1,1]) 
                  translate([dx*bmxy, dy*bmxy, -h1]) {
                    cylinder(d=M2+2*1.5, h=h1, $fn=60);
                }
                // backplate screws
                for (dx = [-1,1]) translate([dx*(lcd_dia/2+3), dx*4.5, -h1]) {
                    cylinder(d=M2+2*1.5, h=h1, $fn=60);
                }
            }
            translate([0, 0, -h1-dd]) {
                cylinder(d=pcb_dia2, h=dd+h1+dd, $fn=60);
                // contact
                translate ([-lcd_pdw/2, -lcd_pdd+lcd_dia/2-2, 0]) 
                  cube([lcd_pdw, 8, dd+h1+dd]);
                // access to side button
                translate ([-pcb_dia/2-2.5-dd, -3/2, 0]) cube([8, 3, h1+dd]);
                // access to wifi connector
                translate ([2, pcb_dia/2-7, 0]) 
                  rotate([0,0,30])cube([15, 15, h1]);
                // bezel mounting holes
                for (dx = [-1,1]) for (dy = [-1,1]) 
                  translate([dx*bmxy, dy*bmxy, 0]) {
                    cylinder(d=M2, h=dd+h1+dd, $fn=60);
                }
                // backplate screws
                for (dx = [-1,1]) translate([dx*(lcd_dia/2+3), dx*4.5, 0]) {
                    cylinder(d=M2thread, h=dd+h1+dd, $fn=60);
                }
            }
        }
    }
}    

module backplate () {
    h1 = pcb_hgt-lcd_hgt; 
    h2 = 1.5;
color("CYAN") 
    translate ([0, 0, -2-h1]) difference () {
        translate([0, 0, -h2]) {
            cylinder(d=pcb_dia + 2*2.5, h=h2, $fn=60);
            // for bezel screw inserts
            for (dx = [-1,1]) for (dy = [-1,1]) 
              translate([dx*bmxy, dy*bmxy, -(5-h2)]) {
                cylinder(d=M2insert+2*2, h=5, $fn=60); // BUG: height
            }
            // backplate screws
            for (dx = [-1,1]) translate([dx*(lcd_dia/2+3), dx*4.5, -(2-h2)]) {
                cylinder(d=M2+2*2, h=2, $fn=60);
            }
            // tube for boot button
            for (dx = [-1]) translate([dx*button_dx, button_dy, 0]) hull () {
                for (dy = [-1,1]) translate([0, dy*0.3, 0])
                    cylinder(d=2.5+2*1.5, h=dd, $fn=30); 
                translate([0, 0, -(3-h2)]) cylinder(d=2.5+2*1.5, h=dd, $fn=30); 
            }
        }
        translate([0, 0, -h2-dd]) {
            // access to reset and boot buttons
            for (dx = [-1,1]) translate([dx*button_dx, button_dy, 0]) hull () {
                for (dy = [-1,1]) translate([0, dy*0.3, 0])
                    cylinder(d=2.8+2*tol, h=dd+h2+dd, $fn=30); 
                translate([0, 0, -5-dd]) cylinder(d=2.8+2*tol, h=dd, $fn=30); 
            }
            // clearance for debug contact
            translate([11.0, -10.7, 0]) rotate([0,0,45+2]) // was 11.4, -10.4
              translate([-8/2, -6/2, 0]) cube([8, 6, dd+h2+dd]); 
            // access to battery contact
            translate([-11.4, -8.1, 0]) rotate([0,0,-45+2]) // was -11.3, -8.0
              translate([-8.5/2, -4.5/2, 0]) cube([8.5, 4.5, dd+h2+dd]); 
            // clearance for usb contact
            translate([-2.8-10/2, -pcb_dia/2-2.8, 0]) // was -3-10/2 ... -2.5
              cube([10, 10, dd+h2+dd]); 
            // access to side button
            translate ([-pcb_dia/2-6.5, -3/2, 0]) cube([8, 3, dd+h2+dd]);
            // pegs
            for (r = [-20, 30, 160]) rotate([0, 0, r])
              translate([pcb_dia/2+3/2, 0, 0]) {
                cylinder(d=2+2*tol, h=dd+h2+dd, $fn=30);
            }
            // bezel mounting holes
            for (dx = [-1,1]) for (dy = [-1,1]) 
              translate([dx*bmxy, dy*bmxy, -(5-h2)]) {
                cylinder(d=M2insert, h=dd+5+dd, $fn=60);
            }
            // backplate screws
            for (dx = [-1,1]) translate([dx*(lcd_dia/2+3), dx*4.5, -(5-h2)]) {
                cylinder(d=M2, h=dd+5+dd, $fn=60);
            }
        }
        // room for lever to operate
        translate([-button_dx, button_dy, 0]) rotate([0,0,lva]) 
          translate([-lvw/2-2*tol, -lvw/2-2*tol, -lvh-(2)-1.2])
            cube([lvw+4*tol, lvw+4*tol, lvh+0.2]);

    }
        
    // support for lever
    sw = 2.5;

    if (1) translate([-button_dx, button_dy, -2-h1-h2]) rotate([0,0,lva]) {
        for (dx = [-1, 1]) 
          translate([dx*(lvw/2+2*tol+sw/2) - sw/2, lvl/2-lvw/2-6/2, -2-lvh]) {
            cube([sw, 6, 3+lvh]);
        }
        translate([lvw/2+2*tol+sw, lvl/2-lvw/2, -2-lvh]) rotate([0,-90,0])
          rotate([0,0,45]) translate([-axle/2,-axle/2,0]) cube([axle, axle, lvw+4*tol+2*sw]);
          // cylinder(d=axle, h=lvw+4*tol+2*sw, $fn=30);
    }
    
    // pin operating button is now print-in-place
    cd = 2.8-4*tol;
color("GREEN") 
    translate ([0, 0, -2-h1-h2]) {
        // pin for boot button
        for (dx = [-1]) translate([dx*button_dx, button_dy, 0]) {
            hull () {
                for (dy = [-1,1]) translate([0, dy*0.3, 0])
                  cylinder(d=cd, h=h2, $fn=30); 
                translate([0, 0, -(3-h2)])  
                  cylinder(d=cd, h=dd, $fn=30); 
            }
            translate([0, 0, -(3-h2)-cd/2-0.05]) {
                cylinder(d=cd, h=cd, $fn=30);
                cylinder(d1=cd+8*tol, d2=cd,h=cd/3, $fn=30);
            }
        }
    }
}

module lever() {
    h1 = pcb_hgt-lcd_hgt; 
    h2 = 1.5;
    dd = 2.8-4*tol+2*tol; // for pin
color("GREEN") 
    // lever
    translate ([0, 0, -2-h1]) 
    translate([-button_dx, button_dy, -h2]) rotate([0,0,lva]) difference() {
       translate([-lvw/2, -lvw/2, -lvh-(2-h2)-1.2])  cube([lvw, lvl, lvh]);
        // room for button_pin
       
        translate([0, 0, -(3-h2)])  
                // sphere(d=dd, $fn=30); 
                translate([-9/2,-9/2,-dd/2]) cube([9,9,dd]);
        // axle
       translate([lvw/2+tol, lvl/2-lvw/2, -2-lvh]) rotate([0,-90,0]) cylinder(d=axle+2*tol, h=lvw+2*tol, $fn=30);
    }

}


module bezel () {
color("RED") 
    translate ([0,0,0.5+tol]) // moved due to deleted recess
    difference () {
        union () {
            cylinder(d=46.5, h=2.0/* 3.97*/, $fn=100);
            translate([0,0,2.0-dd]) cylinder(d1=46.5, d2=42.57, h=dd+3.97-2.0, $fn=180);
        }

        translate([0,0,-dd]) cylinder(d=lcd_aperture, h=dd+3.97+dd, $fn=180);
        translate([0,0,1.56]) cylinder(d1=lcd_aperture, d2=34.9, h=3.97-1.56+dd, $fn=180);

        // room for glass
        translate([0,0,-dd]) cylinder(d=glass_dia+2*tol, h=dd+tol+1.0+tol, $fn=180);

        // four mounting holes
        for (dx = [-1,1]) for (dy = [-1,1]) 
        translate([dx*bmxy,dy*bmxy,-dd]) {
            cylinder(d=M2, h=dd+3.97+dd, $fn=60);
            translate([0,0,dd+1.5]) cylinder(d=M2head, h=dd+3.97-1.5+dd, $fn=60); // deeper bolt holes
        }

    }
}

if (0) usb();
    
module usb() {
    translate ([0, 13.95+cwall+dd, -5.0]) rotate([90,0,0]) {
        hull() for (dx = [-1, 1]) translate([dx*(usbx/2-usby/2),0,0]) 
            cylinder(d=usby, h=dd+cwall+dd, $fn=30);
        for (dx = [-1, 1]) translate([dx*(usbm/2),0,0]) 
            cylinder(d=M2, h=dd+cwall+dd, $fn=30); // BUG: countersunk?
        // recess
        if (0) hull() for (dx = [-1, 1]) translate([dx*(usbm/2),0,dd+0*cwall/2]) 
            cylinder(d=usby+0.4, h=cwall/2+dd, $fn=30);
        else translate([-(usbm+usby)/2, -(usby+2)/2, dd+1*cwall/2]) 
            cube([usbm+usby, usby+2, cwall/2+dd]);
    }
}
