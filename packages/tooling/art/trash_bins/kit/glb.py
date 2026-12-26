"""Writes a bin and its contact shadow as a binary glTF."""

import json
import struct
import zlib

import numpy as np


def png(rgb):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)

    height, width, _ = rgb.shape
    rows = b"".join(b"\x00" + rgb[y].tobytes() for y in range(height))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def shadow_image(strength):
    y, x = (np.mgrid[0:32, 0:32] + 0.5) / 16 - 1
    fade = np.clip(1.15 - np.hypot(x, y) * 1.15, 0, 1) ** 1.1 * strength
    return np.repeat(np.rint(np.clip(fade, 0, strength) * 255).astype(np.uint8)[..., None], 3, 2)


def write_glb(path, name, parts, images):
    """parts: (positions, normals, uvs, indices, material) in the game's axes; images: PNG bytes, one per material."""
    data, views, accessors, primitives = b"", [], [], []

    def view(blob, target=None):
        nonlocal data
        data += b"\0" * (-len(data) % 4)
        views.append({"buffer": 0, "byteOffset": len(data), "byteLength": len(blob),
                      **({"target": target} if target else {})})
        data += blob
        return len(views) - 1

    for positions, normals, uvs, indices, material in parts:
        ids = []
        for values, kind in ((positions, "VEC3"), (normals, "VEC3"), (uvs, "VEC2")):
            array = np.asarray(values, "<f4")
            bounds = {} if ids else {"min": array.min(0).tolist(), "max": array.max(0).tolist()}
            accessors.append({"bufferView": view(array.tobytes(), 34962), "componentType": 5126, "count": len(array),
                              "type": kind, **bounds})
            ids.append(len(accessors) - 1)
        array = np.asarray(indices, "<u2")
        accessors.append({"bufferView": view(array.tobytes(), 34963), "componentType": 5123, "count": len(array),
                          "type": "SCALAR"})
        primitives.append({"attributes": dict(zip(("POSITION", "NORMAL", "TEXCOORD_0"), ids)),
                           "indices": len(accessors) - 1, "material": material})
    sources = [{"bufferView": view(blob), "mimeType": "image/png"} for blob in images]
    pbr = [{"baseColorTexture": {"index": i}, "metallicFactor": 0.0} for i in range(2)]
    document = {
        "asset": {"version": "2.0", "generator": "packages/tooling/art/trash_bins"}, "scene": 0,
        "scenes": [{"nodes": [0]}],
        "nodes": [{"name": name, "mesh": 0}], "meshes": [{"primitives": primitives}],
        "extensionsUsed": ["KHR_materials_unlit"],
        "materials": [{"name": name, "pbrMetallicRoughness": pbr[0]},
                      # Taken away from the ground behind it, as the game's own shadows.
                      {"name": "contact_shadow", "pbrMetallicRoughness": pbr[1], "alphaMode": "BLEND",
                       "extras": {"blending": 2}, "extensions": {"KHR_materials_unlit": {}}}],
        "textures": [{"source": i, "sampler": 0} for i in range(2)],
        "samplers": [{"magFilter": 9728, "minFilter": 9728, "wrapS": 33071, "wrapT": 33071}],
        "images": sources, "bufferViews": views, "accessors": accessors,
        "buffers": [{"byteLength": len(data) + (-len(data) % 4)}]}
    text = json.dumps(document, separators=(",", ":")).encode()
    text += b" " * (-len(text) % 4)
    data += b"\0" * (-len(data) % 4)
    body = struct.pack("<II", len(text), 0x4E4F534A) + text + struct.pack("<II", len(data), 0x004E4942) + data
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(struct.pack("<III", 0x46546C67, 2, 12 + len(body)) + body)
