// Diagnostic lens: intentionally simpler than the built-in LiquidGlassMaterial.
float4 Shade(float2 uv, float4 samplerDataExt)
{
    float2 centered = uv - 0.5f;
    float radius = length(centered);
    float weight = 1.0f - smoothstep(0.15f, 0.48f, radius);
    float2 warped = uv - centered * 0.65f * weight;
    float2 dispersion = centered * 0.045f * weight;
    float4 c = texture0.Sample(sampler0, warped);
    c.r = texture0.Sample(sampler0, warped + dispersion).r;
    c.b = texture0.Sample(sampler0, warped - dispersion).b;
    return c;
}
