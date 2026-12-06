#include "NPREyeParameters.h"

#include "Components/MeshComponent.h"
#include "Components/SkinnedMeshComponent.h"
#include "Engine/Texture2D.h"
#include "UObject/UnrealType.h"

#include <initializer_list>

namespace
{
struct FEyeNumberRange
{
    const TCHAR* Name;
    double Value;
    double Minimum;
    double Maximum;
};

bool CheckRanges(std::initializer_list<FEyeNumberRange> Ranges, FString& Error)
{
    for (const FEyeNumberRange& Range : Ranges)
    {
        if (!FMath::IsFinite(Range.Value) || Range.Value < Range.Minimum || Range.Value > Range.Maximum)
        {
            Error = FString::Printf(TEXT("%s 必须为有限值，范围 [%g, %g]。"),
                Range.Name, Range.Minimum, Range.Maximum);
            return false;
        }
    }
    return true;
}

bool CheckAtlas(FVector2D Center, FVector2D Extent, const TCHAR* Name, FString& Error)
{
    constexpr double Tolerance = 1.e-6;
    if (Center.ContainsNaN() || Extent.ContainsNaN() || Extent.GetMin() < 0.001 ||
        (Center - Extent).GetMin() < -Tolerance || (Center + Extent).GetMax() > 1. + Tolerance)
    {
        Error = FString::Printf(TEXT("%s区域必须位于 [0, 1]，两个半轴均须至少为 0.001。"), Name);
        return false;
    }
    return true;
}

bool CheckColor(const FLinearColor& Color, const TCHAR* Name, FString& Error)
{
    return CheckRanges({{Name, Color.R, 0., 16.}, {Name, Color.G, 0., 16.}, {Name, Color.B, 0., 16.}}, Error);
}

bool CheckLinearMask(const UTexture2D* Mask, const TCHAR* Name, FString& Error)
{
    if (Mask && (!IsValid(Mask) || Mask->SRGB))
    {
        Error = FString::Printf(TEXT("%s需要关闭 sRGB 的有效数据纹理。"), Name);
        return false;
    }
    return true;
}
}

bool FNPREyeFrame::Validate(const UMeshComponent* Mesh, FString& Error) const
{
    Error.Reset();
    if (Center.ContainsNaN() || Forward.ContainsNaN() || Up.ContainsNaN() ||
        Forward.IsNearlyZero() || Up.IsNearlyZero() ||
        FVector::CrossProduct(Forward.GetSafeNormal(), Up.GetSafeNormal()).SizeSquared() < 0.001)
    {
        Error = TEXT("眼部中心和轴必须有限，朝外与朝上方向必须有效且不能平行。");
        return false;
    }

    if (!Bone.IsNone())
    {
        const USkinnedMeshComponent* SkinnedMesh = Cast<USkinnedMeshComponent>(Mesh);
        if (!IsValid(SkinnedMesh) || SkinnedMesh->GetBoneIndex(Bone) == INDEX_NONE)
        {
            Error = FString::Printf(TEXT("目标网格没有眼部骨骼 %s。"), *Bone.ToString());
            return false;
        }
    }

    return CheckRanges({{TEXT("虹膜半径"), Radius, double(0.01f), 1000.}, {TEXT("UV 通道"), double(UVChannel), 0., 7.}}, Error)
        && CheckAtlas(RegionCenter, RegionExtent, TEXT("眼部 UV"), Error);
}

bool FNPREyeParameters::Validate(FString& Error) const
{
    Error.Reset();
    if (DepthMode > ENPREyeDepthMode::Geometry || HighlightMode > ENPREyeHighlightMode::Lit ||
        PupilMode > ENPREyePupilMode::Texture || MaskChannel > ENPREyeMaskChannel::Alpha ||
        DepthMapChannel > ENPREyeMaskChannel::Alpha)
    {
        Error = TEXT("Eye 模式或遮罩通道无效。");
        return false;
    }
    if (!IsActive())
    {
        return true;
    }
    if (DepthMode == ENPREyeDepthMode::ParallaxOcclusion && (!IsValid(DepthMap) || POMMinSteps > POMMaxSteps))
    {
        Error = TEXT("POM 需要高度图，且最大步数必须大于等于最小步数。");
        return false;
    }
    if (PupilMode == ENPREyePupilMode::Texture && !IsValid(PupilMask))
    {
        Error = TEXT("贴图瞳孔需要有效的独立瞳孔遮罩。");
        return false;
    }
    if (CorneaNormal && (!IsValid(CorneaNormal) || CorneaNormal->SRGB || CorneaNormal->CompressionSettings != TC_Normalmap))
    {
        Error = TEXT("角膜独立法线需要按 Normalmap 压缩导入，并关闭 sRGB。");
        return false;
    }
    for (const UTexture2D* ColorTexture : {IrisTexture.Get(), HighlightTexture.Get()})
    {
        if (ColorTexture && !IsValid(ColorTexture))
        {
            Error = TEXT("Eye 颜色贴图引用无效。");
            return false;
        }
    }

    if (!CheckRanges({
        {TEXT("虹膜内陷"), IrisDepth, 0., 1.}, {TEXT("虹膜凹面"), IrisConcavity, 0., 0.5},
        {TEXT("角膜曲率"), CorneaCurvature, 0., 1.}, {TEXT("角膜折射率"), CorneaIOR, 1., double(1.6f)},
        {TEXT("最大视差 UV"), MaxOffset, 0., 0.5}, {TEXT("掠射角衰减"), GrazingFade, double(0.01f), 1.},
        {TEXT("POM 最少步数"), double(POMMinSteps), 4., 48.}, {TEXT("POM 最多步数"), double(POMMaxSteps), 4., 48.},
        {TEXT("虹膜大小"), IrisScale, 0.25, 2.}, {TEXT("虹膜亮度"), IrisBrightness, 0., 4.},
        {TEXT("虹膜对比"), IrisContrast, 0., 4.}, {TEXT("渐变强度"), GradientStrength, 0., 1.},
        {TEXT("虹膜外缘宽度"), LimbusWidth, 0., 0.5}, {TEXT("虹膜外缘柔和度"), LimbusSoftness, 0., 0.5},
        {TEXT("瞳孔半径"), PupilRadius, 0., 1.}, {TEXT("瞳孔宽高比"), PupilAspect, double(0.15f), 6.},
        {TEXT("瞳孔边缘柔和度"), PupilSoftness, 0., double(0.2f)},
        {TEXT("角膜粗糙度"), CorneaRoughness, 0., 1.}, {TEXT("角膜镜面"), CorneaSpecular, 0., 1.},
        {TEXT("高光强度"), HighlightStrength, 0., 8.},
        {TEXT("高光横向位置"), HighlightPosition.X, 0., 1.}, {TEXT("高光纵向位置"), HighlightPosition.Y, 0., 1.},
        {TEXT("高光半宽"), HighlightSize.X, 0.001, 1.}, {TEXT("高光半高"), HighlightSize.Y, 0.001, 1.},
        {TEXT("高光旋转"), HighlightRotation, -180., 180.}, {TEXT("高光边缘柔和度"), HighlightSoftness, 0., 1.},
        {TEXT("高光深度差"), HighlightDepthOffset, -0.5, 0.5}, {TEXT("第二光斑强度"), AdditionalHighlight, 0., 8.},
        {TEXT("眼白明暗"), ScleraShade, 0., 1.}, {TEXT("眼睑阴影强度"), LidStrength, 0., 1.},
        {TEXT("眼睑阴影柔和度"), LidSoftness, 0., 1.}, {TEXT("眼睑阴影位置"), LidOffset, -1., 1.},
        {TEXT("原表面光照影响"), LightingInfluence, 0., 1.}, {TEXT("虹膜附加发光强度"), EmissionStrength, 0., 8.}
        }, Error))
    {
        return false;
    }

    return CheckAtlas(IrisCenter, IrisExtent, TEXT("虹膜图集"), Error)
        && CheckLinearMask(EyeMask, TEXT("眼部遮罩"), Error)
        && CheckLinearMask(IrisMask, TEXT("虹膜遮罩"), Error)
        && CheckLinearMask(PupilMask, TEXT("瞳孔遮罩"), Error)
        && CheckLinearMask(DepthMap, TEXT("高度图"), Error)
        && CheckLinearMask(HighlightMask, TEXT("高光遮罩"), Error)
        && CheckLinearMask(LidMask, TEXT("眼睑阴影遮罩"), Error)
        && CheckColor(IrisTint, TEXT("虹膜染色"), Error)
        && CheckColor(GradientColor, TEXT("虹膜渐变"), Error)
        && CheckColor(LimbusColor, TEXT("虹膜外缘"), Error)
        && CheckColor(PupilColor, TEXT("瞳孔颜色"), Error)
        && CheckColor(HighlightColor, TEXT("高光颜色"), Error)
        && CheckColor(ScleraTint, TEXT("眼白颜色"), Error)
        && CheckColor(LidColor, TEXT("眼睑阴影颜色"), Error)
        && CheckColor(EmissionColor, TEXT("虹膜附加发光"), Error);
}


bool FNPREyeOverride::Resolve(const FNPREyeParameters& Inherited, FNPREyeParameters& OutParameters, FString& Error) const
{
    FNPREyeParameters Resolved = Inherited;
    for (const FName Field : Fields)
    {
        const FProperty* Property = FindFProperty<FProperty>(FNPREyeParameters::StaticStruct(), Field);
        if (!Property || !Property->HasAnyPropertyFlags(CPF_Edit))
        {
            Error = FString::Printf(TEXT("Eye 覆写字段 %s 无效。"), *Field.ToString());
            return false;
        }
        Property->CopyCompleteValue_InContainer(&Resolved, &Values);
    }
    if (!Resolved.Validate(Error))
    {
        return false;
    }
    OutParameters = MoveTemp(Resolved);
    return true;
}
