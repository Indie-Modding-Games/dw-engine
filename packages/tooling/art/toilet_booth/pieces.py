"""The solid pieces the booth is built from."""

import math

from mathutils import Vector


def solid(booth, faces, paint, smooth=False):
    """Faces of a convex piece, each turned to look away from its middle."""
    corners = [Vector(p) for face in faces for p in face]
    middle = sum(corners, Vector()) / len(corners)
    shared = {}
    for face in faces:
        points = [Vector(p) for p in face]
        around = zip(points, points[1:] + points[:1])
        normal = sum((a.cross(b) for a, b in around), Vector())
        if normal.dot(sum(points, Vector()) / len(points) - middle) < 0:
            points.reverse()
        keys = [tuple(p) for p in points]
        for key in keys:
            if key not in shared:
                shared[key] = booth.mesh.verts.new(key)
        booth.face([shared[key] for key in keys], paint, smooth)


def plank(booth, start, end, out, width, depth, paint, round_by=0.2, taper=1.0):
    """A plank from start to end along the middle of its back, its rounded face toward `out`."""
    start, end, out = Vector(start), Vector(end), Vector(out).normalized()
    side = (end - start).cross(out).normalized()
    outline = [(-0.5, 0), (-0.5, 0.55), (-0.5 + round_by, 1), (0.5 - round_by, 1), (0.5, 0.55), (0.5, 0)]
    low, high = [[at + side * u * width * size + out * v * depth for u, v in outline]
                 for at, size in ((start, 1.0), (end, taper))]
    count = len(outline)
    faces = [low, high] + [[low[i], low[(i + 1) % count], high[(i + 1) % count], high[i]] for i in range(count)]
    solid(booth, faces, paint)


def shingle(booth, low, up, out, width, length, paint, turn=0.0, thick=6.0):
    """A roof shingle: its butt at `low`, thicker there, running up the slope; what nobody can see is left out."""
    up, out = Vector(up).normalized(), Vector(out).normalized()
    side = up.cross(out)
    lean = up + side * math.tan(math.radians(turn))
    a, b = Vector(low) - side * width / 2, Vector(low) + side * width / 2
    c, d = b + lean * length, a + lean * length
    solid(booth, [[a + out * thick, b + out * thick, c + out, d + out], [a, b, b + out * thick, a + out * thick],
                  [a, a + out * thick, d + out], [b, b + out * thick, c + out]], paint)
