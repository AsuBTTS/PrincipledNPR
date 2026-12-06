// Projects a bounded regional eye coordinate into the iris atlas with a half-texel inset.
float2 inset = min(0.5 / max(TextureSize, 1.0), Atlas.zw * 0.5);
float2 uv = Atlas.xy + Coordinate * float2(Atlas.z, -Atlas.w);
return clamp(uv, Atlas.xy - Atlas.zw + inset, Atlas.xy + Atlas.zw - inset);
