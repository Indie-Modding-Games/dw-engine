// What a character walks behind on a map of layers (render::MapLayeredCover): the ground's own pixels, as they were
// drawn at this place of the window, again over whatever is farther than the cover's depth there. The cover's alpha is
// how much it covers and its red the view depth, from near to far. The haze of the far ground goes over it as well.
import dwe.bindless;
import map_haze;

struct Push {
    uint cover;
    float near;
    float far;
    // The drawn ground (render::MapHdTarget) and where it has the window's top-left pixel.
    uint screen;
    uint screenShiftX;
    uint screenShiftY;
    // Keeps the pixels that cover more than this, up to that.
    float from;
    float to;
    // 0 leaves only the depth.
    float opacity;
    // The depth buffer's near and far clip.
    float nearClip;
    float farClip;
    // The noise the haze is made from, the map's ground, and its colour and how much there is.
    uint hazeNoise;
    uint hazeGround;
    float haze[4];
};

[[vk::push_constant]]
Push push;

struct VertexIn {
    [[vk::location(0)]] float4 position;
    [[vk::location(1)]] float2 uv;
    // The shade.
    [[vk::location(6)]] float2 tint;
    // Where the banks of the haze are in the noise, and how far the ground is.
    [[vk::location(8)]] float4 banks;
    [[vk::location(10)]] float far;
};

struct VertexOut {
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
    nointerpolation float shade : TEXCOORD1;
    float4 banks : TEXCOORD2;
    float far : TEXCOORD3;
};

[shader("vertex")]
VertexOut vertexMain(VertexIn input) {
    VertexOut output;
    output.position = input.position;
    output.uv = input.uv;
    output.shade = input.tint.x;
    output.banks = input.banks;
    output.far = input.far;
    return output;
}

struct FragmentOut {
    float4 colour : SV_Target;
    float depth : SV_Depth;
};

[shader("fragment")]
FragmentOut fragmentMain(VertexOut input) {
    uint width;
    uint height;
    gTextures[push.cover].GetDimensions(width, height);
    const float2 texel = input.uv * float2(width, height) - 0.5;
    const int2 base = int2(floor(texel));
    const float2 f = texel - float2(base);
    const int2 last = int2(width, height) - 1;
    const float weights[4] = {(1.0 - f.x) * (1.0 - f.y), f.x * (1.0 - f.y), (1.0 - f.x) * f.y, f.x * f.y};
    // The depth is the one of the texel that covers most: two things side by side do not mix theirs.
    float covers = 0.0;
    float most = 0.0;
    float depth = 0.0;
    [unroll]
    for (int tap = 0; tap < 4; ++tap) {
        const float4 value = gTextures[push.cover].Load(int3(clamp(base + int2(tap & 1, tap >> 1), int2(0), last), 0));
        const float part = weights[tap] * value.a;
        covers += part;
        if (part > most) {
            most = part;
            depth = value.r;
        }
    }
    if (covers <= push.from || covers > push.to) {
        discard;
    }
    gTextures[push.screen].GetDimensions(width, height);
    uint2 pixel = uint2(input.position.xy) + uint2(push.screenShiftX, push.screenShiftY);
    pixel.x -= pixel.x >= width ? width : 0;
    pixel.y -= pixel.y >= height ? height : 0;
    const float3 ground = gTextures[push.screen].Load(int3(int2(pixel), 0)).rgb;
    const float viewDepth = lerp(push.near, push.far, depth);
    float3 colour = ground * input.shade;
    if (push.haze[3] > 0.0 && input.far > 0.0) {
        const float covered = push.haze[3] * hazeCovers(push.hazeNoise, push.hazeGround, input.banks, input.uv, input.far);
        colour = lerp(colour, float3(push.haze[0], push.haze[1], push.haze[2]), covered);
    }
    FragmentOut output;
    output.colour = float4(colour, covers * push.opacity);
    output.depth = push.farClip * (viewDepth - push.nearClip) / (viewDepth * (push.farClip - push.nearClip));
    return output;
}
