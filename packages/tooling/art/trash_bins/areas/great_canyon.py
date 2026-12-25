"""Great Canyon: a big clay jar with painted bands, a chipped mouth and rope around its neck; seen from the side."""

import math


def build(b):
    clay = b.paint("clay", "8a4c2c", "b8703f", "d8945a", scale=0.06, contrast=1.1, soil="3c2418", soil_height=10,
                   edge=0.4,
                   bands=[(62, 66, "4a281c"), (66, 74, "dcb888"), (74, 78, "4a281c"), (12, 16, "dcb888")])
    dark = b.paint("dark", "080605", "0d0907", "140e0a", soil_height=-20, edge=0)
    rope = b.paint("rope", "8c7044", "b89a64", "dcc48c", scale=0.14, seams=[("angle", 22, "5c4426", 0.3)],
                   soil_height=-20, edge=0.4)
    wood = b.paint("wood", "50341f", "7c5534", "a07448", scale=0.06, stretch=(1, 1, 0.3),
                   seams=[("x", 13, "2c1c10", 0.14)], soil_height=-20)
    b.shadow = (72, 60, 0, 0, 0.4)
    body = [b.ring(27, 0), b.ring(38, 14), b.ring(46, 42), b.ring(43, 66), b.ring(31, 84)]
    b.loft(body, clay)
    neck = [b.ring(30, 92, tilt=1), b.ring(38, 108, tilt=9, wave=[-9, 0, 2, 0, 2, 0, 1, 0, 2, -3])]
    b.loft([body[-1], *neck], clay)
    lip = b.ring(29, 107, tilt=8, wave=[-8, 0, 2, 0, 2, 0, 1, 0, 2, -3])
    b.loft([neck[-1], lip], clay, smooth=False)
    b.loft([lip, b.ring(24, 84)], dark, top=True)
    b.hoop(31, 86, 5, rope, tall=9)
    for x in (-1, 1):
        b.tube([(x * 32, 0, 88), (x * 47, 0, 82), (x * 44, 0, 62)], [4, 4.5, 4], rope, sides=5)
    lid = [[b.mesh.verts.new((r * math.cos(a) + 6, 32 + r * math.sin(a) * 0.2 + y, 115 + r * math.sin(a)))
            for a in (math.pi / 5 * k for k in range(10))]
           for r, y in ((30, 5), (30, 0))]
    b.loft(lid, wood, smooth=False, top=True)
    b.box((44, 4, 8), (6, 28, 115), rope, turn=(-12, 0, 0))
    b.sign((0, -46, 40), lean=2, size=38, paint=wood)
