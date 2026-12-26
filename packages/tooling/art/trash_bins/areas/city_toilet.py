"""File City: a plastered pillar on a brick foot with a small plank roof for a lid, as the town's toilet."""


def build(b):
    b.scale = 0.9
    plaster = b.paint("plaster", "877a63", "b3a78c", "d2c8ab", scale=0.06, contrast=1.2, edge=0.5, soil="4a4a26",
                      soil_height=24)
    brick = b.paint("brick", "642e24", "823e30", "9c5644", scale=0.09, edge=0.6, soil="50301c", soil_height=6)
    plank = b.paint("plank", "6b5742", "93795a", "b09672", scale=0.05, stretch=(1, 4, 1),
                    seams=[("x", 17, "3c2c1e", 0.14)], soil_height=-20)
    dark = b.paint("dark", "080605", "0d0907", "140e0a", soil_height=-20, edge=0)
    b.box((90, 86, 20), (0, 2, 10), brick, taper=(0.95, 0.95))
    body = [b.ring(56, 20, 4, offset=(0, 2)), b.ring(52, 88, 4, tilt=17, offset=(0, 2))]
    b.loft(body, plaster, smooth=False)
    lip = b.ring(59, 87, 4, tilt=19, offset=(0, 2)), b.ring(59, 96, 4, tilt=19, offset=(0, 2)), b.ring(41, 96, 4,
                                                                                                       tilt=13,
                                                                                                       offset=(0, 2))
    b.loft([body[-1], *lip], brick, smooth=False)
    b.loft([lip[-1], b.ring(38, 58, 4, offset=(0, 2))], dark, smooth=False, top=True)
    b.box((90, 7, 50), (0, 45, 126), brick, turn=(-14, 0, 0))
    b.box((74, 4, 38), (0, 40, 126), plank, turn=(-14, 0, 0))
    b.sign((0, -39, 50), lean=6, size=40, paint=brick)
