"""Gear Savanna: a steel drum with a hazard band, a cog around its mouth and a smaller one standing open as its lid."""

import math


def cog(b, radius, teeth, low, high, hole, paint, place):
    """A flat cog between two heights, its corners moved by place(x, y, z)."""
    outline = []
    for i in range(teeth):
        for part, reach in ((0.0, 0.8), (0.18, 1.0), (0.46, 1.0), (0.64, 0.8)):
            angle = 2 * math.pi * (i + part + 0.18) / teeth - math.pi / 2
            outline.append((radius * reach * math.cos(angle), radius * reach * math.sin(angle)))
    inner = [(hole * math.cos(math.atan2(y, x)), hole * math.sin(math.atan2(y, x))) for x, y in outline]
    rings = [[b.mesh.verts.new(place(x, y, z)) for x, y in points]
             for points, z in ((outline, low), (outline, high), (inner, high))]
    b.loft(rings, paint, smooth=False)
    return rings


def build(b):
    b.scale = 0.93
    drum = b.paint("drum", "70503a", "9a7450", "bc9a74", scale=0.05, contrast=1.3, edge=0.6, edge_colour="d0b898",
                   soil="4c2c18", soil_height=8)
    hazard = b.paint("hazard", "b08418", "d8a824", "f0c844", scale=0.09, stripes=("2c241c", 9, 0.02), soil="4c2c18",
                     soil_height=8, edge=0.3)
    steel = b.paint("steel", "6c6a62", "94928a", "c0beb2", scale=0.07, contrast=1.2, edge=0.8, edge_colour="e0dccc",
                    soil_height=-20)
    dark = b.paint("dark", "080605", "0d0907", "140e0a", soil_height=-20, edge=0)
    rust = b.paint("rust", "8c4420", "b8642c", "d88c48", scale=0.08, soil_height=-20, edge=0.7)
    b.loft([b.ring(40, 0), b.ring(40, 4)], drum)
    b.loft([b.ring(39.5, 4), b.ring(39.5, 22)], hazard)
    body = [b.ring(40, 22), b.ring(39, 80, tilt=12)]
    b.loft(body, drum)
    b.hoop(39.5, 24, 3, drum, tall=5)
    lean = 12 / 39
    rings = cog(b, 49, 9, 80, 92, 31, rust, lambda x, y, z: (x, y, z + y * lean))
    b.loft([rings[-1][::4], b.ring(24, 56, 9)], dark, smooth=False, top=True)
    b.face(rings[0][::-1], rust)
    turn = math.radians(66)

    def stand(x, y, z):
        return x, 42 - z * math.sin(turn) + y * math.cos(turn), 124 + y * math.sin(turn) + z * math.cos(turn)

    lid = cog(b, 34, 8, 0, 6, 9, steel, stand)
    b.face(lid[0][::-1], steel)
    b.face([b.mesh.verts.new(stand(9 * math.cos(a), 9 * math.sin(a), 3))
            for a in (math.pi / 4 * k for k in range(8))], dark)
    b.sign((0, -43, 46), lean=3, size=38, paint=steel)
