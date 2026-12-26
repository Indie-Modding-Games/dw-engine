"""From the pieces to the file: joins them, textures them and writes the model."""

import math

import bpy
import numpy as np
from mathutils import Vector

from kit.atlas import bake, unwrap
from kit.glb import png, shadow_image, write_glb


def joined(trash_bin):
    """The pieces as one Blender object, its hard edges marked and each face with its paint."""
    trash_bin.sign_corners[0][trash_bin.mesh.faces.layers.int["plate"]] = 1
    for edge in trash_bin.mesh.edges:
        edge.smooth = len(edge.link_faces) == 2 and edge.calc_face_angle() < math.radians(48)
    data = bpy.data.meshes.new(trash_bin.name)
    trash_bin.mesh.normal_update()
    trash_bin.mesh.to_mesh(data)
    obj = bpy.data.objects.new(trash_bin.name, data)
    bpy.context.scene.collection.objects.link(obj)
    for paint in trash_bin.paints:
        data.materials.append(paint.material)
    return obj


def exported(trash_bin, data):
    """The mesh in the game's axes: positions, normals, texture places and indices, equal corners once."""
    data.calc_loop_triangles()
    uv, seen, indices = data.uv_layers.active.data, {}, []
    for triangle in data.loop_triangles:
        sunlit = trash_bin.paints[triangle.material_index].sunlit
        for loop in triangle.loops:
            p = data.vertices[data.loops[loop].vertex_index].co * trash_bin.scale
            n = Vector((0, 0, 1)) if sunlit else data.corner_normals[loop].vector
            u, v = uv[loop].uv
            corner = (*(round(c, 3) for c in (p.x, p.z, -p.y, n.x, n.z, -n.y)), round(u, 6), round(1 - v, 6))
            indices.append(seen.setdefault(corner, len(seen)))
    corners = list(seen)
    return [c[:3] for c in corners], [c[3:6] for c in corners], [c[6:] for c in corners], indices


def contact_shadow(wide, deep, x, z):
    """The quad on the ground that darkens it around the bin's foot."""
    height = 1.2
    ground = [(x - wide, height, z + deep), (x + wide, height, z + deep), (x + wide, height, z - deep),
              (x - wide, height, z - deep)]
    return ground, [(0, 1, 0)] * 4, [(0, 1), (1, 1), (1, 0), (0, 0)], [0, 1, 2, 0, 2, 3]


def finish(trash_bin, path):
    """Textures the bin and writes its model, and says its size."""
    obj = joined(trash_bin)
    texel = unwrap(trash_bin, obj)
    texture = bake(trash_bin)
    body = exported(trash_bin, obj.data)
    *place, strength = trash_bin.shadow
    images = [png(texture), png(shadow_image(strength))]
    write_glb(path, trash_bin.name, [(*body, 0), (*contact_shadow(*place), 1)], images)
    low, high = np.min(body[0], 0), np.max(body[0], 0)
    size = " x ".join(f"{side:.0f}" for side in high - low)
    print(f"{path.name}: {len(body[3]) // 3} triangles, {size} units, {texel:.2f} units a texel")
