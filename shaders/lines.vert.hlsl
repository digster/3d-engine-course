// shaders/lines.vert.hlsl — a line in the world, as wide as we want it on the screen. Lesson 9.11.
//
// A card can draw lines by itself, and one pixel is the only width that all of them can do. So a line is
// a rectangle: six corners, made here, from one record with both of its ends. There is no index
// buffer and no vertex that is a corner. `SV_VertexID` counts from 0 to 5, and that is enough.

cbuffer Lens : register(b0, space1)
{
    float4x4 clip_from_world;
    float2 half_viewport;   // in pixels
    float2 pad0;
};

struct VSInput
{
    float3 a      : TEXCOORD0;
    float  pixels : TEXCOORD1;   // how wide
    float3 b      : TEXCOORD2;
    float4 colour : TEXCOORD3;   // UBYTE4_NORM, sRGB-encoded
    uint   corner : SV_VertexID;
};

struct VSOutput
{
    float4 position : SV_Position;
    float4 colour   : TEXCOORD0;
    float  across   : TEXCOORD1;   // pixels from the middle of the line, with a sign
    float  half_width : TEXCOORD2;
};

VSOutput main(VSInput input)
{
    VSOutput o;
    float4 p = mul(clip_from_world, float4(input.a, 1.0f));
    float4 q = mul(clip_from_world, float4(input.b, 1.0f));

    // What is behind the eye has a negative w, and dividing by that turns it round (3.3). So cut the
    // line where it comes to the front. If all of it is behind, both ends fall on one point.
    const float front = 1.0e-3f;
    if (p.w < front && q.w < front) { q = p = float4(0.0f, 0.0f, 0.0f, 1.0f); }
    else if (p.w < front) { p = lerp(p, q, (front - p.w) / (q.w - p.w)); }
    else if (q.w < front) { q = lerp(q, p, (front - q.w) / (p.w - q.w)); }

    // Now in pixels, because the width is in pixels.
    const float2 s = p.xy / p.w * half_viewport;
    const float2 t = q.xy / q.w * half_viewport;
    const float2 d = t - s;
    const float l = length(d);
    const float2 along = l > 1.0e-4f ? d / l : float2(1.0f, 0.0f);
    const float2 across = float2(-along.y, along.x);

    // The two triangles 0 1 2 and 3 4 5: which end, and which side. One pixel more all round,
    // for the soft edge that the pixel shader makes.
    const float end = (input.corner == 1u || input.corner == 2u || input.corner == 4u) ? 1.0f : 0.0f;
    const float side = (input.corner == 2u || input.corner == 4u || input.corner == 5u) ? 1.0f : -1.0f;
    const float reach = 0.5f * input.pixels + 1.0f;
    const float2 at = lerp(s, t, end) + along * (end > 0.5f ? 0.5f : -0.5f) * input.pixels + across * side * reach;

    o.position = l > 1.0e-4f ? float4(at / half_viewport, 0.0f, 1.0f) : float4(2.0f, 2.0f, 0.0f, 1.0f);
    o.colour = input.colour;
    o.across = side * reach;
    o.half_width = 0.5f * input.pixels;
    return o;
}
