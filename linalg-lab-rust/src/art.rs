use crate::models::{lerp, P};
pub const PRINT: [&[u8]; 14] = [
    b"....................",
    b".....*.........*....",
    b"..*.......ooo.......",
    b".........ooooo..*...",
    b".......rrrooorrr....",
    b"......rr..ooorr.....",
    b"...........o........",
    b"....a..........a....",
    b"...aba.....a..aba...",
    b"..abbba...abaabbbba.",
    b".abbbbbbaabbbbbbbbba",
    b"bbbbbbbbbbbbbbbbbbbb",
    b"ccccccddddddcccccccc",
    b"cccddddccccccdddcccc",
];
pub fn print_color(col: usize, row: usize, checker: bool) -> u32 {
    if checker {
        return if (col + row) % 2 == 0 {
            0xffdeaf
        } else {
            0x444674
        };
    }
    match PRINT[13 - row][col] {
        b'*' => 0xffe4ae,
        b'o' => 0xffbe66,
        b'r' => 0xfb8071,
        b'a' => 0xe09dba,
        b'b' => 0x805275,
        b'c' => 0x3a456a,
        b'd' => 0x78c6c3,
        _ if row < 8 => 0x534470,
        _ => 0x343257,
    }
}
const COAST: &[P] = &[
    [63., 139.],
    [83., 167.],
    [80., 185.],
    [113., 209.],
    [124., 231.],
    [163., 236.],
    [190., 259.],
    [231., 259.],
    [260., 283.],
    [295., 268.],
    [331., 277.],
    [368., 254.],
    [401., 249.],
    [423., 228.],
    [471., 229.],
    [504., 203.],
    [523., 179.],
    [494., 163.],
    [492., 142.],
    [455., 130.],
    [433., 101.],
    [401., 100.],
    [374., 74.],
    [337., 68.],
    [309., 82.],
    [273., 62.],
    [229., 76.],
    [204., 66.],
    [175., 94.],
    [141., 92.],
    [124., 115.],
    [87., 118.],
];
pub struct Layer {
    pub color: u32,
    pub width: i32,
    pub grid: bool,
    pub points: Vec<P>,
}
pub fn layers() -> Vec<Layer> {
    let mut layers = Vec::new();
    for (color, scale) in [
        (0x24525c, 1.18),
        (0x39777a, 1.09),
        (0xf0d49c, 1.),
        (0x94b384, 0.94),
        (0x739a75, 0.75),
        (0x608569, 0.55),
    ] {
        layers.push(Layer {
            color,
            width: 0,
            grid: false,
            points: COAST
                .iter()
                .map(|&p| lerp([296., 172.], p, scale))
                .collect(),
        });
    }
    for x in (30..=570).step_by(45) {
        layers.push(Layer {
            color: 0x58817d,
            width: 1,
            grid: true,
            points: (0..13).map(|i| [x as f64, (14 + i * 26) as f64]).collect(),
        });
    }
    for y in (20..=314).step_by(42) {
        layers.push(Layer {
            color: 0x58817d,
            width: 1,
            grid: true,
            points: (0..20).map(|i| [(15 + i * 30) as f64, y as f64]).collect(),
        });
    }
    layers.push(Layer {
        color: 0x75c9d4,
        width: 5,
        grid: false,
        points: vec![
            [289., 205.],
            [304., 187.],
            [300., 174.],
            [321., 157.],
            [320., 141.],
            [344., 124.],
            [350., 105.],
            [366., 95.],
            [374., 74.],
        ],
    });
    layers.push(Layer {
        color: 0xffdc9b,
        width: 4,
        grid: false,
        points: vec![
            [145., 145.],
            [177., 151.],
            [201., 172.],
            [227., 175.],
            [261., 218.],
            [294., 218.],
            [332., 201.],
            [383., 208.],
            [417., 183.],
            [456., 191.],
        ],
    });
    layers.push(Layer {
        color: 0xffdc9b,
        width: 3,
        grid: false,
        points: vec![
            [201., 172.],
            [223., 151.],
            [260., 143.],
            [281., 125.],
            [315., 123.],
            [350., 105.],
        ],
    });
    layers.push(Layer {
        color: 0x426b5f,
        width: 3,
        grid: false,
        points: vec![
            [179., 200.],
            [191., 217.],
            [203., 201.],
            [215., 221.],
            [226., 207.],
        ],
    });
    layers.push(Layer {
        color: 0x426b5f,
        width: 3,
        grid: false,
        points: vec![
            [312., 234.],
            [326., 249.],
            [333., 239.],
            [347., 251.],
            [362., 236.],
        ],
    });
    layers
}
