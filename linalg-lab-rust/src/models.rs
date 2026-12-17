pub type P = [f64; 2];
pub fn distance(a: P, b: P) -> f64 {
    ((a[0] - b[0]).powi(2) + (a[1] - b[1]).powi(2)).sqrt()
}
pub fn lerp(a: P, b: P, t: f64) -> P {
    std::array::from_fn(|j| a[j] + (b[j] - a[j]) * t)
}

extern "C" {
    fn lab_gemm(m: i32, n: i32, k: i32, a: *const f64, b: *const f64, out: *mut f64);
    fn lab_solve(n: i32, rhs: i32, a: *mut f64, b: *mut f64) -> i32;
}
#[derive(Clone)]
pub struct Matrix {
    rows: usize,
    cols: usize,
    data: Vec<f64>,
}
impl Matrix {
    fn new(rows: usize, cols: usize, f: impl Fn(usize, usize) -> f64) -> Self {
        let mut data = Vec::with_capacity(rows * cols);
        for col in 0..cols {
            for row in 0..rows {
                data.push(f(row, col));
            }
        }
        Self { rows, cols, data }
    }
    pub fn at(&self, i: usize, j: usize) -> f64 {
        self.data[j * self.rows + i]
    }
    pub fn point(&self, i: usize) -> P {
        [self.at(i, 0), self.at(i, 1)]
    }
    fn product(&self, b: &Self) -> Self {
        assert_eq!(self.cols, b.rows);
        let mut out = Self::new(self.rows, b.cols, |_, _| 0.);
        // All matrices in the lab have fixed, nonempty shapes and contiguous columns.
        unsafe {
            lab_gemm(
                self.rows as i32,
                b.cols as i32,
                self.cols as i32,
                self.data.as_ptr(),
                b.data.as_ptr(),
                out.data.as_mut_ptr(),
            );
        }
        out
    }
    fn solve(&self, b: &Self) -> Option<Self> {
        assert_eq!((self.rows, self.rows), (self.cols, b.rows));
        let mut a = self.data.clone();
        let mut x = b.clone();
        let info = unsafe {
            lab_solve(
                self.rows as i32,
                b.cols as i32,
                a.as_mut_ptr(),
                x.data.as_mut_ptr(),
            )
        };
        assert!(info >= 0, "LAPACKE_dgesv returned {info}");
        (info == 0).then_some(x)
    }
}
pub const JOINTS: [P; 5] = [
    [42., 112.],
    [300., 112.],
    [558., 112.],
    [181., 237.],
    [418., 237.],
];
pub const BARS: [(usize, usize); 7] = [(0, 1), (1, 2), (0, 3), (3, 4), (4, 2), (3, 1), (1, 4)];
const DOFS: [(usize, usize); 7] = [(1, 0), (1, 1), (2, 0), (3, 0), (3, 1), (4, 0), (4, 1)];
pub struct Response {
    pub forces: Matrix,
    shifts: Matrix,
}
pub fn bridge(p: &[P; 5], brace: bool) -> Option<Response> {
    let c = Matrix::new(7, 7, |i, j| {
        let (a, b) = BARS[i];
        let (k, d) = DOFS[j];
        if (!brace && i == 6) || (k != a && k != b) {
            return 0.;
        }
        let sign = if k == b { 1. } else { -1. };
        sign * (p[b][d] - p[a][d]) / distance(p[a], p[b])
    });
    let equilibrium = Matrix::new(7, 7, |i, j| c.at(j, i));
    let loads = Matrix::new(7, 21, |i, j| {
        if i == 1 {
            -((10 - (j as i32 - 10).abs()) as f64) / 10.
        } else {
            0.
        }
    });
    let forces = equilibrium.solve(&loads)?;
    let extensions = Matrix::new(7, 21, |i, j| {
        let (a, b) = BARS[i];
        forces.at(i, j) * (distance(p[a], p[b]) / 65.)
    });
    Some(Response {
        forces,
        shifts: c.solve(&extensions)?,
    })
}
pub fn bent(p: &[P; 5], response: &Option<Response>, load: usize) -> [P; 5] {
    let mut pts = *p;
    if let Some(r) = response {
        for (i, &(k, d)) in DOFS.iter().enumerate() {
            pts[k][d] += r.shifts.at(i, load);
        }
    }
    pts
}
pub fn cart(p: &[P; 5], load: usize) -> P {
    let i = usize::from(load >= 10);
    lerp(p[i], p[i + 1], (load - 10 * i) as f64 / 10.)
}

pub const POSTER: [P; 4] = [[80., 38.], [522., 67.], [487., 302.], [115., 280.]];
const UNIT: [P; 4] = [[0., 0.], [1., 0.], [1., 1.], [0., 1.]];
pub fn convex(p: &[P; 4]) -> bool {
    (0..4).all(|i| {
        let [a, b, c] = [p[i], p[(i + 1) % 4], p[(i + 2) % 4]];
        (b[0] - a[0]) * (c[1] - b[1]) - (b[1] - a[1]) * (c[0] - b[0]) > 160.
    })
}
pub fn project(p: &[P; 4], grid: &[P]) -> Vec<P> {
    let system = Matrix::new(8, 8, |i, j| {
        let uv = UNIT[i / 2];
        let d = i % 2;
        let basis = [uv[0], uv[1], 1.];
        if j >= 6 {
            -p[i / 2][d] * basis[j - 6]
        } else if j / 3 == d {
            basis[j % 3]
        } else {
            0.
        }
    });
    let h = system
        .solve(&Matrix::new(8, 1, |i, _| p[i / 2][i % 2]))
        .expect("convex quadrilateral");
    let transform = Matrix::new(3, 3, |i, j| {
        if 3 * i + j == 8 {
            1.
        } else {
            h.at(3 * i + j, 0)
        }
    });
    let cols = Matrix::new(3, grid.len(), |i, j| if i == 2 { 1. } else { grid[j][i] });
    let mapped = transform.product(&cols);
    (0..grid.len())
        .map(|i| {
            [
                mapped.at(0, i) / mapped.at(2, i),
                mapped.at(1, i) / mapped.at(2, i),
            ]
        })
        .collect()
}

pub const ISLAND: [P; 8] = [
    [145., 145.],
    [261., 218.],
    [350., 105.],
    [456., 191.],
    [0., 0.],
    [600., 0.],
    [600., 340.],
    [0., 340.],
];
fn affine(p: P, j: usize) -> f64 {
    if j == 0 {
        1.
    } else {
        p[j - 1] / 500.
    }
}
fn weight(p: P, j: usize) -> f64 {
    if j >= 8 {
        return affine(p, j - 8);
    }
    let q = ISLAND[j];
    let r2 = ((p[0] - q[0]).powi(2) + (p[1] - q[1]).powi(2)) / 250000.;
    if r2 == 0. {
        0.
    } else {
        r2 * r2.ln()
    }
}
pub struct Warp {
    system: Matrix,
    basis: Matrix,
}
impl Warp {
    pub fn new(pts: &[P]) -> Self {
        Self {
            system: Matrix::new(11, 11, |i, j| {
                if i < 8 {
                    weight(ISLAND[i], j)
                } else if j < 8 {
                    affine(ISLAND[j], i - 8)
                } else {
                    0.
                }
            }),
            basis: Matrix::new(pts.len(), 11, |i, j| weight(pts[i], j)),
        }
    }
    pub fn map(&self, targets: &[P; 8]) -> Vec<P> {
        let rhs = Matrix::new(11, 2, |i, j| if i < 8 { targets[i][j] } else { 0. });
        let mapped = self
            .basis
            .product(&self.system.solve(&rhs).expect("fixed island anchors"));
        (0..mapped.rows).map(|i| mapped.point(i)).collect()
    }
}

pub const KNOTS: [P; 8] = [
    [81., 165.],
    [143., 260.],
    [280., 242.],
    [411., 280.],
    [513., 200.],
    [448., 84.],
    [312., 123.],
    [173., 66.],
];
pub fn track_basis() -> Matrix {
    Matrix::new(96, 16, |i, j| {
        let s = i / 12;
        let t = (i % 12) as f64 / 12.;
        let t2 = t * t;
        let t3 = t * t2;
        if j / 2 == s {
            if j % 2 == 0 {
                2. * t3 - 3. * t2 + 1.
            } else {
                t3 - 2. * t2 + t
            }
        } else if j / 2 == (s + 1) % 8 {
            if j % 2 == 0 {
                -2. * t3 + 3. * t2
            } else {
                t3 - t2
            }
        } else {
            0.
        }
    })
}
pub fn track(pts: &[P; 8], basis: &Matrix) -> (Matrix, Vec<P>) {
    let system = Matrix::new(8, 8, |i, j| {
        if i == j {
            4.
        } else if (i + 1) % 8 == j || (i + 7) % 8 == j {
            1.
        } else {
            0.
        }
    });
    let rhs = Matrix::new(8, 2, |i, j| {
        3. * (pts[(i + 1) % 8][j] - pts[(i + 7) % 8][j])
    });
    let d = system.solve(&rhs).expect("cyclic spline system");
    let path = basis.product(&Matrix::new(16, 2, |i, j| {
        if i % 2 == 0 {
            pts[i / 2][j]
        } else {
            d.at(i / 2, j)
        }
    }));
    (d, (0..path.rows).map(|i| path.point(i)).collect())
}
