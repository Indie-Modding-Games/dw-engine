"""The plaque over the door: a toilet seen from above, a symbol and no words."""

import numpy as np

from kit.sign import SIGN_TEXELS

INK, WATER, BOARD = (34, 62, 104), (112, 190, 222), (244, 232, 198)
SHADE, RIM = (222, 204, 162), (120, 74, 44)
DRAWING = (
    ".##############.",
    ".##############.",
    ".##############.",
    "...##########...",
    "..############..",
    ".#####oooo#####.",
    ".####oooooo####.",
    ".###oooooooo###.",
    ".###oooooooo###.",
    ".###oooooooo###.",
    ".####oooooo####.",
    ".#####oooo#####.",
    "..############..",
    "...##########...",
    ".....######.....",
)


def plaque_pixels():
    size = SIGN_TEXELS
    image = np.zeros((size, size, 3))
    image[:], image[-6:] = BOARD, SHADE
    top, left = (size - len(DRAWING)) // 2, (size - len(DRAWING[0])) // 2
    for y, row in enumerate(DRAWING):
        for x, mark in enumerate(row):
            if mark != ".":
                image[top + y, left + x] = INK if mark == "#" else WATER
    y, x = np.mgrid[0:size, 0:size]
    beside, above = np.minimum(x, size - 1 - x), np.minimum(y, size - 1 - y)
    image[(np.minimum(beside, above) < 1) | (beside + above < 5)] = RIM
    return image / 255
