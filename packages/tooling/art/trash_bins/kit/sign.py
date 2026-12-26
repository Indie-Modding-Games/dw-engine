"""The family's sign: the same paw plate on every bin, a symbol and no words."""

import math

import numpy as np

SIGN_TEXELS = 22


def sign_pixels():
    """The paw plate, 22 x 22 texels, the same on every bin."""
    size, fine = SIGN_TEXELS, 8
    y, x = (np.mgrid[0:size * fine, 0:size * fine] + 0.5) / fine
    middle = size / 2

    def oval(cx, cy, rx, ry, turn=0.0):
        c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        u, v = (x - cx) * c + (y - cy) * s, -(x - cx) * s + (y - cy) * c
        return (u / rx) ** 2 + (v / ry) ** 2 < 1

    paw = oval(middle, 14.6, 4.6, 3.5) | oval(middle - 2.6, 15.8, 2.3, 2.2) | oval(middle + 2.6, 15.8, 2.3, 2.2)
    for cx, cy, turn in ((4.9, 10.6, -24), (8.7, 6.6, -8), (13.3, 6.6, 8), (17.1, 10.6, 24)):
        paw |= oval(cx, cy, 1.75, 2.5, turn)
    paw = paw.reshape(size, fine, size, fine).mean((1, 3)) > 0.5
    image = np.zeros((size, size, 3))
    image[:] = (238, 226, 190)
    image[-5:] = (224, 208, 168)
    image[paw] = (70, 42, 32)
    edge = np.zeros((size, size), bool)
    cut = 4
    for i in range(size):
        for j in range(size):
            corner = min(i, size - 1 - i) + min(j, size - 1 - j)
            edge[i, j] = min(i, j, size - 1 - i, size - 1 - j) < 1 or corner < cut + 1
    image[edge] = (96, 62, 42)
    return image / 255
