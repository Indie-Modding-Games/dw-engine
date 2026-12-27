"""A bin while it is built: its low-poly pieces, its paints and its sign."""

import math
import random

import bmesh
import bpy
from mathutils import Euler, Matrix, Vector

from kit.paint import Paint
from kit.sign import sign_pixels


class Bin:
    """One bin while it is built: its mesh in pieces and its paints."""

    def __init__(self, name, seed=1):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        self.name, self.random, self.paints, self.mesh = name, random.Random(seed), [], bmesh.new()
        # The contact shadow's half width and depth, its middle (x, front) and how much it darkens.
        self.shadow = (78, 78, 0, 0, 0.42)
        self.shadow_roundness = 2
        # Squares of light added over what is behind them: (corner, side, side) in the game's axes, and their colour.
        self.halos, self.halo_tint = [], (0, 0, 0)
        self.generator = "packages/tooling/art/trash_bins"
        # The light of the whole texture and of the sign, for bins that stand in a painted shade.
        self.gain = self.sign_gain = self.scale = 1.0
        # The texture's side in texels, how many tones it has, the colours it keeps besides and what its sign shows.
        self.atlas, self.tones, self.accents, self.sign_image = 128, 56, [], sign_pixels
        self.mesh.faces.layers.int.new("plate")
        self.sign_corners = None

    def paint(self, name, *tones, **options):
        self.paints.append(Paint(name, *tones, **options))
        return len(self.paints) - 1

    def face(self, points, paint, smooth=False):
        corners = [p if isinstance(p, bmesh.types.BMVert) else self.mesh.verts.new(p) for p in points]
        face = self.mesh.faces.new(corners)
        face.material_index, face.smooth = paint, smooth
        return face

    def ring(self, radius, height, sides=10, tilt=0.0, squash=(1, 1), offset=(0, 0), jitter=0.0, turn=0.5, radii=None,
             wave=None):
        """Corners of a level ring, from the front to the right; tilt lowers its front and lifts its back."""
        points = []
        for i in range(sides):
            angle = 2 * math.pi * (i + turn) / sides - math.pi / 2
            r = radius * (radii[i % len(radii)] if radii else 1) * (1 + self.random.uniform(-jitter, jitter))
            x, y = r * math.cos(angle) * squash[0] + offset[0], r * math.sin(angle) * squash[1] + offset[1]
            z = height + tilt * math.sin(angle) + (wave[i % len(wave)] if wave else 0)
            points.append(self.mesh.verts.new((x, y, z)))
        return points

    def loft(self, rings, paint, smooth=True, bottom=False, top=False):
        """Skins rings from low to high (or, listed high to low, the inside of a hole)."""
        for low, high in zip(rings, rings[1:]):
            count = len(low)
            for i in range(count):
                j = (i + 1) % count
                self.face([low[i], low[j], high[j], high[i]], paint, smooth)
        if bottom:
            self.face(list(reversed(rings[0])), paint)
        if top:
            self.face(rings[-1], paint)

    def box(self, size, centre, paint, turn=(0, 0, 0), taper=(1, 1)):
        """A box, its top scaled by the taper, turned in degrees around its middle."""
        matrix = Matrix.Translation(centre) @ Euler([math.radians(a) for a in turn]).to_matrix().to_4x4()
        corners = {}
        around = ((-1, -1), (1, -1), (1, 1), (-1, 1))
        for z in (-1, 1):
            tx, ty = taper if z > 0 else (1, 1)
            for x, y in around:
                corner = Vector((x * size[0] / 2 * tx, y * size[1] / 2 * ty, z * size[2] / 2))
                corners[x, y, z] = self.mesh.verts.new(matrix @ corner)
        for a, b in zip(around, (*around[1:], around[0])):
            self.face([corners[(*a, -1)], corners[(*b, -1)], corners[(*b, 1)], corners[(*a, 1)]], paint)
        self.face([corners[x, y, 1] for x, y in around], paint)
        self.face([corners[x, y, -1] for x, y in reversed(around)], paint)

    def tube(self, path, radii, paint, sides=5, smooth=True):
        """A round piece along a path, closed at both ends (a radius near 0 makes a point)."""
        path, rings = [Vector(p) for p in path], []
        turns = [2 * math.pi * k / sides for k in range(sides)]
        for i, point in enumerate(path):
            along = (path[min(i + 1, len(path) - 1)] - path[max(i - 1, 0)]).normalized()
            side = along.cross(Vector((0, 0, 1)) if abs(along.z) < 0.9 else Vector((0, 1, 0))).normalized()
            up = side.cross(along)
            corners = [point + radii[i] * (math.cos(turn) * side + math.sin(turn) * up) for turn in turns]
            rings.append([self.mesh.verts.new(corner) for corner in corners])
        self.loft([list(reversed(r)) for r in rings], paint, smooth, bottom=True, top=True)

    def hoop(self, radius, height, thick, paint, sides=10, squash=(1, 1), tall=None, tilt=0.0):
        """A band around the body."""
        half = (tall or thick) / 2
        outline = ((0, -half), (thick, 1 - half), (thick, half - 1), (0, half))
        rings = [self.ring(radius + out, height + up, sides, tilt, squash) for out, up in outline]
        self.loft(rings, paint, smooth=False)

    def sheet(self, rows, paint, thickness=1.6):
        """A leaf, wing or cloth: rows of points, drawn on both sides."""
        front = [[self.mesh.verts.new(p) for p in row] for row in rows]
        back = [[self.mesh.verts.new(Vector(p) + Vector((0, thickness * 0.6, -thickness))) for p in row]
                for row in rows]
        for a, b, c, d in zip(front, front[1:], back, back[1:]):
            for i in range(len(a) - 1):
                self.face([a[i], a[i + 1], b[i + 1], b[i]], paint, True)
                self.face([d[i], d[i + 1], c[i + 1], c[i]], paint, True)

    def sign(self, centre, lean=20, size=38, paint=None, turn=0):
        """The family's plate, the paw facing the front, leaning back by some degrees."""
        matrix = Matrix.Translation(centre) @ Euler((math.radians(-lean), 0, math.radians(turn))).to_matrix().to_4x4()
        half, cut, depth = size / 2, size * 0.2, 3.2
        outline = [(-half + cut, -half), (half - cut, -half), (half, -half + cut), (half, half - cut),
                   (half - cut, half), (-half + cut, half), (-half, half - cut), (-half, -half + cut)]
        front = [self.mesh.verts.new(matrix @ Vector((x, -depth, z))) for x, z in outline]
        back = [self.mesh.verts.new(matrix @ Vector((x, depth, z))) for x, z in outline]
        plate = self.face(front, paint)
        self.sign_corners = (plate, [(x / size + 0.5, z / size + 0.5) for x, z in outline])
        for i in range(8):
            j = (i + 1) % 8
            self.face([back[i], back[j], front[j], front[i]], paint)
