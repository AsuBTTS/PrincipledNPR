// Outer coordinates use eye-plane UV, with the optional viewer-aligned motion independent of depth.
float2 position = HighlightTransform.xy;
if (Controls.y > 0.5 && Controls.y < 1.5)
{
    position += 0.18 * clamp(float2(View.x, -View.y), -1.0, 1.0);
}
position += Details.x * float2(View.x, -View.y) * 0.35;
float2 v = OuterUV - position;
float s, c;
sincos(Controls.z, s, c);
float2 local = float2(c * v.x + s * v.y, -s * v.x + c * v.y) / max(HighlightTransform.zw, 0.001);
return 0.5 + 0.5 * local;
