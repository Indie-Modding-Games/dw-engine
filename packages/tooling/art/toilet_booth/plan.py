"""The measures of a booth of a given size. A bigger booth has more boards and shingles, each only a little bigger."""

from contextlib import contextmanager

from mathutils import Vector

SIZES = {"toilet_booth": (260, 270), "toilet_booth_tall": (320, 335), "toilet_booth_big": (385, 410),
         "toilet_booth_giant": (450, 485)}


class Plan:
    """`side` is the ground it takes and `clear` the height under its beam, in world units."""

    def __init__(self, side, clear):
        self.half = side / 2
        self.whole = side / 200
        self.part, self.thick = self.whole**0.7, self.whole**0.4
        self.eave = clear + 17 * self.part
        self.ridge = self.eave + 72 * self.whole
        self.reach = self.half + 8 * self.part
        self.front, self.back = -(self.half - 10), self.half + 8
        self.lantern = Vector((-(self.half - 16), -(self.half - 4), self.eave - 70 * self.part))
        # As far in as the high camera still sees it under the beam.
        self.seat = 0.415 * self.eave - self.half
        self.rod = self.eave - 32 * self.part

    def count(self, few):
        """How many pieces go where the smallest drawing had a few."""
        return round(few * self.part)

    def roof_at(self, x):
        return self.eave + (self.reach - abs(x)) / self.reach * (self.ridge - self.eave)


@contextmanager
def placed(booth, start, end, size):
    """What is modelled inside grows by `size` around `start`, which lands on `end`."""
    start, end = Vector(start), Vector(end)
    vertices, halos = len(booth.mesh.verts), len(booth.halos)
    yield
    booth.mesh.verts.ensure_lookup_table()
    for vertex in booth.mesh.verts[vertices:]:
        vertex.co = end + (vertex.co - start) * size
    start, end = (Vector((p.x, p.z, -p.y)) for p in (start, end))
    booth.halos[halos:] = [(end + (corner - start) * size, across * size, up * size)
                           for corner, across, up in booth.halos[halos:]]
