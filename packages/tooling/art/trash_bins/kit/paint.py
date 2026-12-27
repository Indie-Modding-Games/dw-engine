"""The hand-painted materials the bins are baked from."""

import math

import bpy
from mathutils import Vector


def colour(hexa):
    """An sRGB hex colour as the linear one the shader nodes work in."""
    values = [int(hexa[i:i + 2], 16) / 255 for i in (0, 2, 4)]
    return (*(c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4 for c in values), 1.0)


class Paint:
    """A hand-painted look: three tones over a pattern, dark in the corners, light on the edges, soil at the foot."""

    def __init__(self, name, dark, base, light, pattern="mottle", scale=0.05, stretch=(1, 1, 1), contrast=1.0,
                 edge=0.35, edge_colour=None, top=None, top_amount=0.5, soil="3a2c1c", soil_height=14,
                 bands=None, seams=None, stripes=None, sunlit=False,
                 flakes=None, lamplight=None, glows=False, coated=True):
        # Leaves, snow and thin wings let the light through: they take the light of a flat top on every side.
        self.sunlit = sunlit
        # What glows keeps its own light, by day and by night.
        self.glows = glows
        # Whether it gets the second coat of light. That one also shines through what the map draws in front of it.
        self.coated = coated
        self.material = bpy.data.materials.new(name)
        self.material.use_nodes = True
        self.tree = self.material.node_tree
        self.tree.nodes.clear()
        geometry, position = self._node("ShaderNodeNewGeometry"), self._node("ShaderNodeTexCoord")
        place = self._node("ShaderNodeMapping")
        place.inputs["Scale"].default_value = [scale * s for s in stretch]
        self._link(position.outputs["Object"], place.inputs["Vector"])
        value = self._pattern(pattern, place.outputs["Vector"])
        ramp = self._node("ShaderNodeValToRGB")
        elements = ramp.color_ramp.elements
        spread = 0.22 / contrast
        elements[0].position, elements[0].color = 0.5 - spread, colour(dark)
        elements[1].position, elements[1].color = 0.5 + spread, colour(light)
        elements.new(0.5).color = colour(base)
        self._link(value, ramp.inputs["Fac"])
        out = ramp.outputs["Color"]
        split = self._node("ShaderNodeSeparateXYZ")
        self._link(position.outputs["Object"], split.inputs["Vector"])
        height = split.outputs["Z"]
        for low, high, tint in bands or []:
            inside = self._maths("MULTIPLY", self._maths("GREATER_THAN", height, low),
                                 self._maths("LESS_THAN", height, high))
            out = self._mix(self._maths("MULTIPLY", inside, 0.85), out, colour(tint))
        if stripes:
            tint, count, lean = stripes
            around = self._maths("ADD", self._maths("MULTIPLY", self._angle(split), count),
                                 self._maths("MULTIPLY", height, lean))
            out = self._mix(self._maths("GREATER_THAN", self._maths("FRACT", around, 0), 0.5), out, colour(tint))
        for along, size, tint, width in seams or []:
            out = self._mix(self._maths("MULTIPLY", self._seam(split, along, size, width), 0.85), out, colour(tint))
        if top:
            facing = self._node("ShaderNodeSeparateXYZ")
            self._link(geometry.outputs["Normal"], facing.inputs["Vector"])
            patches = self._noise(position.outputs["Object"], 0.07, 2)
            amount = self._maths("ADD", self._maths("MULTIPLY", facing.outputs["Z"], 0.8),
                                 self._maths("SUBTRACT", patches, 1.0 - top_amount))
            out = self._mix(self._range(amount, 0.28, 0.42), out, colour(top))
        if flakes:
            tint, amount, size = flakes
            patches = self._noise(position.outputs["Object"], size, 3)
            out = self._mix(self._range(patches, 0.98 - amount, 1.02 - amount), out, colour(tint))
        bevel = self._node("ShaderNodeBevel")
        bevel.samples, bevel.inputs["Radius"].default_value = 8, 3.0
        bend = self._node("ShaderNodeVectorMath")
        bend.operation = "DOT_PRODUCT"
        self._link(bevel.outputs["Normal"], bend.inputs[0])
        self._link(geometry.outputs["Normal"], bend.inputs[1])
        worn = self._maths("MULTIPLY", self._range(bend.outputs["Value"], 0.985, 0.86), edge)
        out = self._mix(worn, out, colour(edge_colour or light))
        splashes = self._maths("MULTIPLY", self._noise(position.outputs["Object"], 0.09, 2), 14)
        low = self._maths("MULTIPLY", self._range(self._maths("ADD", height, splashes), soil_height + 7, 5), 0.7)
        out = self._mix(low, out, colour(soil))
        shaded = self._shaded(out, geometry)
        light = out if glows else shaded
        if lamplight:
            light = self._lamplit(light, out, position, geometry, *lamplight)
        emission, end = self._node("ShaderNodeEmission"), self._node("ShaderNodeOutputMaterial")
        self._link(light, emission.inputs["Color"])
        self._link(emission.outputs["Emission"], end.inputs["Surface"])
        self.target = self._node("ShaderNodeTexImage")

    def _shaded(self, out, geometry):
        """The paint with its corners dark and the light that falls from one side."""
        occlusion = self._node("ShaderNodeAmbientOcclusion")
        occlusion.samples, occlusion.inputs["Distance"].default_value = 16, 34.0
        shade = self._range(occlusion.outputs["AO"], 0.12, 0.95, 0.22, 1.0)
        lamp = self._node("ShaderNodeVectorMath")
        lamp.operation, lamp.inputs[1].default_value = "DOT_PRODUCT", Vector((-0.55, -0.55, 0.62)).normalized()
        self._link(geometry.outputs["Normal"], lamp.inputs[0])
        # The engine lights the flat tops about twice as much as the sides: the painted light evens that out.
        if self.sunlit:
            strength = self._range(lamp.outputs["Value"], -0.8, 0.9, 0.88, 1.06)
        else:
            strength = self._maths("MULTIPLY", shade, self._range(lamp.outputs["Value"], -0.8, 0.9, 0.62, 1.22))
        scaled = self._node("ShaderNodeVectorMath")
        scaled.operation = "SCALE"
        self._link(out, scaled.inputs[0])
        self._link(strength, scaled.inputs["Scale"])
        return scaled.outputs["Vector"]

    def _lamplit(self, light, out, position, geometry, place, reach, tint):
        """The painted light plus that of a lamp, which fades with the distance and leaves what faces away."""
        towards = self._vector("SUBTRACT", place, position.outputs["Object"])
        length = self._vector("LENGTH", towards, slot="Value")
        ray = self._vector("NORMALIZE", towards)
        facing = self._vector("DOT_PRODUCT", ray, geometry.outputs["Normal"], slot="Value")
        near = self._maths("POWER", self._range(length, reach, 0), 1.6)
        amount = self._maths("MULTIPLY", near, self._range(facing, -0.05, 0.7))
        warm = self._node("ShaderNodeVectorMath")
        warm.operation = "SCALE"
        self._link(self._vector("MULTIPLY", out, tint), warm.inputs[0])
        self._link(amount, warm.inputs["Scale"])
        return self._vector("ADD", light, warm.outputs["Vector"])

    def _vector(self, operation, *values, slot="Vector"):
        node = self._node("ShaderNodeVectorMath")
        node.operation = operation
        for entry, value in zip(node.inputs, values):
            if hasattr(value, "links"):
                self._link(value, entry)
            else:
                entry.default_value = value
        return node.outputs[slot]

    def _node(self, kind):
        return self.tree.nodes.new(kind)

    def _link(self, a, b):
        self.tree.links.new(a, b)

    def _maths(self, operation, a, b):
        node = self._node("ShaderNodeMath")
        node.operation = operation
        for slot, value in zip(node.inputs, (a, b)):
            if isinstance(value, (int, float)):
                slot.default_value = value
            else:
                self._link(value, slot)
        return node.outputs["Value"]

    def _range(self, value, low, high, to_low=0.0, to_high=1.0):
        node = self._node("ShaderNodeMapRange")
        for slot, number in zip(("From Min", "From Max", "To Min", "To Max"), (low, high, to_low, to_high)):
            node.inputs[slot].default_value = number
        self._link(value, node.inputs["Value"])
        return node.outputs["Result"]

    def _mix(self, amount, a, b):
        node = self._node("ShaderNodeMix")
        node.data_type = "RGBA"
        for slot, value in ((node.inputs[0], amount), (node.inputs[6], a), (node.inputs[7], b)):
            if hasattr(value, "links"):
                self._link(value, slot)
            else:
                slot.default_value = value
        return node.outputs[2]

    def _angle(self, split):
        """The turn around the middle, 0 to 1, starting at the back."""
        forward = self._maths("MULTIPLY", split.outputs["Y"], -1)
        turn = self._maths("ARCTAN2", split.outputs["X"], forward)
        return self._maths("ADD", self._maths("DIVIDE", turn, 2 * math.pi), 0.5)

    def _seam(self, split, along, size, width):
        """Dark lines between staves (angle: how many around), planks (x, y), courses (z), bricks, ribs or rays."""
        if along == "vein":
            return self._maths("LESS_THAN", self._maths("ABSOLUTE", split.outputs["X"], 0), size)
        if along == "ribs":
            lean = self._maths("MULTIPLY", self._maths("ABSOLUTE", split.outputs["X"], 0), 0.8)
            leaning = self._maths("SUBTRACT", split.outputs["Z"], lean)
            where = self._maths("DIVIDE", self._maths("ADD", leaning, 500), size)
        elif along == "rays":
            x, z, count = size
            turn = self._maths("ARCTAN2", self._maths("SUBTRACT", split.outputs["X"], x),
                               self._maths("SUBTRACT", split.outputs["Z"], z))
            where = self._maths("MULTIPLY", self._maths("ADD", self._maths("DIVIDE", turn, 2 * math.pi), 0.5), count)
        elif along in ("x", "y", "z"):
            where = self._maths("DIVIDE", self._maths("ADD", split.outputs[along.upper()], 500), size)
        else:
            where = self._maths("MULTIPLY", self._angle(split), size if along == "angle" else size[0])
        if along == "bricks":
            course = self._maths("FLOOR", self._maths("DIVIDE", split.outputs["Z"], size[1]), 0)
            where = self._maths("ADD", where, self._maths("MULTIPLY", self._maths("MODULO", course, 2), 0.5))
        return self._maths("LESS_THAN", self._maths("FRACT", where, 0), width)

    def _noise(self, vector, scale, detail):
        node = self._node("ShaderNodeTexNoise")
        node.inputs["Scale"].default_value, node.inputs["Detail"].default_value = scale, detail
        self._link(vector, node.inputs["Vector"])
        return node.outputs["Fac"]

    def _pattern(self, kind, vector):
        if kind == "mottle":
            return self._noise(vector, 1.0, 3)
        if kind == "speckle":
            cells = self._node("ShaderNodeTexVoronoi")
            self._link(vector, cells.inputs["Vector"])
            cells.inputs["Scale"].default_value = 1.6
            return self._maths("ADD", self._range(cells.outputs["Distance"], 0.18, 0.3, 0.0, 0.42),
                               self._maths("MULTIPLY", self._noise(vector, 0.8, 2), 0.3))
        if kind == "cells":
            cells = self._node("ShaderNodeTexVoronoi")
            cells.feature = "DISTANCE_TO_EDGE"
            self._link(vector, cells.inputs["Vector"])
            return self._maths("ADD", self._range(cells.outputs["Distance"], 0.0, 0.09, 0.0, 0.32),
                               self._maths("MULTIPLY", self._noise(vector, 1.4, 2), 0.5))
        raise ValueError(kind)
