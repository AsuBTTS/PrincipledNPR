float3 nd = DiffuseNormal;
float3 ns = SpecularNormal;
float x = dot(nd, LightDirection);
float3 halfSum = ViewDirection + LightDirection;
float3 h = dot(halfSum, halfSum) > 1e-8 ? normalize(halfSum) : ns;
float f0 = saturate(Specular);
float painted = saturate(Field * (1.0 - PaintMask * PaintStrength));
float faceLight = lerp(1.0, painted, ShadowStrength * FaceShadow);
float shaped = lerp(faceLight, RampColor.r, RampAmount);
float3 tint = lerp(ShadowTint, LitTint, shaped);
float3 albedo = BaseColor * tint;
 // The SDF already defines the shadow region. Keep readable skin color on its dark side
 // and let the normal contribute only a broad form gradient to the directional exposure.
float diffuseFloor = 0.72;
float form = lerp(diffuseFloor, 1.0, saturate(x));
float3 baseDiffuse = albedo * ((1.0 - f0) * form);
float3 d = ScatterDistance * float3(1.0, 0.66, 0.39);
float3 transport = d / (d + max(Thickness, 0.0) + 1e-4);
float3 a = 0.83 * transport;
float3 wrap = max(x + a, 0.0) / ((1.0 + a) * (1.0 + a));
float3 scatterAlbedo = lerp(albedo, BaseColor * LitTint, (1.0 - faceLight) * 0.18 * transport);
float3 scattered = scatterAlbedo * (1.0 - f0) * lerp(diffuseFloor, 1.0, wrap)
    * lerp(1.0, ScatterColor, transport);
float skin = saturate(SkinWeight * (1.0 - SkinMask));
float3 diffuse = lerp(baseDiffuse, scattered, skin);
float power = max(0.01, (2.0 / (Roughness * Roughness) - 2.0) * lerp(0.5, 1.5, Gloss));
float3 spec = SpecularTint * (f0 * pow(max(dot(ns, h), 0.0), power) * max(dot(ns, LightDirection), 0.0));
float3 ambient = BaseColor * float3(0.16, 0.18, 0.21) * (1.0 - AO * Occlusion);
float3 diagnostic = nd * 0.5 + 0.5;
if (DebugView > 1.5) diagnostic = saturate(0.5 + DistanceUV * DistanceDisplayScale);
if (DebugView > 2.5) diagnostic = painted;
if (DebugView > 3.5) diagnostic = scattered * skin;

// Native diffuse and its diffusion use the same authored lit/shadow color.
// The independently redirected specular is emitted separately from the diffuse slab.
NativeAlbedo = DebugView > 0.5 ? 0.0 : saturate(albedo);
NativeEmissive = DebugView > 0.5 ? diagnostic : spec * LightColor * ExternalVisibility + EmissiveColor;
// Substrate classifies a zero-weight slab as diffuse only when the MFP input is
// also zero. Scaling the radius alone still leaves it on the scattering path.
NativeMFP = skin > 0.0 ? 0.1 * d * max(ScatterColor, 0.01) * lerp(0.35, 1.0, transport) : 0.0;
NativeScale = float3(skin * lerp(1.0, saturate(0.1 * ScatterDistance), ProfileScaleMode), 0, 0);
return DebugView > 0.5 ? diagnostic : (diffuse + spec) * LightColor * ExternalVisibility + ambient + EmissiveColor;
