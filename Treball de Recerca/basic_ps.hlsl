Texture2D gAlbedo : register(t0);
SamplerState gSamp : register(s0);

float4 main(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    return float4(1, 0, 1, 1); // ´¿Ñóºì
}
