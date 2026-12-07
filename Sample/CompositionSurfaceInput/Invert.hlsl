export float4 PSBody(float4 color)
{
    return float4(color.a - color.rgb, color.a);
}
