"""Tropical Jungle: a giant pitcher plant, its red lip the mouth and its hood the lid."""


def build(b):
    skin = b.paint("skin", "8a9a30", "bcc04a", "dcd878", scale=0.07, stretch=(1, 1, 0.35), contrast=1.3,
                   soil="8a3424", soil_height=20)
    lip = b.paint("lip", "7a1c24", "aa3030", "d45c44", scale=0.12, soil_height=-20, edge=0.6)
    dark = b.paint("dark", "080605", "0d0907", "140e0a", soil_height=-20, edge=0)
    hood = b.paint("hood", "8c9a34", "b0b84c", "d4d47c", scale=0.08, soil_height=-20,
                   seams=[("vein", 1.8, "a03c30", 0), ("ribs", 14, "b85840", 0.14)], edge=0.9, edge_colour="a83c30",
                   sunlit=True)
    leaf = b.paint("leaf", "2c5c1c", "448428", "70b03c", scale=0.06, soil="244014", soil_height=2, edge=0.5,
                   sunlit=True)
    body = [b.ring(20, 0), b.ring(33, 12), b.ring(43, 34), b.ring(40, 58), b.ring(32, 84, tilt=14)]
    b.loft(body, skin)
    roll = [b.ring(42, 82, tilt=18), b.ring(43, 91, tilt=19), b.ring(34, 95, tilt=16), b.ring(25, 88, tilt=12)]
    b.loft([body[-1], *roll], lip)
    b.loft([roll[-1], b.ring(24, 56)], dark, top=True)
    b.sheet([[(-8, 36, 98), (0, 38, 96), (8, 36, 98)], [(-27, 40, 107), (0, 45, 106), (27, 40, 107)],
             [(-35, 44, 122), (0, 50, 122), (35, 44, 122)],
             [(-20, 45, 137), (0, 50, 138), (20, 45, 137)], [(-2, 40, 148), (0, 41, 149), (2, 40, 148)]], hood)
    for x, reach in ((-1, 44), (1, 46)):
        b.sheet([[(x * 12, -16, 10), (x * 16, -8, 14), (x * 20, 2, 10)],
                 [(x * 30, -34, 15), (x * 34, -22, 20), (x * 40, -10, 13)],
                 [(x * reach, -42, 3), (x * reach, -41, 4), (x * reach, -40, 3)]][::1] if x > 0 else
                [[(x * 20, 2, 10), (x * 16, -8, 14), (x * 12, -16, 10)],
                 [(x * 40, -10, 13), (x * 34, -22, 20), (x * 30, -34, 15)],
                 [(x * reach, -40, 3), (x * reach, -41, 4), (x * reach, -42, 3)]], leaf)
    b.sign((0, -44, 48), lean=8, size=38, paint=lip)
