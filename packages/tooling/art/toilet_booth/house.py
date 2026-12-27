"""The booth itself: floor, posts, planks and a pitched roof of shingles. Its front is at -y, 100 units a cell."""

from mathutils import Vector

from pieces import plank, shingle, solid


def build(b, paint, plan):
    floor(b, paint, plan)
    walls(b, paint, plan)
    frame(b, paint, plan)
    for hand in (-1, 1):
        roof_side(b, paint, plan, hand)
    caps = plan.count(4)
    step = (plan.back - plan.front) / caps
    for along in range(caps):
        near = plan.front - 3 + along * step
        plank(b, (0, near, plan.ridge + 1), (0, near + step * 1.2, plan.ridge + 2.5), (0, 0, 1), 26 * plan.part,
              8 * plan.thick, paint.blue, round_by=0.34)
    tin_patch(b, paint, plan)


def floor(b, paint, plan):
    boards, long = plan.count(6), plan.half - 8
    step = (plan.half * 2 - 2) / boards
    for i in range(boards):
        y = -plan.half + 1 + (i + 0.5) * step
        plank(b, (-long, y, 2), (long, y, 2), (0, 0, 1), step - 2, 8 + b.random.uniform(-1, 1), paint.boards,
              round_by=0.08)


def walls(b, paint, plan):
    """Planks at the sides and at the back; the left side is low, so the seat is seen and the air goes through."""
    count = plan.count(6)
    step = (plan.half * 2 - 28) / count

    def fence(at, out, low_top, high_top):
        for i in range(count):
            across = -plan.half + 14 + (i + 0.5) * step
            place = (at, across) if out[0] else (across, at)
            top = b.random.uniform(low_top, high_top)
            sway = b.random.uniform(-1.2, 1.2)
            end = (place[0] + (0 if out[0] else sway), place[1] + (sway if out[0] else 0), top)
            plank(b, (*place, 6), end, out, step * 0.96, b.random.uniform(7, 9.5) * plan.thick,
                  paint.planks[b.random.randrange(3)], taper=b.random.uniform(0.94, 1))

    wall, high, low = plan.half - 13, plan.eave - 8 * plan.part, plan.eave * 0.65
    fence(-wall, (-1, 0, 0), low - 7 * plan.part, low + 7 * plan.part)
    fence(wall, (1, 0, 0), high - 6, high)
    fence(wall + 1, (0, 1, 0), high - 6, high)
    outside = -(wall + 10 * plan.thick)
    for z in (0.15 * plan.eave, 0.61 * plan.eave):
        plank(b, (outside, plan.half - 16, z), (outside, 16 - plan.half, z), (-1, 0, 0), 14 * plan.part, 5 * plan.thick,
              paint.blue)


def frame(b, paint, plan):
    """The corner posts and what ties them together, in the training ground's worn blue."""
    half, part, thick, eave = plan.half, plan.part, plan.thick, plan.eave
    corner = half - 10 * part
    for x, y in ((-corner, -corner), (corner, -corner), (-corner, corner), (corner, corner)):
        post = [b.ring(size * part, z, 6, offset=(x, y), turn=0) for size, z in ((13.5, 0), (11.5, 10), (10.5, eave))]
        b.loft(post, paint.blue, smooth=False, bottom=True)
    beam = eave - 8 * part
    plank(b, (-half - 4, 8 - half, beam), (half + 4, 8 - half, beam), (0, -1, 0), 15 * part, 11 * thick, paint.blue)
    plank(b, (8 - half, 16 - half, beam - 3), (8 - half, half - 10, beam - 3), (-1, 0, 0), 14 * part, 8 * thick,
          paint.blue)
    for hand in (-1, 1):
        plank(b, (hand * (plan.reach + 6), plan.front + 3, beam), (0, plan.front + 3, plan.ridge - 3 * part),
              (0, -1, 0), 17 * part, 7 * thick, paint.blue)


def roof_side(b, paint, plan, hand):
    rise = plan.ridge - plan.eave
    up = Vector((-hand * plan.reach, 0, rise)).normalized()
    out = Vector((hand * rise, 0, plan.reach)).normalized()
    eave = Vector((hand * plan.reach, 0, plan.eave))
    long = Vector((plan.reach, 0, rise)).length
    front, back = plan.front, plan.back
    corners = [(eave + up * along + Vector((0, y, 0)))
               for along, y in ((2, front + 6), (2, back), (long, back), (long, front + 6))]
    below = [c - out * 6 for c in corners]
    edges = [[corners[i], corners[j], below[j], below[i]] for i, j in ((0, 1), (3, 0))]
    solid(b, [corners, below, *edges], paint.under)
    rows, columns = plan.count(6), plan.count(7)
    wide, high = (back - front) / columns, long / rows
    for row in range(rows):
        shift = 0.5 if row % 2 else 0.0
        for column in range(columns + (row % 2)):
            low_y = front + max(column - shift, 0) * wide
            high_y = front + min(column + 1 - shift, columns) * wide
            along = row * high - 5 + b.random.uniform(-2.5, 2.5)
            at = eave + up * along + Vector((0, (low_y + high_y) / 2, 0))
            tone = paint.shingles[b.random.choices(range(4), (5, 4, 3, 2))[0]]
            length = high * (1.62 if row < rows - 1 else 1.2)
            shingle(b, at, up, out, (high_y - low_y) * 0.95, length, tone, turn=b.random.uniform(-3, 3),
                    thick=b.random.uniform(5.5, 8) * plan.thick)


def tin_patch(b, paint, plan):
    """A sheet of ribbed tin nailed over a leak."""
    rise, size = plan.ridge - plan.eave, plan.part
    out = Vector((-rise, 0, plan.reach)).normalized()
    up = Vector((plan.reach, 0, rise)).normalized()
    low = Vector((-plan.reach, 0, plan.eave)) + up * 26 * plan.whole + out * 9 * plan.thick
    ribs = plan.count(4) * 2 + 1
    rows = [[low + up * step + out * (4.5 if i % 2 else 0) + Vector((0, 44 * size - i * 8.5 + step * 0.05, 0))
             for i in range(ribs)] for step in (0, 62 * size)]
    bottom, top = [[b.mesh.verts.new(p) for p in row] for row in rows]
    for i in range(ribs - 1):
        b.face([bottom[i], bottom[i + 1], top[i + 1], top[i]], paint.tin)
    for i in range(1, ribs, 2):
        b.face([rows[0][i - 1] - out * 3, rows[0][i + 1] - out * 3, rows[0][i]], paint.dark)
