#include "NPREyeMaterial.h"

#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NPREyeBinding.h"

namespace NPREyeMaterial
{
FName Parameter(ESide Side, const TCHAR* Field)
{
    return FName(FString::Printf(TEXT("NPR_Eye%s_%s"), Side == ESide::Primary ? TEXT("A") : TEXT("B"), Field));
}

bool Supports(const UMaterialInterface* Material, ESide Side)
{
    float Version = 0.f;
    return IsValid(Material) && Material->GetScalarParameterValue(
        FHashedMaterialParameterInfo(Parameter(Side, TEXT("Enabled"))), Version);
}

bool CanApply(const UMaterialInterface* Material, ESide Side, const FNPREyeParameters& Eye, FString& Error)
{
    if (!Eye.IsActive())
    {
        return true;
    }
    if (!Supports(Material, Side))
    {
        Error = TEXT("材质缺少此眼的 Eye 参数。请从兼容源重新准备材质。");
        return false;
    }
    if (Material->GetShadingModels().IsUnlit() &&
        ((Eye.bHighlightEnabled && Eye.HighlightMode == ENPREyeHighlightMode::Lit) ||
        !FMath::IsNearlyEqual(Eye.LightingInfluence, 1.f)))
    {
        Error = TEXT("当前 Unlit 材质没有场景受光通路。可使用固定或视角高光，并保留默认光照影响。");
        return false;
    }
    UTexture* UnusedTexture = nullptr;
    if (Eye.CorneaNormal && !Material->GetTextureParameterValue(
        FHashedMaterialParameterInfo(Parameter(Side, TEXT("CorneaNormal"))), UnusedTexture))
    {
        Error = TEXT("源材质没有兼容的角膜法线输入。");
        return false;
    }
    return true;
}
void ApplyFrame(UMaterialInstanceDynamic& Instance, ESide Side, const FNPREyeWorldFrame& Frame)
{
    Instance.SetVectorParameterValue(Parameter(Side, TEXT("Forward")), FLinearColor(FVector3f(Frame.Forward)));
    Instance.SetVectorParameterValue(Parameter(Side, TEXT("Up")), FLinearColor(FVector3f(Frame.Up)));
    Instance.SetVectorParameterValue(Parameter(Side, TEXT("Right")), FLinearColor(FVector3f(Frame.Right)));
    Instance.SetVectorParameterValue(Parameter(Side, TEXT("OriginAndRadius")),
        FLinearColor(Frame.Center.X, Frame.Center.Y, Frame.Center.Z, Frame.Radius));
}

void Apply(UMaterialInstanceDynamic& Instance, ESide Side, const FNPREyeFrame& Frame,
    const FNPREyeWorldFrame& WorldFrame, const FNPREyeParameters& Eye)
{
    const auto SetFloat = [&](const TCHAR* Field, float Value)
    {
        Instance.SetScalarParameterValue(Parameter(Side, Field), Value);
    };
    const auto SetVector = [&](const TCHAR* Field, const FLinearColor& Value)
    {
        Instance.SetVectorParameterValue(Parameter(Side, Field), Value);
    };
    const auto SetTexture = [&](const TCHAR* Field, UTexture2D* Texture)
    {
        const FName Name = Parameter(Side, Field);
        UTexture* Value = Texture;
        if (!Value && IsValid(Instance.Parent))
        {
            Instance.Parent->GetTextureParameterValue(FHashedMaterialParameterInfo(Name), Value);
        }
        if (Value)
        {
            Instance.SetTextureParameterValue(Name, Value);
        }
    };

    SetFloat(TEXT("Enabled"), Eye.IsActive() ? 1.f : 0.f);
    if (!Eye.IsActive())
    {
        return;
    }

    ApplyFrame(Instance, Side, WorldFrame);
    SetVector(TEXT("Region"), FLinearColor(Frame.RegionCenter.X, Frame.RegionCenter.Y, Frame.RegionExtent.X, Frame.RegionExtent.Y));
    SetVector(TEXT("Atlas"), FLinearColor(Eye.IrisCenter.X, Eye.IrisCenter.Y, Eye.IrisExtent.X, Eye.IrisExtent.Y));
    SetVector(TEXT("OpticalSettings"), FLinearColor(Eye.IrisDepth, Eye.IrisConcavity, Eye.CorneaCurvature, Eye.CorneaIOR));
    // Bit 0 keeps the existing U-mirror encoding. The next two bits select the POM data channel.
    const float TraceFlags = static_cast<float>(2 * static_cast<uint8>(Eye.DepthMapChannel) + (Frame.bMirrorU ? 1 : 0));
    SetVector(TEXT("TraceSettings"), FLinearColor(static_cast<float>(Eye.DepthMode), Eye.MaxOffset, Eye.GrazingFade, TraceFlags));
    SetVector(TEXT("POMSteps"), FLinearColor(Eye.POMMinSteps, Eye.POMMaxSteps, 0.f, 0.f));
    SetVector(TEXT("IrisControls"), FLinearColor(Eye.IrisScale, Eye.IrisBrightness, Eye.IrisContrast, Eye.GradientStrength));
    SetVector(TEXT("LimbusControls"), FLinearColor(Eye.LimbusWidth, Eye.LimbusSoftness, 0.f, 0.f));
    SetVector(TEXT("PupilControls"), FLinearColor(static_cast<float>(Eye.PupilMode), Eye.PupilRadius, Eye.PupilAspect, Eye.PupilSoftness));
    SetVector(TEXT("NormalControls"), FLinearColor(Eye.CorneaRoughness, Eye.CorneaSpecular, Eye.CorneaNormal ? 1.f : 0.f, 0.f));
    SetVector(TEXT("HighlightTransform"), FLinearColor(Eye.HighlightPosition.X, Eye.HighlightPosition.Y, Eye.HighlightSize.X, Eye.HighlightSize.Y));
    SetVector(TEXT("HighlightControls"), FLinearColor(Eye.bHighlightEnabled ? Eye.HighlightStrength : 0.f,
        static_cast<float>(Eye.HighlightMode), FMath::DegreesToRadians(Eye.HighlightRotation), Eye.HighlightSoftness));
    SetVector(TEXT("HighlightDetails"), FLinearColor(Eye.HighlightDepthOffset, Eye.AdditionalHighlight, Eye.HighlightTexture ? 1.f : 0.f, 0.f));
    SetVector(TEXT("LidControls"), FLinearColor(Eye.LidStrength, Eye.LidSoftness, Eye.LidOffset, Eye.LidMask ? 1.f : 0.f));
    const float Lighting = Instance.GetShadingModels().IsUnlit() ? 1.f : Eye.LightingInfluence;
    SetVector(TEXT("SurfaceControls"), FLinearColor(Eye.ScleraShade, Lighting, Eye.EmissionStrength, 0.f));
    SetVector(TEXT("EyeMaskControls"), FLinearColor(static_cast<float>(Eye.MaskChannel), Eye.EyeMask ? 1.f : 0.f, Eye.IrisTexture ? 1.f : 0.f, 0.f));
    SetVector(TEXT("IrisTint"), Eye.IrisTint);
    SetVector(TEXT("GradientColor"), Eye.GradientColor);
    SetVector(TEXT("LimbusColor"), Eye.LimbusColor);
    SetVector(TEXT("PupilColor"), Eye.PupilColor);
    SetVector(TEXT("HighlightColor"), Eye.HighlightColor);
    SetVector(TEXT("ScleraTint"), Eye.ScleraTint);
    SetVector(TEXT("LidColor"), Eye.LidColor);
    SetVector(TEXT("EmissionColor"), Eye.EmissionColor);
    SetTexture(TEXT("EyeMask"), Eye.EyeMask);
    SetTexture(TEXT("DepthTexture"), Eye.DepthMap);
    SetTexture(TEXT("IrisTexture"), Eye.IrisTexture);
    SetTexture(TEXT("IrisMask"), Eye.IrisMask);
    SetTexture(TEXT("PupilMask"), Eye.PupilMask);
    SetTexture(TEXT("CorneaNormal"), Eye.CorneaNormal);
    SetTexture(TEXT("HighlightTexture"), Eye.HighlightTexture);
    SetTexture(TEXT("HighlightMask"), Eye.HighlightMask);
    SetTexture(TEXT("LidMask"), Eye.LidMask);
}
}
