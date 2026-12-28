"""The bin's texture: its faces laid on a small atlas, the paints baked onto it and flattened to few tones."""

import math

import bmesh
import bpy
import numpy as np
from mathutils import Vector

from kit.sign import SIGN_TEXELS

BAKE_SCALE = 4
GAP = 2
SAME_PLACE = 1e-5
# What the camera never sees gets this much of the texels of the rest.
HIDDEN_TEXELS = 0.45


def islands_of(mesh, layer):
    """Faces joined by shared corners of the same texture place."""
    parent = {f: f for f in mesh.faces}

    def root(f):
        while parent[f] is not f:
            parent[f] = parent[parent[f]]
            f = parent[f]
        return f

    for edge in mesh.edges:
        if len(edge.link_loops) != 2:
            continue
        a, b = edge.link_loops
        starts = (a[layer].uv - b.link_loop_next[layer].uv).length < SAME_PLACE
        ends = (a.link_loop_next[layer].uv - b[layer].uv).length < SAME_PLACE
        if starts and ends:
            parent[root(a.face)] = root(b.face)
    groups = {}
    for f in mesh.faces:
        groups.setdefault(root(f), []).append(f)
    return list(groups.values())


def pack(boxes, side, block):
    """Shelves of boxes (w, h) around the sign's block in the corner; the places, or None when they do not fit."""
    order, places = sorted(range(len(boxes)), key=lambda i: -boxes[i][1]), {}
    free = [(block, 0, side - block, block), (0, block, side, side - block)]
    for i in order:
        w, h = boxes[i]
        fits = [(min(fw - w, fh - h), k) for k, (_, _, fw, fh) in enumerate(free) if fw >= w and fh >= h]
        if not fits:
            return None
        x, y, fw, fh = free.pop(min(fits)[1])
        places[i] = (x, y)
        if fw - w > fh - h:
            free += [(x + w, y, fw - w, fh), (x, y + h, w, fh - h)]
        else:
            free += [(x + w, y, fw - w, h), (x, y + h, fw, fh - h)]
    return places


def drawn_area(face, layer):
    """The face's area on the texture."""
    places = [corner[layer].uv for corner in face.loops]
    return abs(sum(a.cross(b) for a, b in zip(places, places[1:] + places[:1]))) / 2


def measured(group, layer):
    """An island's scale to world units and, at that scale, its lowest corner and its size."""
    real, drawn = sum(f.calc_area() for f in group), sum(drawn_area(f, layer) for f in group)
    scale = math.sqrt(real / max(drawn, 1e-12))
    facing = sum((f.normal * f.calc_area() for f in group), Vector()).normalized()
    if (facing.y > 0.45 and facing.z < 0.6) or facing.z < -0.6:
        scale *= HIDDEN_TEXELS
    us, vs = zip(*((c[layer].uv.x * scale, c[layer].uv.y * scale) for f in group for c in f.loops))
    return scale, min(us), min(vs), max(us) - min(us), max(vs) - min(vs)


def fitted(sizes, side, block):
    """The most texels a unit that fit an atlas of that side around the sign's block, and each island's place."""
    density = 1.2
    while True:
        boxes = [(math.ceil(w * density) + GAP, math.ceil(h * density) + GAP) for _, _, _, w, h in sizes]
        places = pack(boxes, side, block)
        if places:
            return density, places
        density *= 0.97


def unwrap(trash_bin, obj):
    """Lays the faces on the atlas, the sign on its own corner; gives the units a texel covers."""
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(62), island_margin=0.0, scale_to_bounds=False)
    mesh = bmesh.from_edit_mesh(obj.data)
    layer = mesh.loops.layers.uv.active
    plate = next(f for f in mesh.faces if f[mesh.faces.layers.int["plate"]])
    side = trash_bin.atlas
    groups = [g for g in ([f for f in group if f is not plate] for group in islands_of(mesh, layer)) if g]
    sizes = [measured(group, layer) for group in groups]
    density, places = fitted(sizes, side, SIGN_TEXELS + GAP)
    for i, group in enumerate(groups):
        scale, low_u, low_v, _, _ = sizes[i]
        for corner in (c for f in group for c in f.loops):
            u = (corner[layer].uv.x * scale - low_u) * density + places[i][0] + GAP / 2
            v = (corner[layer].uv.y * scale - low_v) * density + places[i][1] + GAP / 2
            corner[layer].uv = (u / side, 1 - v / side)
    for corner, (u, v) in zip(plate.loops, trash_bin.sign_corners[1]):
        corner[layer].uv = (u * SIGN_TEXELS / side, 1 - (1 - v) * SIGN_TEXELS / side)
    bmesh.update_edit_mesh(obj.data)
    bpy.ops.object.mode_set(mode="OBJECT")
    return 1 / density


def baked_paints(trash_bin):
    """The paints on the atlas at the bake's size, as linear RGBA from the top row; alpha 0 where no face is."""
    scene = bpy.context.scene
    scene.render.engine, scene.cycles.device, scene.cycles.samples = "CYCLES", "CPU", 24
    side = trash_bin.atlas * BAKE_SCALE
    image = bpy.data.images.new("bake", side, side, alpha=True, float_buffer=True)
    image.colorspace_settings.name = "Non-Color"
    image.generated_color = (0, 0, 0, 0)
    for paint in trash_bin.paints:
        paint.target.image = image
        paint.tree.nodes.active = paint.target
    ground = bpy.data.meshes.new("ground")
    ground.from_pydata([(-300, -300, 0), (300, -300, 0), (300, 300, 0), (-300, 300, 0)], [], [(0, 1, 2, 3)])
    scene.collection.objects.link(bpy.data.objects.new("ground", ground))
    bpy.ops.object.bake(type="EMIT", margin=6, margin_type="EXTEND", use_clear=True)
    pixels = np.empty(side * side * 4, dtype=np.float32)
    image.pixels.foreach_get(pixels)
    return pixels.astype(np.float64).reshape(side, side, 4)[::-1]


def neighbours(image):
    """Each texel plus the eight around it."""
    return sum(np.roll(image, (dy, dx), (0, 1)) for dy in (-1, 0, 1) for dx in (-1, 0, 1))


def reduced(pixels, gain):
    """The bake at the atlas's size in sRGB, a little sharpened, and which texels have a face."""
    filled = pixels[..., 3] > 0
    side = len(pixels) // BAKE_SCALE
    blocks = (side, BAKE_SCALE, side, BAKE_SCALE)
    count = filled.reshape(blocks).sum((1, 3))
    total = (pixels[..., :3] * filled[..., None]).reshape(*blocks, 3).sum((1, 3))
    linear = np.clip(total / np.maximum(count, 1)[..., None] * gain, 0, 1)
    srgb = np.where(linear <= 0.0031308, linear * 12.92, 1.055 * linear ** (1 / 2.4) - 0.055)
    known = count > 0
    inside = neighbours(known.astype(int)) == 9
    sharp = np.clip(srgb + 0.55 * (srgb - neighbours(srgb) / 9), 0, 1)
    return np.where(inside[..., None], sharp, srgb), known


def bake(trash_bin):
    """The bin's finished texture, 8 bits a channel."""
    image, known = reduced(baked_paints(trash_bin), trash_bin.gain)
    image = quantised(image, known, trash_bin.tones, trash_bin.accents)
    image[:SIGN_TEXELS, :SIGN_TEXELS] = trash_bin.sign_image() * trash_bin.sign_gain
    return np.rint(np.clip(image, 0, 1) * 255).astype(np.uint8)


def nearest(colours, centres):
    """The closest centre to each colour, a part at a time: a big atlas would not fit in memory at once."""
    parts = np.array_split(colours, max(len(colours) // 16384, 1))
    return np.concatenate([((part[:, None] - centres[None]) ** 2).sum(-1).argmin(1) for part in parts])


def quantised(image, known, tones, accents):
    """Few flat tones, as the game's palettes, and the accents, small spots of colour that would be lost among them."""
    samples = image[known]
    centres = samples[np.random.default_rng(7).choice(len(samples), tones, replace=len(samples) < tones)].copy()
    centres = np.concatenate([centres, np.reshape(accents, (-1, 3)) / 255])
    for _ in range(14):
        closest = nearest(samples, centres)
        for k in range(tones):
            if (closest == k).any():
                centres[k] = samples[closest == k].mean(0)
    flat = image.reshape(-1, 3)
    return centres[nearest(flat, centres)].reshape(image.shape)
