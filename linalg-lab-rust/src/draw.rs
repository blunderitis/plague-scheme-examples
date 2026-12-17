use crate::{art::print_color, models::*, Lab};
#[repr(C)]
pub struct Display {
    _opaque: [u8; 0],
}
extern "C-unwind" {
    fn lab_box(d: &mut Display, x: i32, y: i32, w: i32, h: i32, color: u32);
    fn lab_line(d: &mut Display, x: i32, y: i32, u: i32, v: i32, w: i32, color: u32);
    fn lab_polygon(d: &mut Display, points: *const [i32; 2], n: usize, color: u32);
    fn lab_label(d: &mut Display, x: i32, y: i32, s: *const u8, n: usize);
    fn lab_control(
        d: &mut Display,
        kind: i32,
        x: i32,
        y: i32,
        w: i32,
        h: i32,
        s: *const u8,
        n: usize,
        value: i32,
    );
    fn lab_flush(d: &mut Display, stage: bool);
}
const ACCENTS: [u32; 4] = [0x67dcde, 0xffa975, 0x8fe6ae, 0xff8477];
fn px(x: f64) -> i32 {
    x.round_ties_even() as i32
}
impl Display {
    fn rect(&mut self, x: i32, y: i32, w: i32, h: i32, c: u32) {
        unsafe { lab_box(self, x, y, w, h, c) }
    }
    fn local(&mut self, x: i32, y: i32, w: i32, h: i32, c: u32) {
        self.rect(24 + x, 84 + y, w, h, c)
    }
    fn label(&mut self, x: i32, y: i32, s: &str) {
        unsafe { lab_label(self, x, y, s.as_ptr(), s.len()) }
    }
    fn control(&mut self, kind: i32, rect: [i32; 4], s: &str, val: i32) {
        let [x, y, w, h] = rect;
        unsafe { lab_control(self, kind, x, y, w, h, s.as_ptr(), s.len(), val) }
    }
    fn button(&mut self, y: i32, s: &str) {
        self.control(0, [656, y, 202, 30], s, 0)
    }
    fn line(&mut self, a: P, b: P, w: i32, c: u32) {
        unsafe {
            lab_line(
                self,
                24 + px(a[0]),
                84 + px(a[1]),
                24 + px(b[0]),
                84 + px(b[1]),
                w,
                c,
            )
        }
    }
    fn dot(&mut self, p: P, s: i32, c: u32) {
        self.local(px(p[0]) - s / 2, px(p[1]) - s / 2, s, s, c)
    }
    fn handle(&mut self, p: P, c: u32) {
        self.dot(p, 13, 0x10242b);
        self.dot(p, 9, c);
        self.dot(p, 3, 0x17343b);
    }
    fn fill(&mut self, pts: &[P], c: u32) {
        let pixels: Vec<_> = pts.iter().map(|p| [px(p[0]), -px(p[1])]).collect();
        unsafe { lab_polygon(self, pixels.as_ptr(), pixels.len(), c) }
    }
    fn backdrop(&mut self, bg: u32, grid: u32) {
        self.local(0, 0, 600, 340, bg);
        for x in (20..600).step_by(40) {
            self.local(x, 0, 1, 340, grid);
        }
        for y in (10..340).step_by(40) {
            self.local(0, y, 600, 1, grid);
        }
    }
    fn legend(&mut self, y: i32, c: u32, s: &str) {
        self.rect(658, y, 19, 4, c);
        self.label(688, y - 3, s);
    }
}
fn bridge(l: &Lab, d: &mut Display) {
    d.backdrop(0x162f3d, 0x203c49);
    d.fill(
        &[[0., 62.], [78., 62.], [95., 32.], [135., 0.], [0., 0.]],
        0x435566,
    );
    d.fill(
        &[
            [600., 62.],
            [522., 62.],
            [502., 24.],
            [477., 0.],
            [600., 0.],
        ],
        0x435566,
    );
    d.local(0, 0, 600, 20, 0x24576b);
    for x in (18..=575).step_by(49) {
        d.local(x, 12, 20, 2, 0x438297);
    }
    for x in [42, 558] {
        d.local(x - 13, 62, 26, 39, 0x78878c);
        d.fill(
            &[
                [(x - 13) as f64, 100.],
                [(x + 13) as f64, 100.],
                [x as f64, 112.],
            ],
            0xffdf94,
        );
    }
    let q = bent(&l.joints, &l.response, l.load);
    for (i, &(a, b)) in BARS.iter().enumerate() {
        if i == 6 && !l.brace {
            continue;
        }
        let f = l.response.as_ref().map_or(0., |r| r.forces.at(i, l.load));
        let c = if f > 0.02 {
            0x64cbea
        } else if f < -0.02 {
            0xffa365
        } else {
            0x90a7ac
        };
        d.line(l.joints[a], l.joints[b], 1, 0x78929d);
        d.line(q[a], q[b], 6, c);
    }
    for p in q {
        d.dot(p, 11, 0xe3f0e2);
        d.dot(p, 5, 0x1b4150);
    }
    for k in [1, 3, 4] {
        d.handle(l.joints[k], ACCENTS[0]);
    }
    let [x, y] = cart(&q, l.load).map(px);
    for (dx, dy, w, h, c) in [
        (-18, 9, 36, 15, 0xf7c75e),
        (-12, 22, 17, 10, 0xffdc8e),
        (-10, 24, 10, 5, 0x356171),
        (-14, 4, 8, 8, 0x11232a),
        (7, 4, 8, 8, 0x11232a),
    ] {
        d.local(x + dx, y + dy, w, h, c);
    }
}
fn poster(l: &Lab, d: &mut Display) {
    d.backdrop(0x242636, 0x343344);
    for r in 0..14 {
        for c in 0..20 {
            let i = c + r * 21;
            d.fill(
                &[l.print[i], l.print[i + 1], l.print[i + 22], l.print[i + 21]],
                print_color(c, r, l.checker),
            );
        }
    }
    for i in 0..4 {
        d.line(l.poster[i], l.poster[(i + 1) % 4], 3, 0xffdea9);
    }
    for p in l.poster {
        d.handle(p, ACCENTS[1]);
    }
}
fn island(l: &Lab, d: &mut Display) {
    d.local(0, 0, 600, 340, 0x183e4c);
    let mut start = 0;
    for layer in &l.layers {
        let pts = &l.chart[start..start + layer.points.len()];
        start += pts.len();
        if layer.width == 0 {
            d.fill(pts, layer.color);
        } else if !layer.grid || l.grid {
            for s in pts.windows(2) {
                d.line(s[0], s[1], layer.width, layer.color);
            }
        }
    }
    for (i, s) in ["Port", "Ridge", "Ford", "Cape"].iter().enumerate() {
        let [x, y] = l.landmarks[i].map(px);
        d.handle(l.landmarks[i], ACCENTS[2]);
        d.label(24 + x + 9, 84 + y + 5, s);
    }
}
fn track(l: &Lab, d: &mut Display) {
    d.backdrop(0x253e38, 0x304a42);
    let n = l.circuit.len();
    for pass in 0..3 {
        for i in 0..n {
            let (w, c) = match pass {
                0 => (28, if i / 2 % 2 == 0 { 0xf1d8b8 } else { 0xdf705d }),
                1 => (21, 0x323749),
                _ if i % 3 == 0 => (2, 0x9da39d),
                _ => continue,
            };
            d.line(l.circuit[i], l.circuit[(i + 1) % n], w, c);
        }
    }
    for (i, &p) in l.knots.iter().enumerate() {
        if l.show_tangents {
            let [x, y] = l.tangents.point(i);
            d.line(
                [p[0] - 0.23 * x, p[1] - 0.23 * y],
                [p[0] + 0.23 * x, p[1] + 0.23 * y],
                2,
                0x8de8cb,
            );
        }
        d.handle(p, ACCENTS[3]);
    }
    let p = l.circuit[l.car];
    let q = l.circuit[(l.car + 1) % n];
    let len = distance(p, q).max(0.001);
    let dx = (q[0] - p[0]) / len;
    let dy = (q[1] - p[1]) / len;
    let corner = |u: f64, v: f64| [p[0] + u * dx - v * dy, p[1] + u * dy + v * dx];
    d.fill(
        &[
            corner(-12., -6.),
            corner(8., -6.),
            corner(13., -3.),
            corner(13., 3.),
            corner(8., 6.),
            corner(-12., 6.),
        ],
        0xff9e4c,
    );
    d.line(corner(1., -4.), corner(1., 4.), 4, 0x23384c);
    d.line(corner(-10., -7.), corner(-10., 7.), 3, 0xf7dac3);
}
pub fn frame(l: &Lab, d: &mut Display) {
    let names = [
        "Bridge Lab",
        "Four-Pin Poster",
        "Rubber-Sheet Map",
        "Spline Racetrack",
    ];
    [bridge, poster, island, track][l.page](l, d);
    unsafe { lab_flush(d, true) }
    d.rect(0, 484, 880, 56, 0x1c2b36);
    d.label(20, 506, "LINALG LAB");
    for (i, s) in [
        "F1   Bridge Lab",
        "F2   Four-Pin Poster",
        "F3   Rubber-Sheet Map",
        "F4   Spline Racetrack",
    ]
    .iter()
    .enumerate()
    {
        d.control(
            1,
            [120 + 188 * i as i32, 495, 181, 34],
            s,
            (i == l.page) as i32,
        );
    }
    d.label(24, 450, names[l.page]);
    d.rect(24, 435, 600, 2, ACCENTS[l.page]);
    d.rect(640, 84, 232, 340, 0x192832);
    let (hint, detail) = match l.page {
        0 => {
            d.label(
                658,
                391,
                if l.brace {
                    "FRAME STABLE"
                } else {
                    "FRAME CAN FOLD"
                },
            );
            for (y, c, s) in [(355, 0x64cbea, "Tension"), (332, 0xffa365, "Compression")] {
                d.rect(658, y, 16, 5, c);
                d.label(686, y - 2, s);
            }
            d.control(2, [656, 260, 202, 28], "Load", l.load as i32);
            if l.brace {
                d.button(
                    214,
                    if l.roll {
                        "Pause cart [Space]"
                    } else {
                        "Roll cart [Space]"
                    },
                );
            }
            d.button(
                169,
                if l.brace {
                    "Remove brace [B]"
                } else {
                    "Restore brace [B]"
                },
            );
            d.button(124, "Reset bridge [R]");
            (
                if l.brace {
                    "Drag a mint joint to reshape the truss, or drag the cart to move its load."
                } else {
                    "The missing diagonal leaves a free motion. Restore the brace to carry the cart."
                },
                "Thin lines show the unloaded frame. The solve covers 21 cart positions.",
            )
        }
        1 => {
            for r in 0..14 {
                for c in 0..20 {
                    d.rect(
                        678 + 7 * c as i32,
                        264 + 7 * r as i32,
                        7,
                        7,
                        print_color(c, r, l.checker),
                    );
                }
            }
            d.label(658, 391, "SOURCE PRINT");
            d.button(
                169,
                if l.checker {
                    "Show artwork [G]"
                } else {
                    "Show checkerboard [G]"
                },
            );
            d.button(124, "Reset pins [R]");
            (
                "Drag the four corner pins. Switch to the checkerboard to see the perspective.",
                "A single homography projects every pixel corner. Pins keep their winding.",
            )
        }
        2 => {
            d.label(658, 391, "CHART KEY");
            d.legend(353, 0xffdc9b, "Island road");
            d.legend(328, 0x75c9d4, "River");
            d.legend(303, 0x739a75, "High ground");
            d.button(
                169,
                if l.grid {
                    "Hide grid [G]"
                } else {
                    "Show grid [G]"
                },
            );
            d.button(124, "Reset chart [R]");
            (
                "Drag Port, Ridge, Ford or Cape. The chart corners hold the sheet in place.",
                "A thin-plate spline fits both map coordinates in one solve.",
            )
        }
        _ => {
            d.label(658, 391, "LAP POSITION");
            d.rect(658, 356, 192, 8, 0x304a4c);
            d.rect(
                658,
                356,
                1 + (191 * l.car / (l.circuit.len() - 1)) as i32,
                8,
                ACCENTS[3],
            );
            d.label(658, 318, if l.drive { "Car running" } else { "Car paused" });
            d.button(
                214,
                if l.drive {
                    "Pause car [Space]"
                } else {
                    "Run car [Space]"
                },
            );
            d.button(
                169,
                if l.show_tangents {
                    "Hide tangents [T]"
                } else {
                    "Show tangents [T]"
                },
            );
            d.button(124, "Reset circuit [R]");
            ("Drag a marker to reroute the car. Toggle tangents to see the direction at each knot.","The periodic cubic spline joins smoothly across the start of the lap.")
        }
    };
    d.label(24, 49, hint);
    d.label(24, 24, detail);
    unsafe { lab_flush(d, false) }
}
