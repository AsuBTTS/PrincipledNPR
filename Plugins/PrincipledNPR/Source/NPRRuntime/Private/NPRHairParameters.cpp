#include "NPRHairParameters.h"

#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NPRStyleProfile.h"
#include "UObject/UnrealType.h"

namespace
{
bool InRange(double Value, double Min, double Max)
{
    return FMath::IsFinite(Value) && Value >= Min && Value <= Max;
}

bool ColorValid(FLinearColor Color)
{
    return InRange(Color.R, 0, 4) && InRange(Color.G, 0, 4) && InRange(Color.B, 0, 4);
}

bool AbsorptionValid(FVector Value)
{
    return InRange(Value.X, 0, 8) && InRange(Value.Y, 0, 8) && InRange(Value.Z, 0, 8);
}

bool HasScalar(const UMaterialInterface* Material, const TCHAR* Name)
{
    float Value = 0;
    return IsValid(Material) && Material->GetScalarParameterValue(
        FHashedMaterialParameterInfo(NPRHairMaterial::Parameter(Name)), Value);
}

bool TextureValid(const UTexture2D* Texture)
{
    return !Texture || (IsValid(Texture) && !Texture->VirtualTextureStreaming &&
        Texture->SRGB && Texture->CompressionSettings != TC_Normalmap &&
        Texture->CompressionSettings != TC_Grayscale && Texture->CompressionSettings != TC_Masks &&
        Texture->CompressionSettings != TC_Alpha && Texture->CompressionSettings != TC_Displacementmap);
}

bool LayerValid(const FNPRHairTextureLayer& Layer)
{
    return TextureValid(Layer.Texture) && ColorValid(Layer.Color) &&
        InRange(Layer.Strength, 0, 1) && InRange(Layer.Rotation, -180, 180) &&
        InRange(Layer.Scale.X, .25, 4) && InRange(Layer.Scale.Y, .25, 4) &&
        InRange(Layer.Offset.X, -1, 1) && InRange(Layer.Offset.Y, -1, 1) &&
        Layer.Blend <= ENPRHairBlend::Screen;
}
}

FNPRHairKajiyaKay::FNPRHairKajiyaKay()
{
    Layers.SetNum(2);
    Layers[0].Shift = -10.f;
    Layers[1].Shift = 9.f;
    Layers[1].Width = 4.f;
    Layers[1].Softness = .45f;
    Layers[1].Gain = .12f;
}

FName NPRHairMaterial::Parameter(const TCHAR* Field)
{
    return FName(FString(TEXT("NPR_Hair_")) + Field);
}

FName NPRHairMaterial::LayerParameter(int32 Layer, const TCHAR* Field)
{
    return FName(FString::Printf(TEXT("NPR_Hair_Layer%d_%s"), Layer, Field));
}

const TCHAR* NPRHairMaterial::ModelMarker(ENPRHairModel Model)
{
    switch (Model)
    {
        case ENPRHairModel::Texture: return TEXT("TextureV1");
        case ENPRHairModel::KajiyaKay: return TEXT("KajiyaV1");
        case ENPRHairModel::Marschner: return TEXT("MarschnerV1");
        case ENPRHairModel::YanFur: return TEXT("YanFurV1");
        default: return nullptr;
    }
}

FName NPRHairMaterial::SpecularParameter(int32 Layer, const TCHAR* Field)
{
    return FName(FString::Printf(TEXT("NPR_Hair_Band%d_%s"), Layer, Field));
}

UTexture2D* NPRHairMaterial::DefaultTexture(bool bWhite)
{
    return LoadObject<UTexture2D>(nullptr, bWhite
        ? TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture")
        : TEXT("/Engine/EngineResources/Black.Black"));
}

bool FNPRHairParameters::Validate(FString& Error) const
{
    Error.Reset();
    if (bFaceShadowOverlay)
    {
        if (ColorValid(FaceShadow.Color) && InRange(FaceShadow.Strength, 0, 1) &&
            InRange(FaceShadow.Softness, 0, 1) && TextureValid(FaceShadow.Mask))
        {
            return true;
        }
        Error = TEXT("发影颜色、强度、柔和度超出范围，或遮罩不是普通 sRGB Texture2D。");
        return false;
    }
    if (Model > ENPRHairModel::YanFur || Direction > ENPRHairDirection::DirectionMap)
    {
        Error = TEXT("当前 Hair 模型或方向来源无效。");
        return false;
    }
    if (!ColorValid(Tint) || !ColorValid(RootTint) || !ColorValid(TipTint) ||
        !InRange(GradientStart, 0, 1) || !InRange(GradientEnd, 0, 1) ||
        GradientEnd - GradientStart < .001f ||
        !InRange(OcclusionStrength, 0, 1))
    {
        Error = TEXT("Hair 颜色或比例超出范围，渐变终点须至少比起点大 0.001。");
        return false;
    }
    if (!InRange(Melanin, 0, 1) || !InRange(MelaninRedness, 0, 1) || !InRange(ColorVariation, 0, 1) ||
        DirectionUV < 0 || DirectionUV > 3 || !InRange(DirectionRotation, -180, 180) ||
        !InRange(DirectionStrength, 0, 1) || !InRange(Bangs.Coverage, 0, 1) ||
        !InRange(Bangs.Opacity, 0, 1) || !TextureValid(Bangs.Mask))
    {
        Error = TEXT("毛发色素、方向、刘海覆盖参数超出范围，或遮罩不是普通 sRGB Texture2D。");
        return false;
    }
    if (!UsesFiberScattering() && (!InRange(Backlight.Strength, 0, 4) ||
        !InRange(Backlight.Softness, 0, 1) || !InRange(Backlight.Transmission, 0, 4) ||
        !ColorValid(Backlight.Tint) || !InRange(Backlight.Thickness, 0, 8) ||
        !AbsorptionValid(Backlight.Absorption)))
    {
        Error = TEXT("Hair 背光、透射、厚度或吸收超出范围。");
        return false;
    }
    if (!TextureValid(BaseTexture) || !TextureValid(DirectionMap) || !TextureValid(Occlusion) || !TextureValid(HighlightMask) ||
        (Model == ENPRHairModel::Texture &&
            (!TextureValid(HighlightRamp) ||
            !LayerValid(FirstHighlight) || !LayerValid(SecondHighlight) ||
            !InRange(ViewInfluence, 0, 1) || !InRange(LightInfluence, 0, 1))))
    {
        Error = TEXT("Hair 高光参数超出范围，或贴图不是普通 sRGB 颜色 Texture2D。");
        return false;
    }
    if (Model == ENPRHairModel::KajiyaKay)
    {
        if (KajiyaKay.Layers.Num() > FNPRHairKajiyaKay::MaxLayers ||
            !InRange(KajiyaKay.LightInfluence, 0, 1) || !InRange(KajiyaKay.ViewOffset, -45, 45))
        {
            Error = TEXT("Kajiya–Kay 支持 0–4 层、0–1 主光权重及 -45° 到 45° 的视角偏移。");
            return false;
        }
        for (const auto& Layer : KajiyaKay.Layers)
        {
            if (!InRange(Layer.Shift, -60, 60) || !InRange(Layer.Width, .5, 60) ||
                !InRange(Layer.Softness, 0, 1) || !InRange(Layer.Gain, 0, 8) ||
                !InRange(Layer.NoiseAngle, 0, 30) || !ColorValid(Layer.Color) ||
                Layer.Profile > ENPRHairBandProfile::Cosine ||
                !TextureValid(Layer.Mask) || !TextureValid(Layer.Ramp) || !TextureValid(Layer.NoiseMap))
            {
                Error = TEXT("Kajiya–Kay 高光层参数超出范围，或贴图不是普通 sRGB 颜色 Texture2D。");
                return false;
            }
        }
    }
    if (UsesFiberScattering())
    {
        const auto& M = Model == ENPRHairModel::YanFur ? YanFur.Cortex : Marschner;
        if (!InRange(M.LongitudinalWidth, 1, 35) || !InRange(M.AzimuthalWidth, 3, 75) ||
            !InRange(M.CuticleTilt, -8, 8) || !InRange(M.IOR, 1.1, 2) ||
            M.AbsorptionMode > ENPRHairAbsorptionMode::Coefficient ||
            !InRange(M.Absorption.X, 0, 8) || !InRange(M.Absorption.Y, 0, 8) || !InRange(M.Absorption.Z, 0, 8) ||
            !InRange(M.Reflection, 0, 2) || !InRange(M.Transmission, 0, 2) || !InRange(M.InternalReflection, 0, 2))
        {
            Error = TEXT("外层纤维的散射宽度、倾角、折射率、吸收或叶瓣强度超出范围。");
            return false;
        }
    }
    if (Model == ENPRHairModel::YanFur &&
        (!InRange(YanFur.RadiusRatio, 0, .95f) || !InRange(YanFur.Scattering, 0, 8) ||
        !InRange(YanFur.Anisotropy, -.6f, .8f) ||
        !InRange(YanFur.Absorption.X, 0, 8) || !InRange(YanFur.Absorption.Y, 0, 8) || !InRange(YanFur.Absorption.Z, 0, 8) ||
        !InRange(YanFur.ScatteredTransmission, 0, 2) || !InRange(YanFur.ScatteredInternalReflection, 0, 2)))
    {
        Error = TEXT("Yan Fur 的髓质半径、吸收、散射或叶瓣强度超出范围。");
        return false;
    }
    return true;
}

bool FNPRHairParameters::Supports(const UMaterialInterface* Material)
{
    return HasScalar(Material, TEXT("FaceShadowEnabled")) ||
        SupportsModel(Material, ENPRHairModel::Texture) || SupportsModel(Material, ENPRHairModel::KajiyaKay) ||
        SupportsModel(Material, ENPRHairModel::Marschner) || SupportsModel(Material, ENPRHairModel::YanFur);
}

bool FNPRHairParameters::SupportsSetup(const UMaterialInterface* Material) const
{
    if (bFaceShadowOverlay)
    {
        return HasScalar(Material, TEXT("FaceShadowEnabled"));
    }
    const bool bNeedsAdvancedGraph = Melanin > 0.f || ColorVariation > 0.f ||
        DirectionUV != 0 || DirectionRotation != 0.f || DirectionStrength != 1.f ||
        (!UsesFiberScattering() && (Backlight.Strength > 0.f || Backlight.Transmission > 0.f));
    return SupportsModel(Material, Model) && (!bNeedsAdvancedGraph || HasScalar(Material, TEXT("MelaninActive"))) &&
        (Bangs.Coverage == 0.f || HasScalar(Material, TEXT("BangsCoverage")));
}

bool FNPRHairParameters::SupportsModel(const UMaterialInterface* Material, ENPRHairModel Model)
{
    const TCHAR* Marker = NPRHairMaterial::ModelMarker(Model);
    float Version = 0;
    return Marker && IsValid(Material) && Material->GetScalarParameterValue(
        FHashedMaterialParameterInfo(NPRHairMaterial::Parameter(Marker)), Version) && Version == 1.f;
}

bool FNPRHairParameters::Apply(UMaterialInstanceDynamic& Material, FString& Error) const
{
    using namespace NPRHairMaterial;
    if (!Validate(Error)) return false;
    auto* White = DefaultTexture(true);
    auto* Black = DefaultTexture(false);
    if (!SupportsSetup(&Material) || !White || !Black)
    {
        Error = TEXT("当前派生材质与 Hair 模型不匹配，请在编辑器选择模型并重新应用。");
        return false;
    }
    const auto Scalar = [&](const TCHAR* Field, float Value) { Material.SetScalarParameterValue(Parameter(Field), Value); };
    const auto Texture = [&](const TCHAR* Field, UTexture2D* Value)
    {
        Material.SetTextureParameterValue(Parameter(Field), Value ? Value : White);
    };
    const auto Vector = [&](const TCHAR* Field, FLinearColor Value)
    {
        Material.SetVectorParameterValue(Parameter(Field), Value);
    };
    Scalar(TEXT("Enabled"), bEnabled ? 1.f : 0.f);
    if (bFaceShadowOverlay)
    {
        Scalar(TEXT("FaceShadowEnabled"), FaceShadow.bVisible ? 1.f : 0.f);
        Scalar(TEXT("FaceShadowStrength"), FaceShadow.Strength);
        Scalar(TEXT("FaceShadowSoftness"), FaceShadow.Softness);
        Texture(TEXT("FaceShadowMask"), FaceShadow.Mask);
        Vector(TEXT("FaceShadowColor"), FaceShadow.Color);
        return true;
    }
    if (HasScalar(&Material, TEXT("BangsCoverage")))
    {
        Scalar(TEXT("BangsCoverage"), Bangs.Coverage);
        Scalar(TEXT("BangsOpacity"), Bangs.Opacity);
        Texture(TEXT("BangsMask"), Bangs.Mask);
    }
    if (HasScalar(&Material, TEXT("MelaninActive")))
    {
        // RGB extinction coefficients per relative unit of path. This is an artistic approximation.
        const FVector Sigma = Melanin * FMath::Lerp(FVector(.42, .70, 1.32), FVector(.25, .67, 1.55), MelaninRedness);
        Vector(TEXT("MelaninSigma"), FLinearColor(Sigma.X, Sigma.Y, Sigma.Z, 0));
        Scalar(TEXT("MelaninActive"), Melanin > 0.f ? 1.f : 0.f);
        Scalar(TEXT("ColorVariation"), ColorVariation);
        Scalar(TEXT("DirectionUV"), DirectionUV);
        Scalar(TEXT("DirectionRotation"), FMath::DegreesToRadians(DirectionRotation));
        Scalar(TEXT("DirectionStrength"), DirectionStrength);
        if (!UsesFiberScattering())
        {
            Vector(TEXT("BacklightTint"), Backlight.Tint);
            Vector(TEXT("BacklightAbsorption"), FLinearColor(Backlight.Absorption.X, Backlight.Absorption.Y, Backlight.Absorption.Z, 0));
            Vector(TEXT("BacklightSettings"), FLinearColor(Backlight.Strength, Backlight.Softness,
                Backlight.Transmission, Backlight.Thickness));
        }
    }
    Scalar(TEXT("RootAlongU"), bRootAlongU ? 1.f : 0.f);
    Scalar(TEXT("ReverseRoot"), bReverseRoot ? 1.f : 0.f);
    Scalar(TEXT("GradientStart"), GradientStart);
    Scalar(TEXT("GradientEnd"), GradientEnd);
    Scalar(TEXT("OcclusionStrength"), OcclusionStrength);
    Scalar(TEXT("ViewInfluence"), ViewInfluence);
    Scalar(TEXT("LightInfluence"), LightInfluence);
    Scalar(TEXT("Direction"), Direction == ENPRHairDirection::DirectionMap && !DirectionMap ? 0 : static_cast<uint8>(Direction));
    Scalar(TEXT("MirrorFlow"), bMirrorFlow ? -1.f : 1.f);
    Texture(TEXT("BaseTexture"), BaseTexture);
    Texture(TEXT("DirectionMap"), DirectionMap);
    Texture(TEXT("Occlusion"), Occlusion);
    Texture(TEXT("HighlightMask"), HighlightMask);
    Texture(TEXT("HighlightRamp"), HighlightRamp);
    Scalar(TEXT("HasRamp"), HighlightRamp ? 1.f : 0.f);
    Vector(TEXT("Tint"), Tint);
    Vector(TEXT("RootTint"), RootTint);
    Vector(TEXT("TipTint"), TipTint);
    if (UsesFiberScattering())
    {
        const auto& M = Model == ENPRHairModel::YanFur ? YanFur.Cortex : Marschner;
        Vector(TEXT("FiberAngles"), FLinearColor(FMath::DegreesToRadians(M.LongitudinalWidth),
            FMath::DegreesToRadians(M.AzimuthalWidth), FMath::DegreesToRadians(M.CuticleTilt), M.IOR));
        Vector(TEXT("FiberAbsorption"), FLinearColor(M.Absorption.X, M.Absorption.Y, M.Absorption.Z, 0));
        Scalar(TEXT("FiberAbsorptionMode"), static_cast<uint8>(M.AbsorptionMode));
        Vector(TEXT("FiberLobes"), FLinearColor(M.Reflection, M.Transmission, M.InternalReflection, 0));
        if (Model == ENPRHairModel::YanFur)
        {
            Vector(TEXT("MedullaOptics"), FLinearColor(YanFur.RadiusRatio, YanFur.Scattering, YanFur.Anisotropy, 0));
            Vector(TEXT("MedullaAbsorption"), FLinearColor(YanFur.Absorption.X, YanFur.Absorption.Y, YanFur.Absorption.Z, 0));
            Vector(TEXT("MedullaLobes"), FLinearColor(YanFur.ScatteredTransmission, YanFur.ScatteredInternalReflection, 0, 0));
        }
        return true;
    }
    if (Model == ENPRHairModel::KajiyaKay)
    {
        Scalar(TEXT("KeyInfluence"), KajiyaKay.LightInfluence);
        Scalar(TEXT("ViewOffset"), FMath::Tan(FMath::DegreesToRadians(KajiyaKay.ViewOffset)));
        for (int32 Index = 0; Index < FNPRHairKajiyaKay::MaxLayers; ++Index)
        {
            const auto Param = [Index](const TCHAR* Field) { return SpecularParameter(Index, Field); };
            const auto* Layer = KajiyaKay.Layers.IsValidIndex(Index) ? &KajiyaKay.Layers[Index] : nullptr;
            const float Gain = Layer && Layer->bEnabled ? Layer->Gain : 0.f;
            Material.SetScalarParameterValue(Param(TEXT("Gain")), Gain);
            if (!Layer) continue;

            const float Width = FMath::DegreesToRadians(Layer->Width);
            const float Shift = FMath::DegreesToRadians(Layer->Shift);
            const float Power = FMath::Loge(.5f) / FMath::Loge(FMath::Cos(Width));
            const float NoiseAngle = Layer->NoiseMap ? FMath::DegreesToRadians(Layer->NoiseAngle) : 0.f;
            Material.SetVectorParameterValue(Param(TEXT("Angles")), FLinearColor(Shift, Width, Power, NoiseAngle));
            Material.SetVectorParameterValue(Param(TEXT("Color")), Layer->Color);
            Material.SetScalarParameterValue(Param(TEXT("Softness")), Layer->Softness);
            Material.SetScalarParameterValue(Param(TEXT("Profile")), static_cast<uint8>(Layer->Profile));
            Material.SetTextureParameterValue(Param(TEXT("Mask")), Layer->Mask ? Layer->Mask.Get() : White);
            Material.SetTextureParameterValue(Param(TEXT("Ramp")), Layer->Ramp ? Layer->Ramp.Get() : White);
            Material.SetTextureParameterValue(Param(TEXT("Noise")), Layer->NoiseMap ? Layer->NoiseMap.Get() : White);
        }
        return true;
    }
    const auto ApplyLayer = [&](int32 Index, const FNPRHairTextureLayer& Layer)
    {
        const auto Param = [Index](const TCHAR* Field) { return NPRHairMaterial::LayerParameter(Index, Field); };
        Material.SetTextureParameterValue(Param(TEXT("Texture")), Layer.Texture ? Layer.Texture.Get() : Black);
        Material.SetScalarParameterValue(Param(TEXT("Strength")), Layer.Texture ? Layer.Strength : 0.f);
        Material.SetScalarParameterValue(Param(TEXT("Blend")), static_cast<uint8>(Layer.Blend));
        float Sin, Cos;
        FMath::SinCos(&Sin, &Cos, FMath::DegreesToRadians(Layer.Rotation));
        Material.SetVectorParameterValue(Param(TEXT("Rotation")), FLinearColor(Cos, Sin, 0, 0));
        Material.SetVectorParameterValue(Param(TEXT("UV")), FLinearColor(Layer.Scale.X, Layer.Scale.Y, Layer.Offset.X, Layer.Offset.Y));
        Material.SetVectorParameterValue(Param(TEXT("Color")), Layer.Color);
    };
    ApplyLayer(0, FirstHighlight);
    ApplyLayer(1, SecondHighlight);
    return true;
}

bool FNPRHairSlot::Resolve(FNPRHairParameters& Resolved, FString& Error) const
{
    FNPRHairParameters Result = Parameters;
    if (IsValid(Profile))
    {
        if (Profile->SchemaVersion != 1)
        {
            Error = TEXT("不支持此 Hair 风格版本。");
            return false;
        }
        Result = Profile->Hair;
        for (FName Field : OverrideFields)
        {
            const FProperty* Property = FindFProperty<FProperty>(FNPRHairParameters::StaticStruct(), Field);
            if (!Property || !Property->HasAnyPropertyFlags(CPF_Edit))
            {
                Error = FString::Printf(TEXT("无法解析 Hair 覆写字段 %s。"), *Field.ToString());
                return false;
            }
            Property->CopyCompleteValue_InContainer(&Result, &Parameters);
        }
    }
    if (!Result.Validate(Error)) return false;
    Resolved = MoveTemp(Result);
    return true;
}
