// File texture channels. 3x1 grid, green = pass.
//
// 0 R8 takes red     1 RG8 takes red and green     2 RGBA8 keeps all channels
//
// File textures with fewer than four channels keep the leading channels of the
// image, like ReShade. channel_test.png is a 2x1 RGB image with the texels
// (200, 40, 120) and (10, 230, 90). Its blue channel makes luminance differ
// from red, so a grey conversion fails.
// Requires tests_common.fxh, and channel_test.png in a texture search path.

#include "tests_common.fxh"

texture RTex    < source = "channel_test.png"; > { Width = 2; Height = 1; Format = R8; };
texture RgTex   < source = "channel_test.png"; > { Width = 2; Height = 1; Format = RG8; };
texture RgbaTex < source = "channel_test.png"; > { Width = 2; Height = 1; Format = RGBA8; };

sampler R    { Texture = RTex;    MinFilter = POINT; MagFilter = POINT; MipFilter = POINT; };
sampler Rg   { Texture = RgTex;   MinFilter = POINT; MagFilter = POINT; MipFilter = POINT; };
sampler Rgba { Texture = RgbaTex; MinFilter = POINT; MagFilter = POINT; MipFilter = POINT; };

static const float4 TEXEL_0 = float4(200, 40, 120, 255) / 255.0;
static const float4 TEXEL_1 = float4(10, 230, 90, 255) / 255.0;

bool run_test(uint index)
{
    float2 at0 = float2(0.25, 0.5);
    float2 at1 = float2(0.75, 0.5);

    if (index == 0) return abs(tex2D(R, at0).r - TEXEL_0.r) < EPSILON
                        && abs(tex2D(R, at1).r - TEXEL_1.r) < EPSILON;
    if (index == 1) return all(abs(tex2D(Rg, at0).rg - TEXEL_0.rg) < EPSILON)
                        && all(abs(tex2D(Rg, at1).rg - TEXEL_1.rg) < EPSILON);
    if (index == 2) return approx_equal4(tex2D(Rgba, at0), TEXEL_0)
                        && approx_equal4(tex2D(Rgba, at1), TEXEL_1);
    return false;
}

float4 GridPS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    float2 local_uv;
    for (uint index = 0; index < 3; index++)
    {
        if (cell_uv(uv, index, 0, 3, 1, local_uv))
            return float4(cell_result(local_uv, run_test(index)), 1.0);
    }

    return float4(COLOR_BACKGROUND, 1.0);
}

technique TextureChannelsTest
{
    pass
    {
        VertexShader = PostProcessVS;
        PixelShader = GridPS;
    }
}
