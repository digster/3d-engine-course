// shaders/lines.frag.hlsl — the colour of a line, and a soft edge. Lesson 9.11.

cbuffer Target : register(b0, space3)
{
    float encode;   // 1 = the target is plain UNORM, and what we write is what the screen gets (6.1)
    float pad0;     // three times one, and not a float3: that would begin at 16 (4.6)
    float pad1;
    float pad2;
};

struct PSInput
{
    float4 position : SV_Position;
    float4 colour   : TEXCOORD0;
    float  across   : TEXCOORD1;
    float  half_width : TEXCOORD2;
};

float srgb_to_linear(float c) { return c <= 0.04045f ? c / 12.92f : pow((c + 0.055f) / 1.055f, 2.4f); }

float4 main(PSInput input) : SV_Target
{
    // How much of this pixel the line covers, near enough: from the middle of the pixel to the edge
    // of the line, half a pixel to either side of which it goes from all to nothing (6.14).
    const float coverage = saturate(input.half_width + 0.5f - abs(input.across));
    const float3 c = input.colour.rgb;
    const float3 shown = encode > 0.5f ? c : float3(srgb_to_linear(c.r), srgb_to_linear(c.g), srgb_to_linear(c.b));
    return float4(shown, input.colour.a * coverage);
}
