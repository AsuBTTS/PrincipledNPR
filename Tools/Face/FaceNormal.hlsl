float3 n = normalize(SourceNormal);
float3 local = float3(dot(RelativePosition, Forward), dot(RelativePosition, Right), dot(RelativePosition, Up));
float3 localProxy = local - Center;
if (Mode > 1.5)
{
    localProxy /= max(Radii * Radii, 0.000001);
}
float3 projected = localProxy.x * Forward + localProxy.y * Right + localProxy.z * Up;
float3 proxy = Mode > 2.5 ? AuthoredNormal : projected;
if (Mode < 0.5 || dot(proxy, proxy) < 0.000001)
{
    proxy = n;
}
proxy = normalize(proxy);
proxy = normalize(proxy + n * max(0.0, 0.005 - dot(n, proxy)));
float amount = saturate(Weight * (1.0 - Structure * Detail));
SpecularNormal = normalize(lerp(n, proxy, amount * SpecularRedirect));
return normalize(lerp(n, proxy, amount * DiffuseRedirect));
