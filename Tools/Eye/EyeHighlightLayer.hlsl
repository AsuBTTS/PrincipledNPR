// Keep the texture within its own UV rectangle, including at large rotation and near seams.
float edge = length(2.0 * UV - 1.0);
float aa = clamp(fwidth(edge), 0.002, 0.18);
float falloff = 1.0 - smoothstep(max(0.0, 1.0 - Controls.w - aa), 1.0 + aa, edge);
float insideTexture = all(UV >= 0.0) && all(UV <= 1.0) ? 1.0 : 0.0;
float3 artwork = lerp(float3(1, 1, 1), TextureColor, Details.z) * insideTexture;
float second = (1.0 - smoothstep(0.05, 0.13, length(OuterUV - float2(0.64, 0.72)))) * Details.y;
// The Lit mode goes through the root's native specular/roughness inputs, avoiding a second glint.
float emissive = Controls.y < 1.5 ? Controls.x : 0.0;
return (artwork * falloff * ShapeMask + second) * HighlightColor * emissive;
