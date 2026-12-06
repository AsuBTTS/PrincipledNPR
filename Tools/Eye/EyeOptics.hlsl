// This body is embedded in MF_NPREyeOptics by the Eye material asset generator.
// EyeCoord is right/up in iris radii. ViewEye points toward the camera in that same basis.
// OpticalSettings: recess, concavity, cornea sag (all radius ratios), cornea IOR.
// TraceSettings: serialized depth mode, max offset (iris diameters), grazing fade, packed flags.
// Atlas: UV center and half extents. The selected DepthTexture channel is an inward depth fraction.
float eyeLengthSquared = dot(ViewEye, ViewEye);
float3 view = ViewEye * rsqrt(max(eyeLengthSquared, 1e-8));
float depth = OpticalSettings.x;
float radiusSquared = dot(EyeCoord, EyeCoord);
float3 ray = -view;
int mode = (int)(TraceSettings.x + 0.5);
float2 atlasScale = float2(Atlas.z, -Atlas.w);
float2 dx = ddx(EyeCoord) * atlasScale;
float2 dy = ddy(EyeCoord) * atlasScale;

if (mode <= 1 || mode == 5 || depth <= 0.0 || view.z <= 0.0 || radiusSquared >= 1.0)
{
    return float4(EyeCoord, 0.0, 0.0);
}

// Flat/Parallax and Refracted use the same entrance; IOR 1 exactly follows the straight ray.
float curvature = min(OpticalSettings.z, depth);
float sag = curvature * (1.0 - radiusSquared);
float3 corneaNormal = normalize(float3(2.0 * curvature * EyeCoord, 1.0));
if (mode == 3 && OpticalSettings.w > 1.0)
{
    ray = refract(ray, corneaNormal, rcp(OpticalSettings.w));
}

float viewFade = smoothstep(0.025, max(TraceSettings.z, 0.026), view.z);
float rayFade = smoothstep(0.02, 0.10, -ray.z);
float edgeFade = 1.0 - smoothstep(0.72, 1.0, sqrt(radiusSquared));
float2 slope = ray.xy / max(-ray.z, 0.02);
slope *= viewFade * rayFade * edgeFade;


float maxRadiusOffset = TraceSettings.y * 2.0;
float2 atlasInset = min(0.5 / max(DepthTextureSize, 1.0), abs(atlasScale) * 0.5);
float2 atlasLow = Atlas.xy - abs(atlasScale) + atlasInset;
float2 atlasHigh = Atlas.xy + abs(atlasScale) - atlasInset;
float concavity = OpticalSettings.y * saturate(depth * 20.0);
float down = sag + depth;

if (mode == 4)
{
    int heightChannel = ((int)(TraceSettings.w + 0.5) >> 1) & 3;
    float maximum = sag + depth + concavity + depth;
    int steps = clamp((int)ceil(lerp(POMSteps.y, POMSteps.x, saturate(view.z))), 4, 48);
    float previousTravel = 0.0;
    float previousGap = -(sag + depth);
    float stepDistance = maximum / steps;
    for (int step = 1; step <= steps; ++step)
    {
        float travel = step * stepDistance;
        float2 shift = travel * slope;
        shift *= min(1.0, maxRadiusOffset * rsqrt(max(dot(shift, shift), 1e-8)));
        float2 local = EyeCoord + shift;
        float2 uv = clamp(Atlas.xy + local * atlasScale, atlasLow, atlasHigh);
        float4 heights = DepthTexture.SampleGrad(DepthTextureSampler, uv, dx, dy);
        float height = heights[heightChannel];
        float bowl = concavity * (1.0 - saturate(dot(local, local)));
        float gap = travel - (sag + depth + bowl + height * depth);
        if (gap >= 0.0)
        {
            float fraction = saturate(-previousGap / max(gap - previousGap, 1e-6));
            down = lerp(previousTravel, travel, fraction);
            break;
        }
        previousTravel = travel;
        previousGap = gap;
        down = travel;
    }
}
else
{
    // Two relaxed ray/concavity updates at a bounded offset avoid a full height-field march.
    for (int iteration = 0; iteration < 2; ++iteration)
    {
        float2 shift = down * slope;
        shift *= min(1.0, maxRadiusOffset * rsqrt(max(dot(shift, shift), 1e-8)));
        float2 local = EyeCoord + shift;
        down = sag + depth + concavity * (1.0 - saturate(dot(local, local)));
    }
}

float2 offset = down * slope;
offset *= min(1.0, maxRadiusOffset * rsqrt(max(dot(offset, offset), 1e-8)));
float remaining = max(1.0 - dot(EyeCoord, EyeCoord), 0.0);
// Limit the whole offset along its ray at the iris aperture. This preserves direction.
float a = dot(offset, offset);
float b = dot(EyeCoord, offset);
float apertureBound = (-b + sqrt(max(b * b + a * remaining, 0.0))) / max(a, 1e-8);
offset *= min(1.0, max(0.0, apertureBound) * 0.999);
return float4(EyeCoord + offset, down - sag, length(offset));
