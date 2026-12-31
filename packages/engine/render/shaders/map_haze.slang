// The haze over the far ground of a map in layers (render::MapHaze), as the ground, what covers the characters and the
// pieces show it.
module map_haze;

import dwe.bindless;
import water_noise;

// How much of it covers a place, `far` from 0 to 1: banks of two sizes at their own pace, whose places in the noise are
// in `banks` (render::HazeShown::banks). The sky takes none.
public float hazeCovers(uint noise, uint ground, float4 banks, float2 place, float far) {
    const float bank = noisesAt(noise, banks.x, banks.y).x + 0.5 * noisesAt(noise, banks.z, banks.w).y;
    return lerp(0.45, 1.0, smoothstep(-1.2, 1.2, bank)) * smoothstep(0.0, 1.0, far) *
           sampleLargest(ground, SamplerLinearClamp, saturate(place)).a;
}
