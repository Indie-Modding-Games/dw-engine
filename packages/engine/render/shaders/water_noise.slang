// The two textures the moving water of a map is made from (render::waterNoise, render::waterLace), as its shaders read
// them: a place is given in their texels, and they go on at every side.
module water_noise;

import dwe.bindless;

// Deviations the noise is kept with on each side, and the texels of both.
static const float NoiseRange = 3.0;
public static const float NoiseSize = 512.0;

public float4 noisesAt(uint texture, float x, float y) {
    return (sampleLargest(texture, SamplerLinearRepeat, float2(x, y) / NoiseSize) * 2.0 - 1.0) * NoiseRange;
}

// How far from the nearest wall between the cells of the lace.
public float laceAt(uint texture, float x, float y, int size) {
    return sampleLargest(texture, SamplerLinearRepeat, float2(x, y) / NoiseSize)[size];
}

public float gauss(float x) {
    return exp(-x * x);
}

// Four numbers from 0 to 1 that belong to a whole number.
public float4 chance(int number, int kind) {
    uint value = uint(number) * 0x9E3779B1u ^ uint(kind) * 0x85EBCA77u;
    float4 found;
    [unroll]
    for (int index = 0; index < 4; ++index) {
        value ^= value >> 15;
        value *= 0x2C1B3C6Du;
        value ^= value >> 12;
        value *= 0x297A2D39u;
        value ^= value >> 15;
        found[index] = float(value & 0xFFFFu) / 65535.0;
    }
    return found;
}
