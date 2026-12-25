"""Ancient Dino Region: the broken shell of a giant fossil egg between two old ribs and ferns."""


def build(b):
    shell = b.paint("shell", "7c5e3c", "cdb98c", "e6d8b0", "speckle", scale=0.055, contrast=1.4, edge=0.5,
                    soil="4c3c1c", soil_height=18)
    inside = b.paint("inside", "a08458", "c8ac7c", "e8d4a4", scale=0.1, soil_height=-20, edge=0.4)
    dark = b.paint("dark", "080605", "0d0907", "140e0a", soil_height=-20, edge=0)
    bone = b.paint("bone", "a89a78", "d4c8a4", "f0e8cc", scale=0.09, soil="5c4c28", soil_height=8, edge=0.4)
    fern = b.paint("fern", "243812", "34501c", "4c6a2a", scale=0.08, soil="2c3c14", soil_height=2, edge=0.5,
                   sunlit=True)
    jag = [-7, 6, -4, 8, -3, 7, -4, 9, -5, 5, -4, 7]
    body = [b.ring(26, 0, 12), b.ring(39, 12, 12), b.ring(46, 34, 12), b.ring(46, 58, 12),
            b.ring(39, 88, 12, tilt=15, wave=jag)]
    b.loft(body, shell)
    lip = b.ring(33, 87, 12, tilt=13, wave=jag)
    b.loft([body[-1], lip], inside, smooth=False)
    b.loft([lip, b.ring(34, 62, 12)], dark, top=True)
    for x in (-1, 1):
        rows = [[(x * 22, -30, 4), (x * 28, -24, 10), (x * 34, -16, 4)],
                [(x * 38, -40, 22), (x * 44, -30, 26), (x * 50, -22, 20)],
                [(x * 56, -48, 6), (x * 57, -46, 7), (x * 58, -44, 6)]]
        b.sheet(rows if x > 0 else [row[::-1] for row in rows], fern)
    b.tube([(24, -46, 6), (34, -44, 10), (46, -34, 9)], [6, 4, 6.5], bone, sides=5)
    b.sign((0, -47, 46), lean=4, size=38, paint=bone)
