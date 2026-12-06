// The color nodes sample using the same acquired inner coordinate. The radial edges use local
// depth-space distance with a pixel-width floor so the sculpted pupil stays attached to the iris.
float r = length(Inner);
float aa = max(fwidth(r), 0.002);
float iris = (1.0 - smoothstep(IrisControls.x - aa, IrisControls.x + aa, r)) * IrisMask;
float3 dye = max((IrisColor - 0.5) * IrisControls.z + 0.5, 0.0) * IrisTint * IrisControls.y;
float vertical = saturate(0.5 - 0.5 * Inner.y / max(IrisControls.x, 0.25));
dye *= lerp(float3(1, 1, 1), GradientColor, vertical * IrisControls.w);
float rim = smoothstep(max(IrisControls.x - LimbusControls.x - aa, 0.0),
    max(IrisControls.x - LimbusControls.x + LimbusControls.y + aa, aa), r);
dye = lerp(dye, LimbusColor, rim * step(0.001, LimbusControls.x));
float pupil = 0.0;
if (PupilControls.x > 1.5) pupil = PupilMask;
else if (PupilControls.x > 0.5 && PupilControls.y > 0.0)
{
    float pupilDist = length(Inner * float2(1.0 / max(PupilControls.z, 0.15), 1.0));
    float pupilWidth = max(PupilControls.w, aa);
    pupil = 1.0 - smoothstep(max(0.0, PupilControls.y - pupilWidth), PupilControls.y + pupilWidth, pupilDist);
}
return float4(lerp(dye, PupilColor, pupil), iris);
