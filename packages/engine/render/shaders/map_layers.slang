// The layers of a finished map picture (render::MapLayeredPicture, apps/docs/formats/map-layers.md): the ground, the
// planes behind and in front of it and the pieces that move over it. A picture is the day's, seen at the other hours
// through a small light picture, or one whole picture per hour; while the hour changes the finished colours mix. What
// the lamps add at another level than the pictures' goes on in linear light. Pictures come multiplied by their alpha,
// so filtering brings no rim in.
import map_picture;

struct VertexIn {
    [[vk::location(0)]] float4 position;
    [[vk::location(1)]] float2 uv;
    // Where on the map, 0 to 1, its light is read.
    [[vk::location(2)]] float2 place;
    // The picture of each hour, and the flags below.
    [[vk::location(3)]] uint2 dayAndDusk;
    [[vk::location(4)]] uint2 nightAndFlags;
    // The part of the picture that may be read, 0 to 1.
    [[vk::location(5)]] float4 part;
    // What the colours are multiplied by, and the opacity.
    [[vk::location(6)]] float2 tint;
    // How wide the row is of the nearest one, and how far across the picture it has gone.
    [[vk::location(7)]] float2 row;
};

struct VertexOut {
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
    float2 place : TEXCOORD1;
    nointerpolation uint4 pictures : TEXCOORD2;
    nointerpolation float4 part : TEXCOORD3;
    float2 tint : TEXCOORD4;
    float2 row : TEXCOORD5;
};

// The picture goes on sideways.
static const uint LayerRepeats = 1;
// Nothing is behind: the pixel is drawn whole.
static const uint LayerSolid = 2;
// The lamps light it.
static const uint LayerLit = 4;
// It opens round the player.
static const uint LayerClears = 8;
// A loose point, without a picture: `part` is its colour, and an alpha of 0 there adds its light.
static const uint LayerPoint = 16;
// How much of a front plane is left right over the player, and from where on it grows back.
static const float ClearLeast = 0.2;
static const float ClearFrom = 0.45;
[shader("vertex")]
VertexOut vertexMain(VertexIn input) {
    VertexOut output;
    output.position = input.position;
    output.uv = input.uv;
    output.place = input.place;
    output.pictures = uint4(input.dayAndDusk, input.nightAndFlags);
    output.part = input.part;
    output.tint = input.tint;
    output.row = input.row;
    return output;
}

// A soft round spot, brighter in the middle; an ellipse when the point is not as high as it is wide.
float4 pointColour(VertexOut input) {
    const float away = dot(input.uv, input.uv);
    const float covers = (input.part.a > 0.0 ? smoothstep(1.0, 0.6, away) : pow(saturate(1.0 - away), 2.0)) * input.tint.y;
    return float4(input.part.rgb * input.tint.x, input.part.a) * covers;
}

[shader("fragment")]
float4 fragmentMain(VertexOut input) : SV_Target {
    const uint flags = input.pictures.w;
    if ((flags & LayerPoint) != 0) {
        return pointColour(input);
    }
    const bool repeats = (flags & LayerRepeats) != 0;
    const float2 uv = float2(input.uv.x / input.row.x + input.row.y, input.uv.y);
    if (any(uv < input.part.xy) || any(uv > input.part.zw)) {
        return float4(0.0);
    }
    const float2 place = saturate(input.place);
    float4 colour = hoursColour(input.pictures.xyz, uv, input.part, repeats, place);
    if ((flags & LayerLit) != 0 && colour.a > 0.0) {
        colour.rgb = withLamps(saturate(colour.rgb / colour.a), place) * colour.a;
    }
    if ((flags & LayerClears) != 0) {
        const float away = length((input.place - push.clearAt) * push.clearScale);
        colour *= lerp(ClearLeast, 1.0, smoothstep(ClearFrom, 1.0, away));
    }
    colour = float4(colour.rgb * input.tint.x, colour.a) * input.tint.y;
    return (flags & LayerSolid) != 0 ? float4(colour.rgb, 1.0) : colour;
}
