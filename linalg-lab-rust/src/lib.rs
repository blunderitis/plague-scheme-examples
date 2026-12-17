mod art;
mod draw;
mod models;
use art::Layer;
use draw::Display;
use models::*;
use std::ffi::c_char;

#[derive(Clone, Copy, PartialEq)]
enum Grab {
    Pin(usize),
    Cart,
    Slider,
}
pub struct Lab {
    page: usize,
    grab: Option<Grab>,
    joints: [P; 5],
    response: Option<Response>,
    brace: bool,
    load: usize,
    clock: usize,
    roll: bool,
    poster: [P; 4],
    source_grid: Vec<P>,
    print: Vec<P>,
    checker: bool,
    landmarks: [P; 8],
    layers: Vec<Layer>,
    warp: Warp,
    chart: Vec<P>,
    grid: bool,
    knots: [P; 8],
    basis: Matrix,
    tangents: Matrix,
    circuit: Vec<P>,
    car: usize,
    drive: bool,
    show_tangents: bool,
}
fn bound(p: P, low: P, high: P) -> P {
    std::array::from_fn(|i| p[i].clamp(low[i], high[i]))
}
fn nearest(points: &[P], p: P) -> Option<usize> {
    points
        .iter()
        .enumerate()
        .map(|(i, &q)| (i, distance(q, p)))
        .filter(|(_, d)| *d < 18.)
        .min_by(|a, b| a.1.total_cmp(&b.1))
        .map(|(i, _)| i)
}
impl Lab {
    fn new() -> Self {
        let source_grid: Vec<P> = (0..315)
            .map(|k| [(k % 21) as f64 / 20., (k / 21) as f64 / 14.])
            .collect();
        let layers = art::layers();
        let pts = layers
            .iter()
            .flat_map(|l| l.points.iter().copied())
            .collect::<Vec<_>>();
        let warp = Warp::new(&pts);
        let basis = track_basis();
        let (tangents, circuit) = track(&KNOTS, &basis);
        Self {
            page: 0,
            grab: None,
            joints: JOINTS,
            response: bridge(&JOINTS, true),
            brace: true,
            load: 9,
            clock: 44,
            roll: false,
            poster: POSTER,
            print: project(&POSTER, &source_grid),
            source_grid,
            checker: false,
            landmarks: ISLAND,
            layers,
            chart: warp.map(&ISLAND),
            warp,
            grid: true,
            knots: KNOTS,
            basis,
            tangents,
            circuit,
            car: 0,
            drive: true,
            show_tangents: false,
        }
    }
    fn key(&mut self, k: &str) {
        if let Some(i) = ["F1", "F2", "F3", "F4"].iter().position(|&s| s == k) {
            self.page = i;
            self.grab = None;
            return;
        }
        if k == "R" {
            self.grab = None;
        }
        match (self.page, k) {
            (0, "B") => {
                self.brace = !self.brace;
                self.response = bridge(&self.joints, self.brace);
                if !self.brace {
                    self.roll = false;
                }
            }
            (0, "Space") if self.brace => self.roll = !self.roll,
            (0, "R") => {
                self.joints = JOINTS;
                self.brace = true;
                self.roll = false;
                self.clock = 44;
                self.load = 9;
                self.response = bridge(&self.joints, true);
            }
            (1, "G") => self.checker = !self.checker,
            (1, "R") => {
                self.poster = POSTER;
                self.checker = false;
                self.print = project(&self.poster, &self.source_grid);
            }
            (2, "G") => self.grid = !self.grid,
            (2, "R") => {
                self.landmarks = ISLAND;
                self.grid = true;
                self.chart = self.warp.map(&self.landmarks);
            }
            (3, "T") => self.show_tangents = !self.show_tangents,
            (3, "Space") => self.drive = !self.drive,
            (3, "R") => {
                self.knots = KNOTS;
                self.car = 0;
                self.drive = true;
                self.show_tangents = false;
                (self.tangents, self.circuit) = track(&self.knots, &self.basis);
            }
            _ => {}
        }
    }
    fn down(&mut self, x: i32, y: i32) {
        self.grab = None;
        if (495..=529).contains(&y) && (120..=864).contains(&x) && (x - 120) % 188 < 181 {
            self.page = ((x - 120) / 188) as usize;
        } else if (656..=858).contains(&x) {
            match y {
                124..=154 => self.key("R"),
                169..=199 => self.key(["B", "G", "G", "T"][self.page]),
                214..=244 => self.key("Space"),
                260..=288 if self.page == 0 => {
                    self.grab = Some(Grab::Slider);
                    self.drag(x, y);
                }
                _ => {}
            }
        } else if (24..=624).contains(&x) && (84..=424).contains(&y) {
            let p = [(x - 24) as f64, (y - 84) as f64];
            self.grab = match self.page {
                0 => {
                    let mut car = cart(&bent(&self.joints, &self.response, self.load), self.load);
                    car[1] += 16.;
                    if distance(p, car) < 20. {
                        Some(Grab::Cart)
                    } else {
                        nearest(&self.joints[1..], p)
                            .map(|k| k + 1)
                            .filter(|&k| k != 2)
                            .map(Grab::Pin)
                    }
                }
                1 => nearest(&self.poster, p).map(Grab::Pin),
                2 => nearest(&self.landmarks[..4], p).map(Grab::Pin),
                _ => nearest(&self.knots, p).map(Grab::Pin),
            };
        }
    }
    fn drag(&mut self, x: i32, y: i32) {
        let Some(g) = self.grab else { return };
        let p = [(x - 24) as f64, (y - 84) as f64];
        match (self.page, g) {
            (0, Grab::Slider | Grab::Cart) => {
                let mid = self.joints[1][0];
                self.load = if g == Grab::Slider {
                    unsafe { lab_load_index(x) as usize }
                } else {
                    let n = if p[0] < mid {
                        10. * (p[0] - 42.) / (mid - 42.)
                    } else {
                        10. + 10. * (p[0] - mid) / (558. - mid)
                    };
                    n.round_ties_even().clamp(0., 20.) as usize
                };
                self.clock = 4 * (20 - self.load);
                self.roll = false;
            }
            (0, Grab::Pin(i)) => {
                let (lo, hi) = match i {
                    1 => ([235., 95.], [365., 138.]),
                    3 => ([110., 194.], [230., 286.]),
                    _ => ([370., 194.], [491., 286.]),
                };
                self.joints[i] = bound(p, lo, hi);
                self.response = bridge(&self.joints, self.brace);
            }
            (1, Grab::Pin(i)) => {
                let mut pins = self.poster;
                pins[i] = bound(p, [12., 12.], [588., 328.]);
                if convex(&pins) {
                    self.poster = pins;
                    self.print = project(&pins, &self.source_grid);
                }
            }
            (2, Grab::Pin(i)) => {
                let [a, b] = ISLAND[i];
                self.landmarks[i] = bound(p, [a - 68., b - 55.], [a + 68., b + 55.]);
                self.chart = self.warp.map(&self.landmarks);
            }
            (3, Grab::Pin(i)) => {
                self.knots[i] = bound(p, [58., 51.], [542., 291.]);
                (self.tangents, self.circuit) = track(&self.knots, &self.basis);
            }
            _ => {}
        }
    }
}
extern "C" {
    fn lab_load_index(x: i32) -> i32;
}
#[no_mangle]
pub extern "C" fn lab_create() -> *mut Lab {
    Box::into_raw(Box::new(Lab::new()))
}
// All calls run on the window thread; C++ owns this box from create to destroy.
#[no_mangle]
pub unsafe extern "C" fn lab_destroy(lab: *mut Lab) {
    drop(Box::from_raw(lab))
}
#[no_mangle]
pub extern "C-unwind" fn lab_draw(lab: &Lab, d: &mut Display) {
    draw::frame(lab, d)
}
#[no_mangle]
pub unsafe extern "C" fn lab_key(lab: &mut Lab, k: *const c_char, n: usize) {
    if let Ok(key) = std::str::from_utf8(std::slice::from_raw_parts(k.cast(), n)) {
        lab.key(key);
    }
}
#[no_mangle]
pub extern "C" fn lab_pointer(lab: &mut Lab, kind: i32, x: i32, y: i32) {
    match kind {
        0 => lab.down(x, y),
        1 => lab.drag(x, y),
        _ => lab.grab = None,
    }
}
#[no_mangle]
pub extern "C" fn lab_animated(lab: &Lab) -> bool {
    (lab.page == 0 && lab.roll) || (lab.page == 3 && lab.drive)
}
#[no_mangle]
pub extern "C" fn lab_tick(lab: &mut Lab, ticks: u64) {
    if lab.page == 0 {
        lab.clock = (lab.clock + ticks as usize) % 160;
        lab.load = 20usize.abs_diff(lab.clock / 4);
    }
    if lab.page == 3 {
        lab.car = (lab.car + ticks as usize) % lab.circuit.len();
    }
}
#[no_mangle]
pub extern "C" fn lab_check() {
    let mut l = Lab::new();
    assert!(l.response.as_ref().unwrap().forces.at(0, 10) > 0.);
    assert!(bent(&l.joints, &l.response, 10)[1][1] < 112.);
    l.key("B");
    assert!(l.response.is_none());
    l.key("B");
    assert!(l.response.is_some());
    for (p, q) in project(&l.poster, &[[0., 0.], [1., 0.], [1., 1.], [0., 1.]])
        .iter()
        .zip(l.poster)
    {
        assert!(distance(*p, q) < 1e-8);
    }
    let w = Warp::new(&ISLAND);
    let mut target = ISLAND;
    target[1] = [230., 185.];
    for (p, q) in w.map(&target).iter().zip(target) {
        assert!(distance(*p, q) < 1e-8);
    }
    for (i, p) in l.knots.iter().enumerate() {
        assert!(distance(*p, l.circuit[i * 12]) < 1e-8);
    }
}
