"""Woven, pressed and brushed materials as tiles without a seam, each as colour and height:  textures.py <folder>

All of them are calculated here, nothing is taken from photographs.
"""

import os
import sys

import numpy as np
from PIL import Image

N = 800
y, x = np.mgrid[0:N, 0:N].astype(float)


def noise(s, seed):
    r = np.random.default_rng(seed)
    f = np.fft.fft2(r.normal(size=(N, N)))
    k = np.fft.fftfreq(N) * N
    K = np.hypot(*np.meshgrid(k, k))
    g = np.real(np.fft.ifft2(f * np.exp(-((K / s) ** 2))))
    g -= g.mean()
    return g / g.std()


def save(n, c):
    Image.fromarray((np.clip(c, 0, 1) * 255).astype('uint8')).save(os.path.join(sys.argv[1], n))


def lin(*c):
    return np.array(c, float)


def thread(p, w):
    return np.sqrt(np.clip(1 - ((p % w) / w * 2 - 1) ** 2, 0, 1))


def cells(w, h, seed, lo, hi):
    # one random value for every thread that lies on top, as real threads differ
    r = np.random.default_rng(seed).uniform(lo, hi, (N // h, N // w))
    return np.kron(r, np.ones((h, w)))


def grain(n, seed, bend, soft):
    """Leather grain: bumps between fine furrows, n x n of them, bent by noise so that no two look alike"""
    p = np.random.default_rng(seed).uniform(0.05, 0.95, (n, n, 2))    # one point in every field of a grid
    u, v = (x + bend * noise(9, seed + 1)) / N * n, (y + bend * noise(9, seed + 2)) / N * n
    i, j = np.floor(u).astype(int), np.floor(v).astype(int)
    first, second = np.full((N, N), 9.0), np.full((N, N), 9.0)
    for a in range(-2, 3):
        for b in range(-2, 3):
            q = p[(j + b) % n, (i + a) % n]
            d = np.hypot(i + a + q[..., 0] - u, j + b + q[..., 1] - v)
            second = np.minimum(second, np.maximum(first, d))
            first = np.minimum(first, d)
    return np.clip((second - first) / soft, 0, 1) ** 0.6


n1, n2 = noise(30, 1), noise(150, 2)
# silver cloth: warp of silver threads with a blue one among them, a thin silver weft, single threads that sparkle
T = 25
i, j = (x // T).astype(int), (y // T).astype(int)
over = (i + j) % 2 == 0
u, v = (x % T) / T - 0.5, (y % T) / T - 0.5
h = np.where(over, np.cos(np.pi * u) * (0.72 + 0.28 * np.cos(np.pi * v)), 0.80 * np.cos(np.pi * v) * (0.72 + 0.28 * np.cos(np.pi * u)))
blue = (i % 4 == 1) & over
dark = (i % 8 == 5) & over
c = np.where(over[..., None], lin(1.10, 1.105, 1.09), lin(0.80, 0.81, 0.83))
c = np.where(blue[..., None], lin(0.22, 0.36, 0.60), c)
c = np.where(dark[..., None], lin(0.20, 0.22, 0.27), c)
c = c * ((0.24 + 0.76 * h) * cells(T, T, 3, 0.80, 1.12) * (1 + 0.05 * n2 + 0.02 * n1))[..., None]
save('silver.png', c)
save('silver_h.png', h)
# the same cloth sixty years later: the silver has turned to pale straw, more in some places than in others
age = np.clip(0.55 + 0.16 * n1, 0, 1)[..., None]
save('aged.png', c * (1 - age) + c * lin(1.02, 0.90, 0.66) * 1.04 * age)
# grain of the coverings: fine and round, or coarse and wrinkled
save('tolex_h.png', 0.82 * grain(72, 21, 5, 0.55) + 0.09 * np.clip(noise(120, 23) * 0.5 + 0.5, 0, 1) + 0.05)
save('levant_h.png', 0.80 * grain(46, 31, 6, 0.50) + 0.12 * np.clip(noise(90, 33) * 0.5 + 0.5, 0, 1) + 0.04)
# tweed: diagonal twill of straw and brown threads
P = 25.0
u = (x + y) % P
v = (x * 1.0 - y) % 12.5
a = np.clip((np.sin(2 * np.pi * (x + y) / P) + 0.25) * 2.2, 0, 1)
t = thread(x - y, 12.5)
c = lin(0.87, 0.66, 0.33) * (1 - a[..., None]) + lin(0.50, 0.29, 0.115) * a[..., None]
c *= (0.70 + 0.30 * t + 0.07 * n2 + 0.02 * n1)[..., None] * cells(25, 25, 7, 0.95, 1.05)[..., None]
save('tweed.png', c)
save('tweed_h.png', 0.35 * t + 0.4 * (1 - a) + 0.1)
# oxblood cloth with a gold line
W = 50.0
h = thread(y, 12.5)
w = thread(x + 6.25 * ((y // 12.5) % 2), 12.5)
g = ((y // 12.5) % 4 == 0) * 1.0
c = lin(0.23, 0.085, 0.055) * (1 - g[..., None]) + lin(0.70, 0.50, 0.24) * g[..., None]
c *= ((0.38 + 0.38 * h + 0.34 * w + 0.07 * n2) * np.kron(cells(50, 25, 8, 0.80, 1.20)[::2, ::2], np.ones((2, 2))))[..., None]
save('ox.png', c)
save('ox_h.png', 0.5 * h + 0.5 * w)
# black cloth with golden diamonds (tile .8 x 1.0 units: 2 x 2 diamonds in 800 x 800, scaled when mapped)
h = thread(y + 5 * ((x // 10) % 2), 10)
w = thread(x, 10)
b = lin(0.030, 0.026, 0.024) * (0.4 + 0.9 * h * w)[..., None]


def dist(sg):
    q = (x * sg + y) % 400
    return np.minimum(q, 400 - q) / 1.414


tw = 0.5 + 0.5 * np.sin(2 * np.pi * (y) / 25)
L = np.zeros((N, N, 3))
for sg, c1, c2 in ((1, lin(0.80, 0.60, 0.28), lin(0.46, 0.27, 0.10)), (-1, lin(0.86, 0.72, 0.44), lin(0.42, 0.12, 0.08))):
    m = np.clip(1.7 - dist(sg) / 3.4, 0, 1)[..., None]
    L = L * (1 - m) + m * (c1 * tw[..., None] + c2 * (1 - tw[..., None]))
    b = b * (1 - m)
save('diamond.png', b + L)
save('diamond_h.png', 0.6 * h * w + 0.4 * np.clip(1.7 - np.minimum(dist(1), dist(-1)) / 3.4, 0, 1))
# British cloth of the early sixties: horizontal dashes of different length, straw and brown, over a dark warp
r = np.random.default_rng(3)
R = 8
c = np.zeros((N, N, 3))
hh = np.zeros((N, N))
th = np.sqrt(np.clip(1 - ((np.arange(R) + 0.5) / (R / 2) - 1) ** 2, 0, 1))
tones = np.array([[0.60, 0.47, 0.30], [0.42, 0.31, 0.19], [0.25, 0.17, 0.105], [0.11, 0.08, 0.06]])
for i in range(N // R):
    ends = np.unique(np.concatenate([[0], np.cumsum(r.choice([16, 24, 32, 40, 56], size=60))]))
    ends = np.append(ends[ends < N - 16], N)
    col, e = np.zeros((N, 3)), np.zeros(N)
    for a, b in zip(ends, ends[1:]):
        col[a:b] = tones[r.choice(4, p=[0.36, 0.28, 0.20, 0.16])] * r.uniform(0.86, 1.12)
        e[a:b] = np.clip(np.minimum(np.arange(b - a) + 0.5, b - a - np.arange(b - a) - 0.5) / 3.5, 0, 1) ** 0.6
    k = r.integers(0, N)
    col, e = np.roll(col, k, 0), np.roll(e, k)
    q = 0.86 + 0.14 * np.cos(2 * np.pi * np.arange(N) / 8)    # the warp presses into the dashes
    c[i * R : i * R + R] = col[None] * (0.22 + 0.78 * th[:, None] * (0.25 + 0.75 * e) * q)[..., None]
    hh[i * R : i * R + R] = th[:, None] * (0.3 + 0.7 * e) * q
save('dash.png', c * (1 + 0.06 * n2)[..., None])
save('dash_h.png', hh)
# basket weave of a big British cabinet: bundles of two threads, pale ones over black ones
P = 40
i, j = (x // P).astype(int), (y // P).astype(int)
warp = (i + j) % 2 == 0
bundle = np.where(warp, thread(x, P / 2), thread(y, P / 2))
bow = np.where(warp, np.sin(np.pi * (y % P) / P), np.sin(np.pi * (x % P) / P)) ** 0.5
h = bundle * (0.35 + 0.65 * bow)
c = np.where(warp[..., None], lin(0.44, 0.41, 0.35), lin(0.070, 0.064, 0.058))
c = c * ((0.15 + 0.95 * h) * cells(P // 2, P // 2, 11, 0.84, 1.14) * (1 + 0.06 * n2))[..., None]
save('basket.png', c)
save('basket_h.png', h)
# black cane
q = (x // 20 + y // 20) % 2
h = thread(y, 20) * thread(x, 40)
w = thread(x + 20, 40) * thread(y, 10)
k = np.where(q > 0, thread(y, 20) * (0.55 + 0.45 * thread(x, 20)), thread(x, 20) * (0.55 + 0.45 * thread(y, 20)))
c = lin(0.27, 0.28, 0.30) * (0.08 + 1.0 * k)[..., None]
hole = (np.abs((x % 20) - 10) > 8.2) & (np.abs((y % 20) - 10) > 8.2)
c[hole] *= 0.1
save('cane.png', c)
save('cane_h.png', k * (~hole))
# silver cloth for the blue head: light grey with dark thread
h = thread(y, 10)
w = thread(x + 5 * ((y // 10) % 2), 10)
g = ((x // 10 + y // 10) % 4 == 0) * 1.0
c = lin(0.52, 0.54, 0.57) * (1 - g[..., None]) + lin(0.10, 0.12, 0.16) * g[..., None]
c *= (0.4 + 0.4 * h + 0.3 * w + 0.05 * n2)[..., None]
save('grey.png', c)
save('grey_h.png', 0.5 * h + 0.5 * w)
# carbon twill 2 x 2: every thread runs over two others, its fibres shine by their direction
s = 20
i, j = (x // s).astype(int), (y // s).astype(int)
q = (i + j) % 4
wp = q < 2
along = np.where(wp, (q + (y % s) / s) / 2, (q - 2 + (x % s) / s) / 2)
across = np.where(wp, (x % s) / s, (y % s) / s)
arch = np.sin(np.pi * along) ** 0.7 * (1 - (2 * across - 1) ** 4)
fibre = np.where(wp, np.sin(2 * np.pi * x / 2.5 + 0.8 * n2), np.sin(2 * np.pi * y / 2.5 + 0.8 * n2))
lv = np.where(wp, 0.21, 0.085) * (0.30 + 0.80 * arch) * (1 + 0.10 * fibre)
save('carbon.png', lin(0.95, 1.0, 1.08) * lv[..., None])
save('carbon_h.png', 0.15 + 0.75 * arch)
# brushed metal: streaks along x
f = np.fft.fft2(np.random.default_rng(9).normal(size=(N, N)))
k = np.fft.fftfreq(N) * N
KX, KY = np.meshgrid(k, k)
b = np.real(np.fft.ifft2(f * np.exp(-((KX / 6) ** 2))))
b /= b.std()
save('brushed.png', np.repeat((0.5 + 0.13 * b)[..., None], 3, 2))
# walnut
f = np.fft.fft2(np.random.default_rng(5).normal(size=(N, N)))
g = np.real(np.fft.ifft2(f * np.exp(-((KX / 2.2) ** 2) - (KY / 60) ** 2)))
g /= g.std()
g2 = np.real(np.fft.ifft2(f * np.exp(-((KX / 1.2) ** 2) - (KY / 9) ** 2)))
g2 /= g2.std()
m = np.clip(0.5 + 0.17 * g + 0.24 * g2, 0, 1)[..., None]
save('wood.png', lin(0.115, 0.062, 0.034) * m + lin(0.37, 0.215, 0.12) * (1 - m))
save('wood_h.png', np.repeat(np.clip(0.5 + 0.2 * g, 0, 1)[..., None], 3, 2))
