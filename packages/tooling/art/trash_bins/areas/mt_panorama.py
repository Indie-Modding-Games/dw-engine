"""Mt. Panorama: a ring of field stones with a plank lid slid half open; seen from above, so its sign lies back."""


def build(b):
    stone = b.paint("stone", "57564e", "8b897c", "b4b2a0", "cells", scale=0.036, edge=0.6, top="7c8c44",
                    top_amount=0.36, soil="3a4020", soil_height=8)
    rim = b.paint("rim", "8a887a", "b0ae9c", "d0cebc", scale=0.08, seams=[("angle", 9, "4a483e", 0.1)],
                  soil_height=-20, edge=0.6)
    dark = b.paint("dark", "120e0a", "1a140e", "241c14", soil_height=-20, edge=0)
    plank = b.paint("plank", "7a6248", "a48664", "c4a884", scale=0.05, stretch=(0.3, 1, 1),
                    seams=[("y", 13, "43301f", 0.16)], soil_height=-20)
    red = b.paint("red", "9a3c2c", "c4543c", "e07c5c", scale=0.08, soil_height=-20, edge=0.6)
    b.shadow = (76, 72, 4, 4, 0.36)
    # It stands in the shade painted under the hut.
    b.scale = 0.94
    b.gain, b.sign_gain = 0.8, 0.74
    middle = {"offset": (0, 9)}
    body = [b.ring(43, 0, jitter=0.05, **middle), b.ring(42, 34, jitter=0.03, **middle),
            b.ring(42, 66, tilt=5, jitter=0.03, **middle)]
    b.loft(body, stone, smooth=False)
    lip = b.ring(30, 70, tilt=4, **middle)
    b.loft([body[-1], b.ring(41, 73, tilt=5, jitter=0.03, **middle), lip], rim, smooth=False)
    b.loft([lip, b.ring(28, 34, **middle)], dark, top=True)
    b.box((92, 40, 5), (0, 32, 84), red, turn=(8, 0, 0))
    b.box((80, 30, 5), (0, 32, 86.5), plank, turn=(8, 0, 0))
    b.box((20, 5, 5), (0, 30, 92), red, turn=(8, 0, 0))
    b.box((34, 14, 34), (0, -36, 32), stone, turn=(-30, 0, 0))
    b.sign((0, -46, 50), lean=62, size=40, paint=red)
