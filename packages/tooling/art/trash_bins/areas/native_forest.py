"""Native Forest: a hollow mossy stump, a big leaf for a lid and two mushrooms at its foot."""


def build(b):
    bark = b.paint("bark", "4a3220", "745034", "9a7048", scale=0.08, stretch=(1, 1, 0.22), contrast=1.6, top="6f8a34",
                   top_amount=0.6, soil="33401a", soil_height=12)
    wood = b.paint("wood", "a8824e", "cfa76c", "e6c88e", scale=0.1, soil_height=-20, edge=0.5)
    dark = b.paint("dark", "080605", "0d0907", "140e0a", soil_height=-20, edge=0)
    leaf = b.paint("leaf", "3f6c20", "5f9430", "86b848", scale=0.05, soil_height=-20,
                   seams=[("vein", 1.6, "b8d47c", 0), ("ribs", 13, "9cc45c", 0.12)], edge=0.7, edge_colour="b0d070",
                   sunlit=True)
    cap = b.paint("cap", "9c3420", "c04c30", "e08058", scale=0.12, soil_height=-20, sunlit=True)
    stem = b.paint("stem", "c0b088", "dccfa8", "f0e6c4", soil_height=2)
    roots = [1.0, 1.28, 0.95, 1.22, 0.92, 1.2, 1.0, 1.25, 0.94, 1.26]
    knots = [1.0, 1.06, 0.97, 1.05, 0.95, 1.04, 1.0, 1.05, 0.96, 1.05]
    body = [b.ring(39, 0, radii=roots), b.ring(37, 14, radii=knots), b.ring(34, 46, radii=knots),
            b.ring(38, 84, tilt=12, radii=knots, wave=[0, 3, -2, 4, 0, 5, 1, 4, -2, 3])]
    b.loft(body, bark)
    lip = b.ring(28, 84, tilt=10)
    b.loft([body[-1], lip], wood, smooth=False)
    b.loft([lip, b.ring(24, 56)], dark, top=True)
    b.sheet([[(-5, 34, 86), (0, 36, 84), (5, 34, 86)], [(-32, 37, 96), (0, 41, 94), (32, 37, 96)],
             [(-40, 42, 112), (0, 47, 110), (40, 42, 112)],
             [(-25, 47, 129), (0, 51, 128), (25, 47, 129)], [(-3, 48, 143), (0, 49, 144), (3, 48, 143)]], leaf)
    for x, y, height, size in ((36, -26, 20, 12), (44, -12, 13, 8)):
        b.tube([(x, y, 0), (x, y, height)], [size * 0.38, size * 0.32], stem, sides=5)
        b.loft([b.ring(size, height - 2, 7, offset=(x, y)),
                b.ring(size * 0.7, height + size * 0.45, 7, offset=(x, y)),
                b.ring(1, height + size * 0.65, 7, offset=(x, y))], cap)
    b.sign((0, -40, 46), lean=4, size=38, paint=wood)
