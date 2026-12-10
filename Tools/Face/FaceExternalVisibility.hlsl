#if PLATFORM_SUPPORTS_DISTANCE_FIELDS
// Trace the renderer's scene distance field in translated world space (cm).
// The first sample comes from UE's DistanceToNearestSurface material expression.
if (Strength > 0.0 && NumGlobalSDFClipmaps > 0)
{
    float distanceAlong = 4.0;
    float distanceToSurface = FirstDistance;
    [loop]
    for (int i = 0; i < 12; ++i)
    {
        if (distanceToSurface < 0.0)
            return 1.0 - Strength;
        distanceAlong += clamp(distanceToSurface, 2.0, 50.0);
        if (distanceAlong > 300.0)
            break;
        distanceToSurface = GetDistanceToNearestSurfaceGlobal(Position + LightDirection * distanceAlong);
    }
}
#endif
return 1.0;
