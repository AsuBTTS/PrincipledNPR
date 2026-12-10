#include "NPRFaceParameters.h"

#include "Engine/Texture2D.h"
#include "NPRFaceDistanceAtlas.h"
#include "UObject/UnrealType.h"

namespace
{
    bool IsInRange(double Value, double Min, double Max)
    {
        return FMath::IsFinite(Value) && Value >= Min && Value <= Max;
    }
}

bool FNPRFaceParameters::Validate(FString& OutError) const
{
    OutError.Reset();
    struct FBound { const TCHAR* Label; double Value; double Min; double Max; };
    const FBound Bounds[] = {
        {TEXT("纹理权重"), TextureWeight, 0, 1},
        {TEXT("法线修正权重"), NormalWeight, 0, 1},
        {TEXT("单方向阴影权重"), SingleWeight, 0, 1},
        {TEXT("多方向阴影权重"), MultiWeight, 0, 1},
        {TEXT("皮肤散射权重"), SkinWeight, 0, 1},
        {TEXT("纹理 UV 通道"), TextureUVChannel, 0, 7},
        {TEXT("手绘阴影强度"), PaintStrength, 0, 1},
        {TEXT("漫反射重定向"), DiffuseRedirect, 0, 1},
        {TEXT("镜面重定向"), SpecularRedirect, 0, 1},
        {TEXT("正面接缝半宽"), SeamDegrees, 0, 180},
        {TEXT("开始回退角"), AngleFadeStart, 0, 180},
        {TEXT("完全回退角"), AngleFadeEnd, 0, 180},
        {TEXT("表情权重"), PoseBlend, 0, 1},
        {TEXT("极点回退比例"), PoleFallback, 0, 1},
        {TEXT("扩散距离"), ScatterDistanceMm, 0, 100},
        {TEXT("厚度"), ThicknessMm, 0, 100},
        {TEXT("腮红权重"), BlushWeight, 0, 1},
        {TEXT("阴影偏移"), ShadowBias, -1, 1},
        {TEXT("阴影柔和度"), ShadowSoftness, 0, 1},
        {TEXT("阴影强度"), ShadowStrength, 0, 1},
        {TEXT("粗糙度"), Roughness, 0.04f, 1},
        {TEXT("镜面反射级"), Specular, 0, 0.08f},
        {TEXT("光泽"), Gloss, 0, 1},
        {TEXT("环境遮蔽强度"), AO, 0, 1},
        {TEXT("接收外部阴影"), ReceiveShadow, 0, 1},
        {TEXT("脸部自阴影"), FaceShadow, 0, 1},
        {TEXT("局部结构保护"), LocalDetail, 0, 1},
    };
    for (const FBound& Bound : Bounds)
    {
        if (!IsInRange(Bound.Value, Bound.Min, Bound.Max))
        {
            OutError = FString::Printf(TEXT("%s 超出 Face 参数范围。"), Bound.Label);
            return false;
        }
    }
    if (!StaticEnum<ENPRFaceNormalProxy>()->IsValidEnumValue(int64(NormalProxy))
        || !StaticEnum<ENPRFaceSingleContract>()->IsValidEnumValue(int64(SingleContract))
        || !StaticEnum<ENPRFaceSkinMode>()->IsValidEnumValue(int64(SkinMode)) || AngleFadeStart > AngleFadeEnd)
    {
        OutError = TEXT("Face 的算法选项无效，或完全回退角小于开始回退角。");
        return false;
    }

    if (!(IsInRange(TextureUVScale.X, 0.0001, 100) && IsInRange(TextureUVScale.Y, 0.0001, 100)))
    {
        OutError = TEXT("纹理 UV 缩放超出 Face 参数范围。");
        return false;
    }
    if (!(IsInRange(TextureUVOffset.X, -100, 100) && IsInRange(TextureUVOffset.Y, -100, 100)))
    {
        OutError = TEXT("纹理 UV 偏移超出 Face 参数范围。");
        return false;
    }
    if (!(IsInRange(ProxyCenter.X, -100000, 100000) && IsInRange(ProxyCenter.Y, -100000, 100000) && IsInRange(ProxyCenter.Z, -100000, 100000)))
    {
        OutError = TEXT("代理中心超出 Face 参数范围。");
        return false;
    }
    if (!(IsInRange(ProxyRadii.X, 0.001, 100000) && IsInRange(ProxyRadii.Y, 0.001, 100000) && IsInRange(ProxyRadii.Z, 0.001, 100000)))
    {
        OutError = TEXT("椭球半径超出 Face 参数范围。");
        return false;
    }
    if (!(IsInRange(ScatterColor.R, 0, 1) && IsInRange(ScatterColor.G, 0, 1) && IsInRange(ScatterColor.B, 0, 1)))
    {
        OutError = TEXT("散射颜色超出 Face 参数范围。");
        return false;
    }
    if (!(IsInRange(BaseColor.R, 0, 1) && IsInRange(BaseColor.G, 0, 1) && IsInRange(BaseColor.B, 0, 1)))
    {
        OutError = TEXT("底色超出 Face 参数范围。");
        return false;
    }
    if (!(IsInRange(LitTint.R, 0, 4) && IsInRange(LitTint.G, 0, 4) && IsInRange(LitTint.B, 0, 4)))
    {
        OutError = TEXT("亮面染色超出 Face 参数范围。");
        return false;
    }
    if (!(IsInRange(ShadowTint.R, 0, 4) && IsInRange(ShadowTint.G, 0, 4) && IsInRange(ShadowTint.B, 0, 4)))
    {
        OutError = TEXT("暗面染色超出 Face 参数范围。");
        return false;
    }
    if (!(IsInRange(Blush.R, 0, 4) && IsInRange(Blush.G, 0, 4) && IsInRange(Blush.B, 0, 4)))
    {
        OutError = TEXT("腮红颜色超出 Face 参数范围。");
        return false;
    }
    if (!(IsInRange(SpecularTint.R, 0, 4) && IsInRange(SpecularTint.G, 0, 4) && IsInRange(SpecularTint.B, 0, 4)))
    {
        OutError = TEXT("镜面染色超出 Face 参数范围。");
        return false;
    }
    if (!(IsInRange(EmissiveColor.R, 0, 4) && IsInRange(EmissiveColor.G, 0, 4) && IsInRange(EmissiveColor.B, 0, 4)))
    {
        OutError = TEXT("自发光颜色超出 Face 参数范围。");
        return false;
    }
    return true;
}

void FNPRFaceParameters::ApplyPreset(ENPRFacePreset Preset)
{
    // Texture, normal, Single-SDF, Multi-SDF, and skin. The shared resources are unchanged.
    constexpr float Weights[][5] = {
        {1.f, 0.f, 0.f, 0.f, 0.f}, // Texture
        {0.f, 1.f, 0.f, 0.f, 0.f}, // Normal
        {0.f, 0.f, 1.f, 0.f, 0.f}, // SDF
        {0.f, 0.f, 0.f, 1.f, 0.f}, // MultiSDF
        {1.f, 0.8f, 0.75f, 0.55f, 0.f}, // Hybrid
        {1.f, 1.f, 0.f, 0.f, 1.f} // SkinLit
    };
    const int32 Index = static_cast<int32>(Preset);
    if (Index < 0 || Index >= UE_ARRAY_COUNT(Weights))
    {
        return;
    }
    TextureWeight = Weights[Index][0];
    NormalWeight = Weights[Index][1];
    SingleWeight = Weights[Index][2];
    MultiWeight = Weights[Index][3];
    SkinWeight = Weights[Index][4];
    bEnableTexture = TextureWeight > 0.f;
    bEnableNormal = NormalWeight > 0.f;
    bEnableSingle = SingleWeight > 0.f;
    bEnableMulti = MultiWeight > 0.f;
    bEnableSkin = SkinWeight > 0.f;
}

bool FNPRFaceOverride::Resolve(const FNPRFaceParameters& Inherited, FNPRFaceParameters& OutParameters,
    FString& OutError) const
{
    FNPRFaceParameters Resolved = Inherited;
    for (FName Field : Fields)
    {
        const FProperty* Property = FindFProperty<FProperty>(FNPRFaceParameters::StaticStruct(), Field);
        if (!Property || !Property->HasAnyPropertyFlags(CPF_Edit))
        {
            OutError = FString::Printf(TEXT("Face 覆盖字段 %s 无效。"), *Field.ToString());
            return false;
        }
        Property->CopyCompleteValue_InContainer(&Resolved, &Values);
    }
    if (!Resolved.Validate(OutError))
    {
        return false;
    }
    OutParameters = MoveTemp(Resolved);
    return true;
}
