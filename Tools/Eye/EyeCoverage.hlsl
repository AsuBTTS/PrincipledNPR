// R, G, B, A indices match ENPREyeMaskChannel. The rectangle is the real source geometry region.
float2 mask = saturate((1.0 - abs(Outer)) / max(fwidth(Outer), float2(0.001, 0.001)));
float channel = TextureMask.x;
if (Controls.x > 2.5) channel = TextureMask.w;
else if (Controls.x > 1.5) channel = TextureMask.z;
else if (Controls.x > 0.5) channel = TextureMask.y;
return Enabled * min(mask.x, mask.y) * lerp(1.0, channel, Controls.y);
