// The painted water of a map in layers that falls or turns (render::MapLayeredFlows, apps/docs/formats/map-layers.md).
// Its picture is unrolled, so the water moves by reading it farther along; the picture of the flows says where it is
// seen and how light it is there.
import map_picture;
import dwe.bindless;

struct VertexIn {
    // Clip space, and where on the map, 0 to 1.
    [[vk::location(0)]] float4 place;
    // Where on the picture; for a whirl, how many rims from the middle of the rim.
    [[vk::location(1)]] float2 at;
    // How many rims from there the eye is.
    [[vk::location(2)]] float2 eye;
    // How much of a turn it has gone, and 1 for a whirl.
    [[vk::location(3)]] float2 turned;
    // The picture of each hour, and that of the flows.
    [[vk::location(4)]] uint2 dayAndDusk;
    [[vk::location(5)]] uint2 nightAndMask;
};

struct VertexOut {
    float4 position : SV_Position;
    float2 place : TEXCOORD0;
    float2 at : TEXCOORD1;
    nointerpolation float2 eye : TEXCOORD2;
    nointerpolation float2 turned : TEXCOORD3;
    nointerpolation uint4 pictures : TEXCOORD4;
};

// assets::FlowLight.
static const float FlowLight = 2.0;
static const float Turn = 6.2831853;
// Its picture goes on along the water.
static const float4 Endless = float4(-1.0e6, 0.0, 1.0e6, 1.0);

[shader("vertex")]
VertexOut vertexMain(VertexIn input) {
    VertexOut output;
    output.position = float4(input.place.xy, 0.0, 1.0);
    output.place = input.place.zw;
    output.at = input.at;
    output.eye = input.eye;
    output.turned = input.turned;
    output.pictures = uint4(input.dayAndDusk, input.nightAndMask);
    return output;
}

// The rings of a funnel go from the rim to the eye, smaller and smaller: finds the one this pixel is on, and where.
float2 onWhirl(float2 at, float2 eye, float turned) {
    const float2 away = at - eye;
    const float a = dot(eye, eye) - 1.0;
    const float b = dot(away, eye);
    const float ring = (-b - sqrt(max(b * b - a * dot(away, away), 0.0))) / a;
    const float2 way = away + eye * ring;
    return float2(atan2(way.y, way.x) / Turn - turned, min(ring, 1.0));
}

[shader("fragment")]
float4 fragmentMain(VertexOut input) : SV_Target {
    const float2 flows = sampleTexture(input.pictures.w, SamplerLinearClamp, input.place).rg;
    if (flows.r <= 0.0) {
        return float4(0.0);
    }
    const float2 uv = input.turned.y > 0.0 ? onWhirl(input.at, input.eye, input.turned.x) : input.at;
    const float3 water = hoursColour(input.pictures.xyz, uv, Endless, true, input.place).rgb;
    return float4(withLamps(saturate(water * flows.g * FlowLight), input.place), 1.0) * flows.r;
}
