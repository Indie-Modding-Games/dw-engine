"""Geko Swamp: a mossy barrel tied with reeds, a lily pad for a lid and a lotus beside it."""

import math


def build(b):
    b.scale = 0.95
    b.shadow = (60, 62, 8, 2, 0.4)
    stave = b.paint("stave", "4c4a30", "716a42", "96905c", scale=0.06, stretch=(1, 1, 0.25), contrast=1.3,
                    seams=[("angle", 12, "28281a", 0.12)],
                    top="6c8c3c", top_amount=0.5, soil="3c4418", soil_height=18, edge=0.4)
    reed = b.paint("reed", "7c7034", "aca050", "d4cc7c", scale=0.12, soil_height=-20,
                   seams=[("angle", 26, "504a20", 0.25)], edge=0.4)
    dark = b.paint("dark", "080605", "0d0907", "140e0a", soil_height=-20, edge=0)
    pad = b.paint("pad", "4c8434", "74b048", "a4d470", scale=0.05, soil_height=-20,
                  seams=[("rays", (2, 120, 11), "b0d880", 0.1)], edge=0.8, edge_colour="c8e898", sunlit=True)
    petal = b.paint("petal", "c86488", "e894b0", "fcd0dc", scale=0.08, soil_height=-20, edge=0.6, sunlit=True)
    heart = b.paint("heart", "c8942c", "ecc048", "f8e080", scale=0.1, soil_height=-20, sunlit=True)
    cattail = b.paint("cattail", "5c3820", "84542e", "a87848", scale=0.1, soil="4c5c24", soil_height=52, edge=0.3)
    body = [b.ring(35, 0), b.ring(42, 24), b.ring(43, 50), b.ring(38, 82, tilt=11)]
    b.loft(body, stave)
    lip = b.ring(30, 83, tilt=9)
    b.loft([body[-1], lip], reed, smooth=False)
    b.loft([lip, b.ring(28, 56)], dark, top=True)
    b.hoop(40, 17, 3, reed, tall=8)
    b.hoop(39.5, 74, 3, reed, tall=8, tilt=8)
    turn, middle = math.radians(58), b.mesh.verts.new((2, 40, 120))
    edge = []
    for i in range(12):
        angle = math.radians(-60 + 330 * i / 11 - 10)
        x, y, cup = 42 * math.cos(angle), 34 * math.sin(angle), -5
        edge.append(b.mesh.verts.new((2 + x, 42 + y * math.cos(turn) + cup, 118 + y * math.sin(turn) - cup * 0.5)))
    for p, q in zip(edge, edge[1:]):
        b.face([middle, p, q], pad, True)
    behind = [b.mesh.verts.new((v.co.x, v.co.y + 2, v.co.z - 1)) for v in [middle, *edge]]
    for p, q in zip(behind[1:], behind[2:]):
        b.face([behind[0], q, p], pad, True)
    for x, y, top in ((-43, 14, 104), (-36, 26, 122)):
        b.tube([(x, y, 0), (x, y, top - 26)], [1.8, 1.6], cattail, sides=4)
        b.tube([(x, y, top - 26), (x, y, top - 23), (x, y, top - 4), (x, y, top)], [1.6, 4.4, 4.2, 0.8], cattail,
               sides=5)
    for ring, (reach, height, lift) in enumerate(((17, 8, 0), (11, 15, 1))):
        for i in range(6):
            angle = 2 * math.pi * (i + ring / 2) / 6
            base = 86
            c, s = math.cos(angle), math.sin(angle)
            x, y = 36, -14
            b.face([b.mesh.verts.new(p)
                    for p in ((x, y, base + lift),
                              (x + reach * (0.7 * c + 0.4 * s), y + reach * (0.7 * s - 0.4 * c), base + height * 0.6
                               + lift),
                                                  (x + reach * c, y + reach * s, base + height + 2 + lift),
                              (x + reach * (0.7 * c - 0.4 * s), y + reach * (0.7 * s + 0.4 * c), base + height * 0.6
                               + lift))], petal)
    b.loft([b.ring(4.5, 88, 6, offset=(36, -14)), b.ring(3, 97, 6, offset=(36, -14))], heart, top=True)
    b.sign((0, -46, 46), lean=4, size=38, paint=reed)
