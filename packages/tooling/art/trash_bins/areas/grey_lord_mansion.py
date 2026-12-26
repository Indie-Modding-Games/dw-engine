"""Grey Lord's Mansion: an iron urn on a foot, brass bands and a pair of bat wings for an open lid."""


def build(b):
    iron = b.paint("iron", "3c3c4a", "5c5c6e", "8a8a9c", scale=0.025, contrast=0.8, edge=1.0, edge_colour="b0b0c4",
                   soil_height=-20)
    brass = b.paint("brass", "8a5c20", "c08c38", "ecc468", scale=0.1, edge=0.8, soil_height=-20)
    dark = b.paint("dark", "080605", "0d0907", "140e0a", soil_height=-20, edge=0)
    wing = b.paint("wing", "4c3450", "5e4064", "745078", scale=0.03, seams=[("rays", (0, 92, 17), "a888a8", 0.16)],
                   edge=1.0, edge_colour="b89cb4", soil_height=-20, sunlit=True)
    b.shadow = (66, 60, 0, 0, 0.3)
    foot = [b.ring(36, 0, 8), b.ring(34, 9, 8), b.ring(18, 16, 8), b.ring(20, 24, 8)]
    b.loft(foot, iron)
    body = [foot[-1], b.ring(40, 40, 10)] if len(foot[-1]) == 10 else [b.ring(20, 24, 10), b.ring(41, 40, 10)]
    body += [b.ring(44, 60, 10), b.ring(38, 82, 10, tilt=8)]
    b.loft(body, iron)
    lip = [b.ring(45, 86, 10, tilt=10), b.ring(45, 93, 10, tilt=10), b.ring(33, 93, 10, tilt=8)]
    b.loft([body[-1], *lip], brass, smooth=False)
    b.loft([lip[-1], b.ring(28, 60, 10)], dark, top=True)
    b.hoop(41, 40, 3.5, brass, tall=6)
    for x in (-1, 1):
        top = [(0, 36, 112), (x * 14, 40, 128), (x * 32, 46, 150), (x * 44, 45, 136), (x * 55, 40, 116)]
        low = [(0, 34, 94), (x * 12, 34, 102), (x * 24, 36, 100), (x * 38, 38, 106), (x * 50, 36, 96)]
        middle = [tuple((a + c) / 2 for a, c in zip(p, q)) for p, q in zip(top, low)]
        middle[1] = (x * 12, 32, 112)
        middle[3] = (x * 37, 34, 116)
        rows = [low, middle, top]
        b.sheet(rows if x > 0 else [row[::-1] for row in rows], wing)
        b.tube([(x * 7, 36, 116), (x * 12, 34, 128), (x * 10, 32, 138)], [4.5, 3, 0.5], brass, sides=4)
    b.sign((0, -46, 58), lean=2, size=38, paint=brass)
