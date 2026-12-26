"""Freezeland: a round of ice bricks in a snow drift, a timber mouth and a plank hatch standing open under snow."""


def build(b):
    b.scale = 0.88
    ice = b.paint("ice", "5c9cb8", "88c0d4", "b8e0e8", scale=0.05, contrast=1.1, edge=0.6, edge_colour="e4f6f8",
                  seams=[("bricks", (8, 26), "3c7c9c", 0.09), ("z", 26, "3c7c9c", 0.1)], soil="e4eef4", soil_height=4)
    snow = b.paint("snow", "dce8f0", "f4f8fa", "ffffff", scale=0.05, soil_height=-20, edge=0.3, sunlit=True)
    timber = b.paint("timber", "50341f", "7c5434", "a87c4e", scale=0.09, soil_height=-20, edge=0.6,
                     seams=[("angle", 10, "38220f", 0.12)])
    plank = b.paint("plank", "5c3e26", "8a6040", "b08658", scale=0.06, stretch=(1, 1, 0.3), soil_height=-20,
                    seams=[("x", 14, "38220f", 0.16)])
    dark = b.paint("dark", "080605", "0d0907", "140e0a", soil_height=-20, edge=0)
    b.shadow = (74, 70, 0, 0, 0.4)
    drift = [b.ring(50, 0, jitter=0.06), b.ring(47, 9, jitter=0.05), b.ring(40, 15)]
    b.loft(drift, snow)
    body = [b.ring(43, 6), b.ring(43, 52), b.ring(38, 80, tilt=12)]
    b.loft(body, ice, smooth=True)
    lip = [b.ring(44, 79, tilt=14), b.ring(44, 89, tilt=14), b.ring(31, 90, tilt=11)]
    b.loft([body[-1], *lip], timber, smooth=False)
    b.loft([lip[-1], b.ring(26, 56)], dark, top=True)
    b.box((64, 6, 46), (0, 42, 122), plank, turn=(-16, 0, 0))
    b.box((70, 14, 12), (0, 47, 146), snow, turn=(-16, 0, 0), taper=(0.8, 0.5))
    for x, length in ((-36, 20), (-28, 13), (37, 16)):
        b.tube([(x, -24, 78), (x, -25, 78 - length)], [4, 0.4], snow, sides=4)
    b.sign((0, -46, 46), lean=6, size=38, paint=timber)
