"""Writes a prop and its contact shadow as a binary glTF."""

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


def fade_image(tint, roundness=2):
    """A soft spot of that colour on black; the higher the roundness, the squarer it is."""
    y, x = np.abs((np.mgrid[0:32, 0:32] + 0.5) / 16 - 1)
    away = np.hypot(x, y) if roundness == 2 else (x**roundness + y**roundness) ** (1 / roundness)
    fade = np.clip(1.15 - away * 1.15, 0, 1) ** 1.1
    return np.rint(np.clip(fade[..., None] * tint, 0, tint) * 255).astype(np.uint8)


def material(name, image, blending=None, unlit=False, colour=None):
    """A material of the document; one with a blending is drawn over what is behind it."""
    look = {"name": name, "pbrMetallicRoughness": {"baseColorTexture": {"index": image}, "metallicFactor": 0.0}}
    if blending is not None:
        look |= {"alphaMode": "BLEND", "extras": {"blending": blending}}
    if colour:
        look["pbrMetallicRoughness"]["baseColorFactor"] = colour
    if unlit:
        look["extensions"] = {"KHR_materials_unlit": {}}
    return look


def write_glb(path, name, parts, images, materials, generator):
    """parts: (positions, normals, uvs, indices, material) in the game's axes; images: PNG bytes."""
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
    document = {
        "asset": {"version": "2.0", "generator": generator}, "scene": 0,
        "scenes": [{"nodes": [0]}],
        "nodes": [{"name": name, "mesh": 0}], "meshes": [{"primitives": primitives}],
        "extensionsUsed": ["KHR_materials_unlit"],
        "materials": materials,
        "textures": [{"source": i, "sampler": 0} for i in range(len(images))],
        "samplers": [{"magFilter": 9728, "minFilter": 9728, "wrapS": 33071, "wrapT": 33071}],
        "images": sources, "bufferViews": views, "accessors": accessors,
        "buffers": [{"byteLength": len(data) + (-len(data) % 4)}]}
    text = json.dumps(document, separators=(",", ":")).encode()
    text += b" " * (-len(text) % 4)
    data += b"\0" * (-len(data) % 4)
    body = struct.pack("<II", len(text), 0x4E4F534A) + text + struct.pack("<II", len(data), 0x004E4942) + data
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(struct.pack("<III", 0x46546C67, 2, 12 + len(body)) + body)
