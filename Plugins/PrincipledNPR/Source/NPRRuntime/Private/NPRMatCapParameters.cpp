#include "NPRMatCapParameters.h"

#include "Engine/Texture2D.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"

bool FNPRMatCapParameters::Validate(FString& Error) const
{
    Error.Reset();
    const auto InRange = [](double Value, double Min, double Max)
    {
        return FMath::IsFinite(Value) && Value >= Min && Value <= Max;
    };
    const auto Unit = [&InRange](float Value) { return InRange(Value, 0, 1); };
    if (!Unit(Weight) || !Unit(NormalInfluence) || !Unit(Perspective) || !Unit(Tint.R) || !Unit(Tint.G) || !Unit(Tint.B))
    {
        Error = TEXT("MatCap 权重、法线影响、透视修正和染色 RGB 必须为 0–1 的有限值。");
        return false;
    }
    if (!InRange(UVScale.X, .25, 4) || !InRange(UVScale.Y, .25, 4) ||
        !InRange(UVOffset.X, -.5, .5) || !InRange(UVOffset.Y, -.5, .5) ||
        !InRange(RotationDegrees, -180, 180) || !InRange(MipBias, 0, 8) ||
        !InRange(Intensity, 0, 4) || !Unit(MaskStrength))
    {
        Error = TEXT("MatCap 的投影、模糊、强度或遮罩参数超出范围。");
        return false;
    }
    if (Integration > ENPRMatCapIntegration::SurfaceColor || BlendMode > ENPRMatCapBlendMode::Screen ||
        MaskChannel > ENPRMatCapMaskChannel::Alpha)
    {
        Error = TEXT("MatCap 的混合路径、方式或遮罩通道无效。");
        return false;
    }
    if (bEnabled && !IsValid(Texture))
    {
        Error = TEXT("启用 MatCap 前请选择光泽贴图。");
        return false;
    }
    for (const UTexture2D* Input : {Texture.Get(), Mask.Get()})
    {
        if (Input && (!IsValid(Input) || !Input->SRGB || Input->VirtualTextureStreaming || Input->IsNormalMap()))
        {
            Error = TEXT("MatCap 需要非虚拟的普通 sRGB 颜色贴图。");
            return false;
        }
    }
    return true;
}

bool FNPRMatCapParameters::IsSupported(const UMaterialInterface* Material)
{
    if (!IsValid(Material)) return false;
    float Scalar = 0.f;
    FLinearColor RGB;
    UTexture* TextureValue = nullptr;
    return Material->GetScalarParameterValue(FHashedMaterialParameterInfo(NPRMatCapContract::Weight), Scalar)
        && Material->GetScalarParameterValue(FHashedMaterialParameterInfo(NPRMatCapContract::NormalInfluence), Scalar)
        && Material->GetScalarParameterValue(FHashedMaterialParameterInfo(NPRMatCapContract::Perspective), Scalar)
        && Material->GetVectorParameterValue(FHashedMaterialParameterInfo(NPRMatCapContract::Tint), RGB)
        && Material->GetTextureParameterValue(FHashedMaterialParameterInfo(NPRMatCapContract::Texture), TextureValue)
        && Material->GetTextureParameterValue(FHashedMaterialParameterInfo(NPRMatCapContract::Mask), TextureValue);
}

bool FNPRMatCapParameters::RequiresFunctionControls() const
{
    return UVScale != FVector2D(1, 1) || UVOffset != FVector2D::ZeroVector ||
        RotationDegrees != 0.f || MipBias != 0.f || Intensity != 1.f ||
        (Mask && (MaskChannel != ENPRMatCapMaskChannel::Red || MaskStrength != 1.f || bInvertMask)) ||
        Integration == ENPRMatCapIntegration::SurfaceColor;
}

bool FNPRMatCapParameters::HasFunctionControls(const UMaterialInterface* Material)
{
    if (!IsValid(Material)) return false;
    namespace Contract = NPRMatCapContract;
    float Scalar = 0;
    FLinearColor Vector;
    for (const TCHAR* Name : {Contract::MipBias, Contract::Rotation, Contract::Intensity,
        Contract::MaskStrength, Contract::MaskChannel, Contract::InvertMask})
        if (!Material->GetScalarParameterValue(FHashedMaterialParameterInfo(Name), Scalar)) return false;
    return Material->GetVectorParameterValue(FHashedMaterialParameterInfo(Contract::UVScale), Vector)
        && Material->GetVectorParameterValue(FHashedMaterialParameterInfo(Contract::UVOffset), Vector);
}

bool FNPRMatCapParameters::SupportsSurfaceColor(const UMaterialInterface* Material)
{
    float Scalar = 0;
    return IsValid(Material) &&
        Material->GetScalarParameterValue(FHashedMaterialParameterInfo(NPRMatCapContract::Integration), Scalar) &&
        Material->GetScalarParameterValue(FHashedMaterialParameterInfo(NPRMatCapContract::BlendMode), Scalar);
}

bool FNPRMatCapParameters::CanApply(const UMaterialInterface* Material, FString& Error) const
{
    if (!Validate(Error)) return false;
    if (!IsSupported(Material))
    {
        Error = TEXT("当前材质缺少 MatCap 参数。请在编辑器生成兼容材质。");
        return false;
    }
    if (RequiresFunctionControls() && !HasFunctionControls(Material))
    {
        Error = TEXT("此旧材质只支持基础 MatCap 参数。请在编辑器重新应用以升级材质。");
        return false;
    }
    if (Integration == ENPRMatCapIntegration::SurfaceColor && !SupportsSurfaceColor(Material))
    {
        Error = TEXT("此材质图不支持混合表面颜色。请选择独立自发光或重新应用兼容材质。");
        return false;
    }
    return true;
}

bool FNPRMatCapParameters::Apply(UMaterialInstanceDynamic& Instance, FString& Error) const
{
    if (!CanApply(&Instance, Error)) return false;
    const auto SetTexture = [&Instance](FName Name, UTexture2D* Value)
    {
        UTexture* Resolved = Value;
        if (!Resolved)
        {
            // The parent instance can contain a baked override from a combined Toon or Rim material.
            Instance.GetMaterial()->GetTextureParameterDefaultValue(FHashedMaterialParameterInfo(Name), Resolved);
        }
        Instance.SetTextureParameterValue(Name, Resolved);
    };
    SetTexture(NPRMatCapContract::Texture, Texture);
    SetTexture(NPRMatCapContract::Mask, Mask);
    Instance.SetVectorParameterValue(NPRMatCapContract::Tint, FLinearColor(Tint.R, Tint.G, Tint.B));
    Instance.SetScalarParameterValue(NPRMatCapContract::NormalInfluence, NormalInfluence);
    Instance.SetScalarParameterValue(NPRMatCapContract::Perspective, Perspective);
    if (HasFunctionControls(&Instance))
    {
        Instance.SetVectorParameterValue(NPRMatCapContract::UVScale, FLinearColor(UVScale.X, UVScale.Y, 0));
        Instance.SetVectorParameterValue(NPRMatCapContract::UVOffset, FLinearColor(UVOffset.X, UVOffset.Y, 0));
        Instance.SetScalarParameterValue(NPRMatCapContract::Rotation, RotationDegrees);
        Instance.SetScalarParameterValue(NPRMatCapContract::MipBias, MipBias);
        Instance.SetScalarParameterValue(NPRMatCapContract::Intensity, Intensity);
        Instance.SetScalarParameterValue(NPRMatCapContract::MaskChannel, static_cast<uint8>(MaskChannel));
        Instance.SetScalarParameterValue(NPRMatCapContract::MaskStrength, Mask ? MaskStrength : 0.f);
        Instance.SetScalarParameterValue(NPRMatCapContract::InvertMask, Mask && bInvertMask ? 1.f : 0.f);
    }
    if (SupportsSurfaceColor(&Instance))
    {
        Instance.SetScalarParameterValue(NPRMatCapContract::Integration, static_cast<uint8>(Integration));
        Instance.SetScalarParameterValue(NPRMatCapContract::BlendMode, static_cast<uint8>(BlendMode));
    }
    Instance.SetScalarParameterValue(NPRMatCapContract::Weight, bEnabled ? Weight : 0.f);
    return true;
}
