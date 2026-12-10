#include "NPRStyleBindingComponent.h"

#include "Components/MeshComponent.h"
#include "Components/LightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Texture2DArray.h"
#include "Components/SkinnedMeshComponent.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NPRFaceDistanceAtlas.h"
#include "NPRStyleProfile.h"
#include "RenderUtils.h"
#include "RHIGlobals.h"

namespace
{
    FName Pin(const TCHAR* Name)
    {
        return FName(FString(TEXT("NPR_Face_")) + Name);
    }

    void Scalar(UMaterialInstanceDynamic& MID, const TCHAR* Name, double Value)
    {
        MID.SetScalarParameterValue(Pin(Name), float(Value));
    }

    void Vector(UMaterialInstanceDynamic& MID, const TCHAR* Name, const FVector& Value)
    {
        MID.SetVectorParameterValue(Pin(Name), FLinearColor(float(Value.X), float(Value.Y), float(Value.Z)));
    }

    void Slices(UMaterialInstanceDynamic& MID, const TCHAR* Name, const FNPRFaceDirectionSample& Sample)
    {
        const FIntVector4& I = Sample.Slices;
        MID.SetVectorParameterValue(Pin(Name), FLinearColor(float(I.X), float(I.Y), float(I.Z), float(I.W)));
    }

    bool IsMask(const UTexture2D* Texture)
    {
        return IsValid(Texture) && Texture->GetMaterialType() == MCT_Texture2D
            && !Texture->SRGB && Texture->CompressionSettings == TC_Masks;
    }

    bool IsColor(const UTexture2D* Texture)
    {
        return IsValid(Texture) && Texture->GetMaterialType() == MCT_Texture2D
            && Texture->SRGB && Texture->CompressionSettings == TC_Default;
    }

    bool IsNormal(const UTexture2D* Texture)
    {
        return IsValid(Texture) && Texture->GetMaterialType() == MCT_Texture2D
            && !Texture->SRGB && Texture->CompressionSettings == TC_Normalmap;
    }

    void SetMask(UMaterialInstanceDynamic& MID, const TCHAR* Name, UTexture2D* Texture, double Weight)
    {
        const bool bAvailable = IsMask(Texture);
        if (bAvailable)
        {
            MID.SetTextureParameterValue(Pin(Name), Texture);
        }
        Scalar(MID, *(FString(Name) + TEXT("Amount")), bAvailable ? Weight : 0.0);
    }

    bool IsAtlas(const UNPRFaceDistanceAtlas* Atlas)
    {
        FString Error;
        return IsValid(Atlas) && Atlas->Validate(Error);
    }

    bool HasFaceContribution(const FNPRFaceParameters& P)
    {
        const bool Texture = P.bEnableTexture && P.TextureWeight > 0.f
            && (IsColor(P.BaseMap) || IsMask(P.PaintMap) || IsMask(P.TintMask)
                || IsMask(P.StructureMask) || IsMask(P.AOMap));
        const bool Normal = P.bEnableNormal && P.NormalWeight > 0.f
            && P.NormalProxy != ENPRFaceNormalProxy::Original
            && (P.NormalProxy != ENPRFaceNormalProxy::Custom || IsNormal(P.CustomNormal));
        const bool Single = P.bEnableSingle && P.SingleWeight > 0.f
            && (P.SingleContract == ENPRFaceSingleContract::UVDistance ? IsAtlas(P.SingleDistance)
                : IsMask(P.SingleLeft) || IsMask(P.SingleRight));
        const bool Multi = P.bEnableMulti && P.MultiWeight > 0.f && IsAtlas(P.MultiAtlas);
        const bool Emissive = P.EmissiveColor.R > 0.f || P.EmissiveColor.G > 0.f || P.EmissiveColor.B > 0.f;
        return Texture || Normal || Single || Multi || Emissive || (P.bEnableSkin && P.SkinWeight > 0.f
            && P.ScatterDistanceMm > 0.f);
    }

    double Smooth(double Min, double Max, double Value)
    {
        const double T = FMath::Clamp((Value - Min) / FMath::Max(Max - Min, 0.001), 0.0, 1.0);
        return T * T * (3.0 - 2.0 * T);
    }

    void SetFaceStyle(FNPRActiveFaceSlot& Active)
    {
        const FNPRFaceParameters& P = Active.Parameters;
        UMaterialInstanceDynamic& MID = *Active.Instance;
        const float Texture = P.bEnableTexture ? P.TextureWeight : 0.f;
        const bool bBase = IsColor(P.BaseMap);
        Scalar(MID, TEXT("BaseAmount"), bBase ? Texture : 0.f);
        if (bBase)
        {
            MID.SetTextureParameterValue(Pin(TEXT("BaseMap")), P.BaseMap);
        }
        SetMask(MID, TEXT("TintMask"), P.TintMask, Texture * P.BlushWeight);
        SetMask(MID, TEXT("PaintMap"), P.PaintMap, Texture);
        SetMask(MID, TEXT("AOMap"), P.AOMap, Texture);
        SetMask(MID, TEXT("StructureMask"), P.StructureMask, Texture);
        SetMask(MID, TEXT("ThicknessMap"), P.ThicknessMap, 1.f);
        SetMask(MID, TEXT("SkinMask"), P.SkinMask, 1.f);
        SetMask(MID, TEXT("Ramp"), P.Ramp, 1.f);
        Scalar(MID, TEXT("TextureUVChannel"), P.TextureUVChannel);
        MID.SetVectorParameterValue(Pin(TEXT("TextureTransform")), FLinearColor(float(P.TextureUVScale.X),
            float(P.TextureUVScale.Y), float(P.TextureUVOffset.X), float(P.TextureUVOffset.Y)));
        const bool bCustomNormal = IsNormal(P.CustomNormal);
        if (bCustomNormal)
        {
            MID.SetTextureParameterValue(Pin(TEXT("CustomNormal")), P.CustomNormal);
        }
        const bool bValidNormal = P.NormalProxy != ENPRFaceNormalProxy::Custom || bCustomNormal;
        Scalar(MID, TEXT("NormalMode"), uint8(P.NormalProxy));
        Scalar(MID, TEXT("NormalWeight"), P.bEnableNormal && bValidNormal ? P.NormalWeight : 0.f);
        Vector(MID, TEXT("ProxyCenter"), P.ProxyCenter);
        Vector(MID, TEXT("ProxyRadii"), P.ProxyRadii);
        Scalar(MID, TEXT("DiffuseRedirect"), P.DiffuseRedirect);
        Scalar(MID, TEXT("SpecularRedirect"), P.SpecularRedirect);
        const bool bDistance = P.SingleContract == ENPRFaceSingleContract::UVDistance;
        UTexture2D* Left = IsMask(P.SingleLeft) ? P.SingleLeft.Get() : nullptr;
        UTexture2D* Right = IsMask(P.SingleRight) ? P.SingleRight.Get() : nullptr;
        const bool bMirror = P.bMirrorSingle && Left;
        if (bMirror || !Right) Right = Left;
        if (!Left) Left = Right;
        if (Left)
        {
            MID.SetTextureParameterValue(Pin(TEXT("SingleLeft")), Left);
            MID.SetTextureParameterValue(Pin(TEXT("SingleRight")), Right);
        }
        const bool bSingleAtlas = bDistance && IsAtlas(P.SingleDistance);
        const bool bMultiAtlas = IsAtlas(P.MultiAtlas);
        if (bSingleAtlas)
        {
            MID.SetTextureParameterValue(Pin(TEXT("SingleAtlas")), P.SingleDistance->Distances);
        }
        if (bMultiAtlas)
        {
            MID.SetTextureParameterValue(Pin(TEXT("MultiAtlas")), P.MultiAtlas->Distances);
        }
        Scalar(MID, TEXT("MirrorSingle"), bMirror);
        Scalar(MID, TEXT("UseSingleDistance"), bDistance);
        Scalar(MID, TEXT("SingleUVChannel"), bSingleAtlas ? P.SingleDistance->Grid.UVChannel : P.TextureUVChannel);
        Scalar(MID, TEXT("MultiUVChannel"), bMultiAtlas ? P.MultiAtlas->Grid.UVChannel : 0);
        Scalar(MID, TEXT("SingleWeight"), P.bEnableSingle && (bDistance ? bSingleAtlas : Left != nullptr) ? P.SingleWeight : 0.f);
        Scalar(MID, TEXT("MultiWeight"), P.bEnableMulti && bMultiAtlas ? P.MultiWeight : 0.f);
        Scalar(MID, TEXT("SingleBias"), P.ShadowBias * (bDistance ? 0.10f : 1.f));
        Scalar(MID, TEXT("SingleSoftness"), bDistance ? 0.001 + 0.030 * P.ShadowSoftness : 0.002 + 0.042 * P.ShadowSoftness);
        Scalar(MID, TEXT("MultiBias"), P.ShadowBias * 0.10f);
        Scalar(MID, TEXT("MultiSoftness"), 0.001 + 0.030 * P.ShadowSoftness);
        Scalar(MID, TEXT("DistanceDisplayScale"), bMultiAtlas ? 0.5 / P.MultiAtlas->Grid.DistanceLimitUV : 4.0);

        const double NormalCenter = 0.125 + 0.125 * P.ShadowBias;
        const double NormalHalfWidth = 0.01 + 0.43 * P.ShadowSoftness;
        Scalar(MID, TEXT("NormalShadowMin"), NormalCenter - NormalHalfWidth);
        Scalar(MID, TEXT("NormalShadowMax"), NormalCenter + NormalHalfWidth);
        Scalar(MID, TEXT("PaintStrength"), P.PaintStrength);
        Scalar(MID, TEXT("LocalDetail"), P.LocalDetail);
        Scalar(MID, TEXT("AO"), P.AO);
        Scalar(MID, TEXT("ShadowStrength"), P.ShadowStrength);
        Scalar(MID, TEXT("FaceShadow"), P.FaceShadow);
        Scalar(MID, TEXT("Roughness"), P.Roughness);
        Scalar(MID, TEXT("Specular"), P.Specular);
        Scalar(MID, TEXT("Gloss"), P.Gloss);
        Scalar(MID, TEXT("Thickness"), P.ThicknessMm);
        Scalar(MID, TEXT("ScatterDistance"), P.ScatterDistanceMm);
        Scalar(MID, TEXT("SkinWeight"), P.bEnableSkin ? P.SkinWeight : 0.f);
        Scalar(MID, TEXT("DebugView"), uint8(Active.Settings.DebugView));
        MID.SetVectorParameterValue(Pin(TEXT("BaseColor")), P.BaseColor);
        MID.SetVectorParameterValue(Pin(TEXT("Blush")), P.Blush);
        MID.SetVectorParameterValue(Pin(TEXT("LitTint")), P.LitTint);
        MID.SetVectorParameterValue(Pin(TEXT("ShadowTint")), P.ShadowTint);
        MID.SetVectorParameterValue(Pin(TEXT("SpecularTint")), P.SpecularTint);
        MID.SetVectorParameterValue(Pin(TEXT("EmissiveColor")), P.EmissiveColor);
        MID.SetVectorParameterValue(Pin(TEXT("ScatterColor")), P.ScatterColor);
    }

    void RefreshFaceFrame(const FNPRActiveFaceSlot& Active)
    {
        const FNPRFaceSlot& S = Active.Settings;
        const FNPRFaceParameters& P = Active.Parameters;
        auto& MID = *Active.Instance;
        const FTransform Parent = S.Mesh->DoesSocketExist(S.HeadSocketOrBone)
            ? S.Mesh->GetSocketTransform(S.HeadSocketOrBone) : S.Mesh->GetComponentTransform();
        const FTransform Frame = S.HeadFrame * Parent;
        const ULightComponent* Light = IsValid(S.KeyLight) ? S.KeyLight->GetLightComponent() : nullptr;
        const FVector Direction = Light ? -S.KeyLight->GetActorForwardVector() : S.FallbackLight.GetSafeNormal();
        const FNPRFaceLightAngles Angles = FNPRFaceLightAngles::FromDirection(Frame.InverseTransformVectorNoScale(Direction));

        Vector(MID, TEXT("HeadPosition"), Frame.GetLocation());
        Vector(MID, TEXT("HeadForward"), Frame.GetUnitAxis(EAxis::X));
        Vector(MID, TEXT("HeadRight"), Frame.GetUnitAxis(EAxis::Y));
        Vector(MID, TEXT("HeadUp"), Frame.GetUnitAxis(EAxis::Z));
        Vector(MID, TEXT("LightDirection"), Direction);
        MID.SetVectorParameterValue(Pin(TEXT("LightColor")), Light ? Light->GetLightColor() : FLinearColor::White);
        // Skinned faces are absent from the mesh distance field, so the visibility ray
        // can test scene geometry without hitting the receiver's own surface.
        Scalar(MID, TEXT("ReceiveShadow"), Light && Light->CastShadows && S.Mesh->IsA<USkinnedMeshComponent>()
            ? P.ReceiveShadow : 0.f);

        const double AbsYaw = FMath::Abs(Angles.YawDegrees);
        const double Pole = Smooth(0.04, 0.28, Angles.Horizontal);
        Scalar(MID, TEXT("AbsoluteYawNormalized"), AbsYaw / 180.0);
        Scalar(MID, TEXT("SingleSide"), Smooth(-P.SeamDegrees, P.SeamDegrees, Angles.YawDegrees));
        Scalar(MID, TEXT("SingleInfluence"), Pole * (1.0 - Smooth(P.AngleFadeStart, P.AngleFadeEnd, AbsYaw)));
        Scalar(MID, TEXT("MultiInfluence"), 1.0 - (1.0 - Pole) * P.PoleFallback);

        if (P.bEnableSingle && P.SingleContract == ENPRFaceSingleContract::UVDistance && IsValid(P.SingleDistance)
            && P.SingleDistance->Grid.YawDegrees.Num() >= 3 && P.SingleDistance->Grid.PitchDegrees.Num() >= 3
            && !P.SingleDistance->Grid.Poses.IsEmpty())
        {
            FNPRFaceLightAngles Horizontal = Angles;
            Horizontal.PitchDegrees = 0.0;
            const auto Sample = P.SingleDistance->Grid.SelectDirection(Horizontal, 0);
            Slices(MID, TEXT("SingleSlices"), Sample);
            Scalar(MID, TEXT("SingleYaw"), Sample.Blend.X);
            Scalar(MID, TEXT("SinglePitch"), Sample.Blend.Y);
        }

        if (P.bEnableMulti && IsValid(P.MultiAtlas) && P.MultiAtlas->Grid.YawDegrees.Num() >= 3
            && P.MultiAtlas->Grid.PitchDegrees.Num() >= 3 && !P.MultiAtlas->Grid.Poses.IsEmpty())
        {
            const FNPRFaceDistanceGrid& Grid = P.MultiAtlas->Grid;
            const int32 A = FMath::Max(0, Grid.Poses.IndexOfByKey(S.PoseA));
            const int32 B = Grid.Poses.IndexOfByKey(S.PoseB);
            const auto SampleA = Grid.SelectDirection(Angles, A);
            Slices(MID, TEXT("MultiSlicesA"), SampleA);
            Slices(MID, TEXT("MultiSlicesB"), B == INDEX_NONE ? SampleA : Grid.SelectDirection(Angles, B));
            Scalar(MID, TEXT("MultiYaw"), SampleA.Blend.X);
            Scalar(MID, TEXT("MultiPitch"), SampleA.Blend.Y);
            Scalar(MID, TEXT("PoseBlend"), B == INDEX_NONE ? 0.f : P.PoseBlend);
        }
    }
}

const FNPRFaceSlot* UNPRStyleBindingComponent::FindFace(const UMeshComponent* Mesh, int32 Slot) const
{
    return FaceSlots.FindByPredicate([Mesh, Slot](const FNPRFaceSlot& S) { return S.Mesh == Mesh && S.Slot == Slot; });
}

const FNPRActiveFaceSlot* UNPRStyleBindingComponent::FindActiveFace(const UMeshComponent* Mesh, int32 Slot) const
{
    return ActiveFaceSlots.FindByPredicate([Mesh, Slot](const FNPRActiveFaceSlot& S)
        { return S.Settings.Mesh == Mesh && S.Settings.Slot == Slot; });
}

bool UNPRStyleBindingComponent::ConfigureFace(const FNPRFaceSlot& Settings, FString& OutError)
{
    FNPRFaceSlot Saved = Settings;
    if (const FNPRFaceSlot* Prior = FindFace(Settings.Mesh, Settings.Slot))
    {
        if (!Saved.Source) Saved.Source = Prior->Source;
        if (Saved.BackendMaterials.IsEmpty()) Saved.BackendMaterials = Prior->BackendMaterials;
    }
    if (!ApplyFaceSlot(Saved, OutError))
    {
        return false;
    }
    if (auto* Existing = FaceSlots.FindByPredicate([&Settings](const FNPRFaceSlot& S)
        { return S.Mesh == Settings.Mesh && S.Slot == Settings.Slot; }))
    {
        *Existing = Saved;
    }
    else
    {
        FaceSlots.Add(Saved);
    }
#if WITH_EDITOR
    bHadFaceConfiguration = true;
#endif
    return true;
}

bool UNPRStyleBindingComponent::ApplyConfiguredFace(FString& OutError)
{
    for (FNPRFaceSlot& S : FaceSlots)
    {
        if (!ApplyFaceSlot(S, OutError))
        {
            return false;
        }
    }
    return true;
}

bool UNPRStyleBindingComponent::ApplyFaceSlot(FNPRFaceSlot& S, FString& OutError)
{
    OutError.Reset();
    UMeshComponent* Mesh = S.Mesh;
    if (!IsValid(Mesh) || Mesh->GetOwner() != GetOwner() || S.Slot < 0 || S.Slot >= Mesh->GetNumMaterials()
        || S.HeadFrame.ContainsNaN() || !S.HeadFrame.IsRotationNormalized()
        || S.FallbackLight.ContainsNaN() || S.FallbackLight.IsNearlyZero()
        || !StaticEnum<ENPRFaceDebugView>()->IsValidEnumValue(int64(S.DebugView)))
    {
        OutError = TEXT("请选择同一角色的有效 Face 槽、头部坐标和备用光向。");
        return false;
    }

    if (Mesh == BoundMesh && ActiveMaterials.Contains(S.Slot))
    {
        OutError = TEXT("此槽已有其他表面效果绑定。请保留现有材质，或选择单独的 Face 槽。");
        return false;
    }

    const int32 ActiveIndex = ActiveFaceSlots.IndexOfByPredicate([&S](const FNPRActiveFaceSlot& A)
        { return A.Settings.Mesh == S.Mesh && A.Settings.Slot == S.Slot; });
    const auto* Previous = ActiveFaceSlots.IsValidIndex(ActiveIndex) ? &ActiveFaceSlots[ActiveIndex] : nullptr;
    UMaterialInterface* Current = Mesh->GetMaterial(S.Slot);
    UMaterialInterface* Original = Previous ? Previous->Original.Get() : Current;
    if ((Previous && Previous->Instance != Current) || (S.Source && S.Source != Original))
    {
        OutError = TEXT("Face 槽材质已被其他操作替换。");
        return false;
    }

    FNPRFaceParameters Parameters;
    if (!(S.Profile ? S.Profile->ResolveFaceParameters(S.Overrides, Parameters, OutError)
        : S.Overrides.Resolve(FNPRFaceParameters{}, Parameters, OutError)))
    {
        return false;
    }

    // The skeletal vertex factory has four UV interpolators. Disable only inputs that
    // require a higher channel, and leave the serialized artistic values intact.
    bool bUnsupportedUV = false;
    if (Parameters.TextureUVChannel > 3)
    {
        bUnsupportedUV = Parameters.bEnableTexture || (Parameters.bEnableNormal && Parameters.CustomNormal)
            || (Parameters.bEnableSingle && Parameters.SingleContract == ENPRFaceSingleContract::AngleThreshold)
            || (Parameters.bEnableSkin && (Parameters.ThicknessMap || Parameters.SkinMask));
        Parameters.bEnableTexture = false;
        Parameters.CustomNormal = nullptr;
        Parameters.SingleLeft = nullptr;
        Parameters.SingleRight = nullptr;
        Parameters.ThicknessMap = nullptr;
        Parameters.SkinMask = nullptr;
    }
    if (Parameters.SingleDistance && Parameters.SingleDistance->Grid.UVChannel > 3)
    {
        bUnsupportedUV |= Parameters.bEnableSingle;
        Parameters.SingleDistance = nullptr;
    }
    if (Parameters.MultiAtlas && Parameters.MultiAtlas->Grid.UVChannel > 3)
    {
        bUnsupportedUV |= Parameters.bEnableMulti;
        Parameters.MultiAtlas = nullptr;
    }
    if (bUnsupportedUV)
    {
        OutError = TEXT("Face 当前材质支持 UV0–3，超出通道的输入已回退。");
    }

    if (!HasFaceContribution(Parameters) && S.DebugView == ENPRFaceDebugView::Beauty)
    {
        if (Previous)
        {
            Mesh->SetMaterial(S.Slot, Previous->Original);
            ActiveFaceSlots.RemoveAt(ActiveIndex);
            if (!ActiveFaceSlots.ContainsByPredicate([Mesh](const auto& Slot) { return Slot.Settings.Mesh == Mesh; }))
                RemoveTickPrerequisiteComponent(Mesh);
        }
        SetComponentTickEnabled(!PreEyeMaterials.IsEmpty() || !ActiveFaceSlots.IsEmpty());
        return true;
    }

    constexpr const TCHAR* Names[] = {TEXT("M_NPRFaceDirectional"), TEXT("M_NPRFaceBurley"), TEXT("M_NPRFaceNative")};
    if (S.BackendMaterials.Num() != UE_ARRAY_COUNT(Names))
    {
        S.BackendMaterials.SetNum(UE_ARRAY_COUNT(Names));
    }
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Names); ++Index)
    {
        if (!IsValid(S.BackendMaterials[Index]))
        {
            const FString Path = FString::Printf(TEXT("/PrincipledNPR/Face/%s.%s"), Names[Index], Names[Index]);
            S.BackendMaterials[Index] = LoadObject<UMaterialInterface>(nullptr, *Path);
        }
    }

    const IConsoleVariable* ScatterScale = IConsoleManager::Get().FindConsoleVariable(TEXT("r.SSS.Scale"));
    const UWorld* World = Mesh->GetWorld();
    const bool bCanDiffuse = Substrate::IsSubstrateEnabled()
        && (!ScatterScale || ScatterScale->GetFloat() > 0.f)
        && World && World->GetFeatureLevel() >= ERHIFeatureLevel::SM6;
    const bool bNativeNeedsAdaptive = Parameters.SkinMode == ENPRFaceSkinMode::Native && bCanDiffuse
        && Substrate::IsSubstrateBlendableGBufferEnabled(GetFeatureLevelShaderPlatform(World->GetFeatureLevel()));
    const int32 Desired = int32(Parameters.SkinMode);
    const bool bFallbackWrap = Desired != 0
        && (!IsValid(S.BackendMaterials[Desired]) || !bCanDiffuse || bNativeNeedsAdaptive);
    S.Material = S.BackendMaterials[bFallbackWrap ? 0 : Desired];
    float Present = 0.f;
    if (!IsValid(S.Material) || !S.Material->GetScalarParameterValue(FMaterialParameterInfo(Pin(TEXT("NormalWeight"))), Present))
    {
        OutError = TEXT("无法加载 Face 方向光材质，或材质缺少 Face 输入。");
        return false;
    }

    S.Source = Original;
    FNPRActiveFaceSlot New;
    New.Settings = S;
    New.Parameters = Parameters;
    New.Original = Original;
    New.Instance = Previous && Previous->Instance->Parent == S.Material
        ? Previous->Instance.Get() : UMaterialInstanceDynamic::Create(S.Material, this);
    if (!New.Instance)
    {
        OutError = TEXT("无法创建 Face 动态材质。");
        return false;
    }
    New.Instance->SetFlags(RF_Transient);
    SetFaceStyle(New);
    RefreshFaceFrame(New);
    Mesh->SetMaterial(S.Slot, New.Instance);
    if (Previous)
    {
        ActiveFaceSlots[ActiveIndex] = MoveTemp(New);
    }
    else
    {
        ActiveFaceSlots.Add(MoveTemp(New));
    }
    SetComponentTickEnabled(true);
    AddTickPrerequisiteComponent(Mesh);
    if (Parameters.bEnableSkin && bFallbackWrap)
    {
        if (!OutError.IsEmpty()) OutError += TEXT(" ");
        OutError += bNativeNeedsAdaptive
            ? TEXT("原生逐像素扩散需要 Adaptive GBuffer。当前使用 Wrap Diffuse 回退。")
            : TEXT("当前方向光材质使用 Wrap Diffuse 回退。");
    }
    if (!S.HeadSocketOrBone.IsNone() && !Mesh->DoesSocketExist(S.HeadSocketOrBone))
    {
        if (!OutError.IsEmpty()) OutError += TEXT(" ");
        OutError += TEXT("找不到所选骨骼或插槽，正在使用网格坐标。");
    }
    return true;
}

void UNPRStyleBindingComponent::TickFace()
{
    for (const auto& Face : ActiveFaceSlots)
    {
        const FNPRFaceSlot& S = Face.Settings;
        if (IsValid(S.Mesh) && S.Mesh->GetMaterial(S.Slot) == Face.Instance)
        {
            RefreshFaceFrame(Face);
        }
    }
}

void UNPRStyleBindingComponent::RestoreFace()
{
    for (const auto& Face : ActiveFaceSlots)
    {
        const FNPRFaceSlot& S = Face.Settings;
        if (IsValid(S.Mesh) && S.Mesh->GetMaterial(S.Slot) == Face.Instance)
        {
            S.Mesh->SetMaterial(S.Slot, Face.Original);
        }
    }
    for (const auto& Face : ActiveFaceSlots)
    {
        if (IsValid(Face.Settings.Mesh)) RemoveTickPrerequisiteComponent(Face.Settings.Mesh);
    }
    ActiveFaceSlots.Reset();
#if WITH_EDITOR
    SuspendedFaceSaveSlots.Reset();
#endif
}
