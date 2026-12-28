"""What the booth has inside and around it: the toilet, the paper, the curtain, the lantern and the rest."""

import math

from mathutils import Vector

from pieces import plank, solid
from plan import placed

MOON = Vector((-99, 0, 98))
LANTERN = Vector((-84, -96, 184))


def build(b, paint, plan):
    half, part, whole = plan.half, plan.part, plan.whole
    wall = half - 13
    with placed(b, (8, 6, 9), (8 * whole, plan.seat, 9), whole**0.85):
        toilet(b, paint)
    with placed(b, (87, -29, 0), (wall, -29 * whole, 0), part):
        paper(b, paint)
    curtain(b, paint, plan)
    with placed(b, LANTERN, plan.lantern, part):
        lantern(b, paint)
    corner = Vector((-190, 1.6, 230)) * whole
    b.halos.append((Vector((corner.x, 1.6, corner.z)), Vector((230, 0, 0)) * whole, Vector((0, 0, -200)) * whole))
    with placed(b, MOON, (-(wall + 12 * plan.thick), 0, 0.385 * plan.eave), whole**0.85):
        moon(b, paint)
    with placed(b, (-54, -56, 10), (46 * part - half, 44 * part - half, 10), part):
        bucket(b, paint)
    with placed(b, (-46, 66, 295), (-46 * whole, 66 * whole, plan.roof_at(46 * whole)), part):
        chimney(b, paint)
    plants(b, paint, plan)


def toilet(b, paint):
    """A seat of wood on a china bowl, its lid up against the tank."""
    def ring(radius, height, y, long=1.12):
        return b.ring(radius, height, 12, offset=(8, y - 36), squash=(0.92, long))

    outside = [ring(21, 9, 42), ring(17, 18, 42), ring(19, 30, 38), ring(30, 46, 30), ring(32, 53, 28)]
    b.loft(outside, paint.china)
    seat = [ring(33, 53, 28), ring(35, 56, 28), ring(33.5, 60, 28), ring(21, 60, 26), ring(20, 54, 26)]
    b.loft(seat, paint.seat)
    b.loft([seat[-1], ring(17, 40, 28)], paint.china)
    b.loft([ring(17, 40, 28), ring(1, 39.5, 28)], paint.water)
    b.box((62, 25, 50), (8, 41, 84), paint.china, taper=(1.08, 1.04))
    b.box((74, 32, 8), (8, 40, 113), paint.china, taper=(0.9, 0.86))
    b.box((26, 20, 30), (8, 36, 45), paint.china)
    b.box((12, 7, 4), (8, 38, 119), paint.steel)
    front = []
    for i in range(12):
        turn = math.tau * i / 12
        up = 31 + 33 * math.sin(turn)
        front.append(Vector((8 + 31 * math.cos(turn), 19 + up * 0.14, 58 + up)))
    behind = [p + Vector((0, 5, 0)) for p in front]
    solid(b, [front, behind, *([front[i], front[(i + 1) % 12], behind[(i + 1) % 12], behind[i]] for i in range(12))],
          paint.seat)


def paper(b, paint):
    """A big roll on the right wall, one sheet hanging, and a shelf with the spare ones."""
    b.tube([(72, -44, 104), (72, -14, 104)], [15, 15], paint.paper, sides=9)
    b.tube([(72, -47, 104), (72, -11, 104)], [4.5, 4.5], paint.iron, sides=5)
    b.box((2, 27, 30), (58, -29, 90), paint.paper, turn=(0, 4, 0))
    b.box((26, 66, 5), (73, -26, 150), paint.boards)
    for y in (-46, -20):
        b.loft([b.ring(12, z, 8, offset=(71, y)) for z in (153, 174)], paint.paper, top=True)
        b.loft([b.ring(4, 174.6, 6, offset=(71, y)), b.ring(3.9, 174.7, 6, offset=(71, y))], paint.dark, top=True)


def curtain(b, paint, plan):
    """A striped cloth drawn to the right, so the way in stays open."""
    side, rod, part, thick = plan.half - 16, plan.rod, plan.part, plan.thick
    front = 9 - plan.half
    b.tube([(-side, front, rod), (side, front, rod)], [2.4 * thick, 2.4 * thick], paint.steel, sides=5)
    folds, rows = plan.count(4) * 2 + 1, []
    for height, narrow, swing in ((1, 1.0, 0), (0.68, 0.82, 1), (0.54, 0.7, 2), (0.23, 1.05, 3)):
        row = []
        for i in range(folds):
            x = side - 4 - (i / (folds - 1)) * 40 * part * narrow
            deep = (5.5 if i % 2 else -5.5) * (0.6 + 0.2 * swing) * thick
            row.append((x, front - 1 + deep, height * rod + (2 if i % 2 else 0)))
        rows.append(row)
    b.sheet(rows, paint.cloth, thickness=1.4)
    tie = [(side - out * part, front - away * thick, rod * 0.55 - drop) for out, away, drop in
           ((36, 7, 0), (20, 10, 2), (2, 6, 0))]
    b.tube(tie, [3 * thick, 3.6 * thick, 3 * thick], paint.blue, sides=5)


def lantern(b, paint):
    x, y, z = LANTERN - Vector((0, 18, 0))
    plank(b, (x, -96, z + 46), (x, y - 8, z + 46), (0, 0, 1), 6, 6, paint.iron)
    b.tube([(x, y, z + 46), (x, y, z + 28)], [1.8, 1.8], paint.iron, sides=4)

    def ring(radius, height):
        return b.ring(radius, height, 6, offset=(x, y))

    b.loft([ring(17, z + 14), ring(11, z + 24), ring(3, z + 30)], paint.iron, smooth=False, bottom=True, top=True)
    b.loft([ring(11, z - 14), ring(14, z), ring(12, z + 14)], paint.glow)
    b.loft([ring(13, z - 20), ring(14, z - 14)], paint.iron, smooth=False, bottom=True, top=True)
    middle = Vector((x, z, -y))
    across, up = Vector((1, 0, 0)), Vector((0, 0.6, -0.8))
    for size, near in ((74, 16), (46, 18), (30, 19), (24, 20)):
        towards = Vector((0, 0.8, 0.6)) * near
        b.halos.append((middle + towards - (across + up) * size, across * 2 * size, up * 2 * size))


def moon(b, paint):
    """A crescent cut through the left wall, the light of the inside behind it."""
    def crescent(size, lift, tone):
        outer, inner = [], []
        for i in range(9):
            turn = math.radians(-128 + 256 * i / 8)
            outer.append(MOON + Vector((-lift, size * math.cos(turn), size * math.sin(turn))))
            bite = math.radians(-105 + 210 * i / 8)
            across, up = 0.82 * math.cos(bite) - 0.44, 0.81 * math.sin(bite)
            inner.append(MOON + Vector((-lift, size * across, size * up)))
        inner[0], inner[-1] = outer[0], outer[-1]
        for i in range(8):
            corners = [outer[i], inner[i], inner[i + 1], outer[i + 1]]
            b.face([p for k, p in enumerate(corners) if p not in corners[:k]], tone)

    crescent(33, 0, paint.dark)
    crescent(27, 1.2, paint.moon)


def bucket(b, paint):
    """Water to wash the hands, with a brush in it."""
    at = (-54, -56)
    body = [b.ring(size, z, 9, offset=at) for size, z in ((14, 10), (19, 38))]
    b.loft(body, paint.steel)
    lip = b.ring(16.5, 38, 9, offset=at)
    b.loft([body[-1], lip], paint.steel, smooth=False)
    b.loft([lip, b.ring(15, 32, 9, offset=at)], paint.water, top=True)
    plank(b, (at[0] + 3, at[1] + 2, 30), (at[0] - 16, at[1] + 14, 92), (0, -1, 0), 6, 5, paint.boards)


def chimney(b, paint):
    """The pipe that takes the air out through the roof."""
    x, y = -46, 66
    b.loft([b.ring(size, z, 8, offset=(x, y)) for size, z in ((17, 286), (10, 306))], paint.tin, smooth=False)
    b.loft([b.ring(9, z, 8, offset=(x, y)) for z in (296, 352)], paint.steel)
    b.loft([b.ring(9.1, 352, 8, offset=(x, y)), b.ring(4, 352.2, 8, offset=(x, y))], paint.dark, top=True)
    hat = [b.ring(size, z, 8, offset=(x, y)) for size, z in ((18, 360), (18, 363), (1.5, 376))]
    b.loft(hat, paint.tin, smooth=False, bottom=True)
    for turn in (0.6, 2.7, 4.8):
        leg = [(x + 7 * math.cos(turn), y + 7 * math.sin(turn), z) for z in (350, 362)]
        b.tube(leg, [1.3, 1.3], paint.iron, sides=3)


def plants(b, paint, plan):
    """Grass that grows against the foot, so the booth stands in the ground."""
    foot, tall = plan.half + 5, plan.thick
    left = [(-foot, along * foot) for along in (-0.94, -0.57, -0.17, 0.32, 0.69, 0.95)]
    tufts = left + [(foot, along * foot) for along in (-0.94, -0.38, 0.29, 0.93)] + [(-0.9 * foot, -foot)]
    if plan.whole > 1.5:
        tufts += [(-foot, along * foot) for along in (-0.75, -0.4, 0.08, 0.5)]
        tufts += [(foot, along * foot) for along in (-0.66, -0.08, 0.6)]
    for x, y in tufts:
        for _ in range(4):
            turn, high = b.random.uniform(0, math.tau), b.random.uniform(13, 27) * tall
            root = Vector((x + b.random.uniform(-7, 7), y + b.random.uniform(-9, 9), 0))
            wide = Vector((math.cos(turn), math.sin(turn), 0)) * 3.6 * tall
            tip = root + Vector((b.random.uniform(-9, 9), b.random.uniform(-9, 9), high))
            b.face([root - wide, root + wide, tip], paint.grass)
            b.face([root + wide, root - wide, tip], paint.grass)
