#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Components/SceneCaptureComponent2D.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MaterialShared.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "NPRHairMaterialBuilder.h"
#include "NPRHairParameters.h"
#include "NPRRimMaterialBuilder.h"
#include "PreviewScene.h"
#include "RenderingThread.h"
#include "RHICommandList.h"
#include "ShaderCompiler.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
constexpr int32 HairProbeSize = 256;
const FLinearColor SourceColor(.2f, .25f, .3f);

UTexture2D* MakeTexture(FLinearColor Color, bool bGradient = false)
{
    constexpr int32 Side = 64;
    TArray<FColor> Pixels;
    Pixels.Reserve(Side * Side);
    for (int32 Y = 0; Y < Side; ++Y)
    {
        for (int32 X = 0; X < Side; ++X)
        {
            const float U = (X + .5f) / Side, V = (Y + .5f) / Side;
            Pixels.Add((bGradient ? FLinearColor(.1f + .8f * U * U, .1f + .7f * V, .2f, 1) : Color).ToFColorSRGB());
        }
    }
    auto* Texture = UTexture2D::CreateTransient(Side, Side, PF_B8G8R8A8, NAME_None,
        MakeArrayView(reinterpret_cast<const uint8*>(Pixels.GetData()), Pixels.Num() * sizeof(FColor)));
    Texture->NeverStream = true;
    Texture->SRGB = true;
    Texture->UpdateResource();
    return Texture;
}

UMaterial* MakeMaterial(EMaterialShadingModel Model, EBlendMode Blend = BLEND_Opaque)
{
    auto* Material = NewObject<UMaterial>();
    Material->BlendMode = Blend;
    Material->SetShadingModel(Model);
    auto* Color = NewObject<UMaterialExpressionConstant3Vector>(Material);
    Color->Constant = SourceColor;
    Color->Material = Material;
    Material->GetExpressionCollection().AddExpression(Color);
    auto* Editor = Material->GetEditorOnlyData();
    FExpressionInput& Target = Model == MSM_Unlit ? static_cast<FExpressionInput&>(Editor->EmissiveColor)
        : static_cast<FExpressionInput&>(Editor->BaseColor);
    Target.Connect(0, Color);
    Material->PostEditChange();
    Material->EnsureIsComplete();
    return Material;
}

float Difference(const FLinearColor& A, const FLinearColor& B)
{
    return FMath::Max3(FMath::Abs(A.R-B.R), FMath::Abs(A.G-B.G), FMath::Abs(A.B-B.B));
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNPRHairTextureRenderTest, "NPR.Hair.TextureGPU",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)

bool FNPRHairTextureRenderTest::RunTest(const FString&)
{
    FString Error;
    TStrongObjectPtr<UMaterial> Original(MakeMaterial(MSM_Unlit));
    TStrongObjectPtr<UMaterial> LitSource(MakeMaterial(MSM_DefaultLit));
    TStrongObjectPtr<UMaterialInstanceConstant> Derived(NPRHairMaterialBuilder::Build(Original.Get(), Error));
    if (!TestNotNull(*Error, Derived.Get())) return false;
    TStrongObjectPtr<UMaterialInstanceConstant> Lit(NPRHairMaterialBuilder::Build(LitSource.Get(), Error));
    if (!TestNotNull(*Error, Lit.Get())) return false;
    TStrongObjectPtr<UMaterialInstanceDynamic> MID(UMaterialInstanceDynamic::Create(Derived.Get(), GetTransientPackage()));
    TStrongObjectPtr<UMaterialInstanceDynamic> LitMID(UMaterialInstanceDynamic::Create(Lit.Get(), GetTransientPackage()));
    TestFalse(TEXT("Source material is unchanged"), FNPRHairParameters::Supports(Original.Get()));
    auto* Toon = LoadObject<UMaterialInterface>(nullptr, TEXT("/PrincipledNPR/Surface/M_NPRSurface_Toon.M_NPRSurface_Toon"));
    if (Toon)
    {
        TStrongObjectPtr<UMaterialInstanceConstant> Rim(NPRRimMaterialBuilder::Build(Toon, ENPRRimShadingModel::KeepOriginal, Error));
        if (!TestNotNull(*Error, Rim.Get())) return false;
        TStrongObjectPtr<UMaterialInstanceConstant> MatCap(NPRMatCapMaterialBuilder::Build(Rim.Get(), Error));
        if (!TestNotNull(*Error, MatCap.Get())) return false;
        TStrongObjectPtr<UMaterialInstanceConstant> Combined(NPRHairMaterialBuilder::Build(MatCap.Get(), Error));
        float Value = 0;
        TestTrue(TEXT("Derived Toon retains Rim and MatCap controls"),
            Combined && FNPRMatCapParameters::IsSupported(Combined.Get()) &&
            Combined->GetScalarParameterValue(FHashedMaterialParameterInfo(NPRRimContract::IntensityMaterialName), Value));
    }

    FPreviewScene Scene(FPreviewScene::ConstructionValues().SetCreatePhysicsScene(false).SetTransactional(false));
    auto* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
    auto* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    if (!TestTrue(TEXT("Test geometry loaded"), Plane && Sphere)) return false;
    auto* Mesh = NewObject<UStaticMeshComponent>();
    Mesh->SetStaticMesh(Plane);
    Scene.AddComponent(Mesh, FTransform(FRotationMatrix::MakeFromZ(-FVector::ForwardVector).Rotator()));
    auto* Capture = NewObject<USceneCaptureComponent2D>();
    Capture->ProjectionType = ECameraProjectionMode::Orthographic;
    Capture->OrthoWidth = 140;
    Capture->CaptureSource = SCS_SceneColorHDR;
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    Capture->ShowFlags.SetTemporalAA(false);
    Capture->ShowFlags.SetBloom(false);
    Capture->ShowFlags.SetGlobalIllumination(false);
    Capture->PostProcessSettings.bOverride_AutoExposureMethod = true;
    Capture->PostProcessSettings.AutoExposureMethod = AEM_Manual;
    Capture->PostProcessSettings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
    Capture->PostProcessSettings.AutoExposureApplyPhysicalCameraExposure = false;
    auto* RT = NewObject<UTextureRenderTarget2D>();
    RT->RenderTargetFormat = RTF_RGBA16f;
    RT->InitAutoFormat(HairProbeSize, HairProbeSize);
    RT->UpdateResourceImmediate(true);
    Capture->TextureTarget = RT;
    Scene.AddComponent(Capture, FTransform(FRotator::ZeroRotator, FVector(-200, 0, 0)));
    if (GShaderCompilingManager) GShaderCompilingManager->FinishAllCompilation();

    const auto Output = FPaths::ProjectSavedDir() / TEXT("NPR/Hair/Texture");
    IFileManager::Get().MakeDirectory(*Output, true);
    auto Frame = [&](const TCHAR* Name, UMaterialInterface* Material)
    {
        if (Material) Mesh->SetMaterial(0, Material);
        Scene.GetWorld()->SendAllEndOfFrameUpdates();
        Capture->CaptureScene();
        FlushRenderingCommands();
        TArray<FLinearColor> Pixels;
        if (!TestTrue(TEXT("Linear GPU readback"),
            RT->GameThread_GetRenderTargetResource()->ReadLinearColorPixels(Pixels, FReadSurfaceDataFlags(RCM_MinMax)) &&
            Pixels.Num() == HairProbeSize * HairProbeSize))
        {
            Pixels.Init(FLinearColor::Black, HairProbeSize * HairProbeSize);
        }
        TArray<FColor> Preview;
        for (const auto& P : Pixels) Preview.Add(P.CopyWithNewOpacity(1).ToFColorSRGB());
        TArray64<uint8> PNG;
        FImageUtils::PNGCompressImageArray(HairProbeSize, HairProbeSize, Preview, PNG);
        TestTrue(TEXT("Capture saved"), FFileHelper::SaveArrayToFile(PNG, *(Output / (FString(Name) + TEXT(".png")))));
        return Pixels;
    };

    const int32 Center = HairProbeSize * (HairProbeSize / 2) + HairProbeSize / 2;
    TStrongObjectPtr<UTexture2D> Red(MakeTexture(FLinearColor(.4f,0,0,1)));
    TStrongObjectPtr<UTexture2D> Green(MakeTexture(FLinearColor(0,.4f,0,1)));
    TStrongObjectPtr<UTexture2D> Gradient(MakeTexture(FLinearColor::White, true));
    FNPRHairParameters Config;
    Config.FirstHighlight.Texture = Red.Get();
    Config.FirstHighlight.Strength = .5f;
    Config.SecondHighlight.Texture = Green.Get();
    Config.SecondHighlight.Strength = .5f;
    const auto Apply = [&](UMaterialInstanceDynamic* To)
    {
        return TestTrue(*Error, Config.Apply(*To, Error));
    };
    TStrongObjectPtr<UMaterialInstanceDynamic> OriginalMID(UMaterialInstanceDynamic::Create(Original.Get(), GetTransientPackage()));
    const auto Base = Frame(TEXT("Original"), OriginalMID.Get());
    TestTrue(TEXT("Original source color compiled before comparison"), Difference(Base[Center], SourceColor) < .012f);
    if (!Apply(MID.Get())) return false;
    const auto Disabled = Frame(TEXT("Disabled"), MID.Get());
    TestTrue(TEXT("Disabled Hair preserves the source pixels"), Difference(Disabled[Center], Base[Center]) < .01f);

    Config.bEnabled = true;
    if (!Apply(MID.Get())) return false;
    const auto Layers = Frame(TEXT("TwoLayers"), MID.Get());
    TestTrue(TEXT("Two independently tinted layers add in linear RGB"),
        Difference(Layers[Center] - Base[Center], FLinearColor(.2f,.2f,0)) < .018f);

    Config.HighlightMask = NPRHairMaterial::DefaultTexture(false);
    if (!Apply(MID.Get())) return false;
    TestTrue(TEXT("Black shared mask removes the high gloss layers"),
        Difference(Frame(TEXT("Masked"), MID.Get())[Center], Base[Center]) < .012f);
    Config.HighlightMask = nullptr;
    Config.HighlightRamp = NPRHairMaterial::DefaultTexture(false);
    Config.ViewInfluence = 1;
    if (!Apply(MID.Get())) return false;
    TestTrue(TEXT("View-controlled black ramp removes additive highlights"),
        Difference(Frame(TEXT("Ramp"), MID.Get())[Center], Base[Center]) < .012f);

    Config.ViewInfluence = 0;
    Config.HighlightRamp = nullptr;
    Config.FirstHighlight.Strength = Config.SecondHighlight.Strength = 0;
    Config.RootTint = FLinearColor(1,.25f,.25f);
    Config.TipTint = FLinearColor(.25f,1,1);
    Mesh->SetStaticMesh(Sphere);
    Mesh->SetRelativeRotation(FRotator::ZeroRotator);
    if (!Apply(MID.Get())) return false;
    const auto Roots = Frame(TEXT("RootTip"), MID.Get());
    Config.bReverseRoot = true;
    if (!Apply(MID.Get())) return false;
    const auto Reverse = Frame(TEXT("RootTipReverse"), MID.Get());
    const int32 Edge = HairProbeSize * 72 + HairProbeSize / 2;
    TestTrue(TEXT("Root-to-tip inversion changes the visible vertex region"),
        Difference(Roots[Edge], Reverse[Edge]) > .035f);

    Config.RootTint = Config.TipTint = FLinearColor::White;
    Config.FirstHighlight.Texture = Gradient.Get();
    Config.FirstHighlight.Strength = .7f;
    if (!Apply(MID.Get())) return false;
    const auto UV0 = Frame(TEXT("UVBefore"), MID.Get());
    Config.FirstHighlight.Offset = FVector2D(.30,.10);
    Config.FirstHighlight.Rotation = 25;
    if (!Apply(MID.Get())) return false;
    const auto UV1 = Frame(TEXT("UVAfter"), MID.Get());
    TestTrue(TEXT("UV transform shifts the authored artwork"), Difference(UV0[Center], UV1[Center]) > .025f);
    Config.FirstHighlight.Blend = ENPRHairBlend::Replace;
    if (!Apply(MID.Get())) return false;
    const auto Replace = Frame(TEXT("Replace"), MID.Get());
    Config.FirstHighlight.Blend = ENPRHairBlend::Screen;
    if (!Apply(MID.Get())) return false;
    TestTrue(TEXT("Replace and Screen yield distinct results"),
        Difference(Frame(TEXT("Screen"), MID.Get())[Center], Replace[Center]) > .04f);

    Scene.SetLightBrightness(0);
    Config.FirstHighlight.Texture = Red.Get();
    Config.FirstHighlight.Blend = ENPRHairBlend::Add;
    Config.LightInfluence = 1;
    if (!Apply(LitMID.Get())) return false;
    const auto NoLight = Frame(TEXT("LitInDark"), LitMID.Get());
    Config.LightInfluence = 0;
    if (!Apply(LitMID.Get())) return false;
    const auto Emissive = Frame(TEXT("EmissiveInDark"), LitMID.Get());
    TestTrue(TEXT("Low light influence keeps artwork readable without a direct light"),
        Emissive[Center].R - NoLight[Center].R > .12f);
    auto* Reference = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/EndfieldRender/Character/Qianyu/SKM_Chen.SKM_Chen"));
    if (!TestNotNull(TEXT("Chen Qianyu reference mesh is available"), Reference)) return false;
    auto* Character = NewObject<USkeletalMeshComponent>();
    Character->SetSkeletalMeshAsset(Reference);
    Scene.AddComponent(Character, FTransform::Identity);
    const int32 HairSlot = Character->GetMaterialIndex(TEXT("M_actor_chen_hair_01_001"));
    const int32 ShadowSlot = Character->GetMaterialIndex(TEXT("M_hairshadow_common_03_001"));
    if (!TestTrue(TEXT("Reference head, Hair and shadow slots found"),
        Character->GetBoneIndex(TEXT("Bip001_Head")) != INDEX_NONE && HairSlot >= 0 && ShadowSlot >= 0)) return false;
    auto* HairSource = Character->GetMaterial(HairSlot);
    auto* ShadowSource = Character->GetMaterial(ShadowSlot);
    TStrongObjectPtr<UMaterialInstanceConstant> RefDerived(NPRHairMaterialBuilder::Build(HairSource, Error));
    if (!TestNotNull(*Error, RefDerived.Get())) return false;
    TStrongObjectPtr<UMaterialInstanceDynamic> RefMID(UMaterialInstanceDynamic::Create(RefDerived.Get(), GetTransientPackage()));
    Mesh->SetVisibility(false);
    Scene.SetLightBrightness(3.f);
    Capture->OrthoWidth = 61;
    const FVector Head = Character->GetBoneLocation(TEXT("Bip001_Head")) + FVector(0, 0, 5);
    Capture->SetWorldLocationAndRotation(Head + FVector(0, 120, 0), FRotator(0, -90, 0));
    if (GShaderCompilingManager) GShaderCompilingManager->FinishAllCompilation();
    const auto RefBefore = Frame(TEXT("ChenQianyuOriginal"), nullptr);
    Config = FNPRHairParameters();
    Config.bEnabled = true;
    Config.TipTint = FLinearColor(.66f, .79f, 1.25f);
    Config.FirstHighlight.Texture = Gradient.Get();
    Config.FirstHighlight.Color = FLinearColor(.35f, .52f, .8f);
    Config.FirstHighlight.Strength = .20f;
    if (!Apply(RefMID.Get())) return false;
    Character->SetMaterial(HairSlot, RefMID.Get());
    const auto RefAfter = Frame(TEXT("ChenQianyuHairTexture"), nullptr);
    int32 ChangedPixels = 0;
    for (int32 Index = 0; Index < RefBefore.Num(); ++Index)
    {
        ChangedPixels += Difference(RefBefore[Index], RefAfter[Index]) > .025f ? 1 : 0;
    }
    TestTrue(TEXT("The reference character changes visibly while leaving its shadow material alone"),
        ChangedPixels > 300 && Character->GetMaterial(ShadowSlot) == ShadowSource);
    const FString Metrics = FString::Printf(TEXT("{\n  \"disabledError\": %.6f,\n  \"layerDeltaR\": %.6f,\n  \"layerDeltaG\": %.6f,\n  \"transformDelta\": %.6f,\n  \"emissiveDarkDeltaR\": %.6f,\n  \"characterChangedPixels\": %d\n}\n"),
        Difference(Disabled[Center], Base[Center]), Layers[Center].R-Base[Center].R, Layers[Center].G-Base[Center].G,
        Difference(UV0[Center], UV1[Center]), Emissive[Center].R-NoLight[Center].R, ChangedPixels);
    return TestTrue(TEXT("GPU metrics saved"), FFileHelper::SaveStringToFile(Metrics, *(Output / TEXT("Metrics.json"))));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNPRHairKajiyaRenderTest, "NPR.Hair.KajiyaGPU",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)

bool FNPRHairKajiyaRenderTest::RunTest(const FString&)
{
    FString Error;
    TStrongObjectPtr<UMaterial> Source(MakeMaterial(MSM_Unlit));
    TStrongObjectPtr<UMaterialInstanceConstant> Derived(
        NPRHairMaterialBuilder::Build(Source.Get(), Error, ENPRHairModel::KajiyaKay));
    if (!TestNotNull(*Error, Derived.Get())) return false;
    TStrongObjectPtr<UMaterialInstanceDynamic> MID(UMaterialInstanceDynamic::Create(Derived.Get(), GetTransientPackage()));
    TestTrue(TEXT("Kajiya–Kay compiles a model-specific backend"),
        FNPRHairParameters::SupportsModel(MID.Get(), ENPRHairModel::KajiyaKay) &&
        !FNPRHairParameters::SupportsModel(MID.Get(), ENPRHairModel::Texture));
    FNPRHairParameters Config;
    Config.Model = ENPRHairModel::KajiyaKay;
    Config.bEnabled = true;
    auto& Main = Config.KajiyaKay.Layers[0];
    auto& Second = Config.KajiyaKay.Layers[1];
    Main.Shift = -20.f;
    Main.Width = 10.f;
    Main.Color = FLinearColor::Red;
    Main.Gain = .45f;
    Second.Shift = 18.f;
    Second.Width = 9.f;
    Second.Color = FLinearColor::Green;
    Second.Gain = .40f;
    Second.Profile = ENPRHairBandProfile::Cosine;

    FPreviewScene Scene(FPreviewScene::ConstructionValues().SetCreatePhysicsScene(false).SetTransactional(false));
    auto* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    if (!TestNotNull(TEXT("GPU probe sphere"), Sphere)) return false;
    auto* Mesh = NewObject<UStaticMeshComponent>();
    Mesh->SetStaticMesh(Sphere);
    Mesh->SetMaterial(0, MID.Get());
    Scene.AddComponent(Mesh, FTransform::Identity);
    Scene.DirectionalLight->SetAtmosphereSunLight(true);
    Scene.DirectionalLight->SetAtmosphereSunLightIndex(0);
    Scene.SetLightDirection(FRotator(0, 20, 0));
    auto* Atmosphere = NewObject<USkyAtmosphereComponent>();
    Scene.AddComponent(Atmosphere, FTransform::Identity);

    auto* Camera = NewObject<USceneCaptureComponent2D>();
    Camera->CaptureSource = SCS_SceneColorHDR;
    Camera->ProjectionType = ECameraProjectionMode::Perspective;
    Camera->FOVAngle = 36;
    Camera->bCaptureEveryFrame = false;
    Camera->bCaptureOnMovement = false;
    Camera->ShowFlags.SetTemporalAA(false);
    Camera->ShowFlags.SetBloom(false);
    Camera->ShowFlags.SetGlobalIllumination(false);
    Camera->PostProcessSettings.bOverride_AutoExposureMethod = true;
    Camera->PostProcessSettings.AutoExposureMethod = AEM_Manual;
    Camera->PostProcessSettings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
    Camera->PostProcessSettings.AutoExposureApplyPhysicalCameraExposure = false;
    auto* RT = NewObject<UTextureRenderTarget2D>();
    RT->RenderTargetFormat = RTF_RGBA16f;
    RT->InitAutoFormat(HairProbeSize, HairProbeSize);
    RT->UpdateResourceImmediate(true);
    Camera->TextureTarget = RT;
    Scene.AddComponent(Camera, FTransform(FRotator::ZeroRotator, FVector(-220, 0, 0)));
    if (GShaderCompilingManager) GShaderCompilingManager->FinishAllCompilation();

    const auto Directory = FPaths::ProjectSavedDir() / TEXT("NPR/Hair/Kajiya");
    IFileManager::Get().MakeDirectory(*Directory, true);
    auto Capture = [&](const TCHAR* Name)
    {
        const bool bApplied = Config.Apply(*MID, Error);
        TestTrue(*Error, bApplied);
        Scene.GetWorld()->SendAllEndOfFrameUpdates();
        Camera->CaptureScene();
        FlushRenderingCommands();
        TArray<FLinearColor> Pixels;
        if (!TestTrue(TEXT("Kajiya–Kay linear GPU readback"), RT->GameThread_GetRenderTargetResource()
            ->ReadLinearColorPixels(Pixels, FReadSurfaceDataFlags(RCM_MinMax)) && Pixels.Num() == HairProbeSize * HairProbeSize))
        {
            Pixels.Init(FLinearColor::Black, HairProbeSize * HairProbeSize);
        }
        TArray<FColor> Preview;
        for (const auto& Pixel : Pixels) Preview.Add(Pixel.CopyWithNewOpacity(1).ToFColorSRGB());
        TArray64<uint8> PNG;
        FImageUtils::PNGCompressImageArray(HairProbeSize, HairProbeSize, Preview, PNG);
        TestTrue(TEXT("Kajiya image saved"), FFileHelper::SaveArrayToFile(PNG, *(Directory / (FString(Name) + TEXT(".png")))));
        return Pixels;
    };

    const auto MeanChange = [](const TArray<FLinearColor>& Before, const TArray<FLinearColor>& After)
    {
        double Total = 0;
        int32 Count = 0;
        for (int32 Y = 66; Y < 190; ++Y)
        {
            for (int32 X = 66; X < 190; ++X)
            {
                const int32 I = Y * HairProbeSize + X;
                Total += Difference(Before[I], After[I]);
                ++Count;
            }
        }
        return Total / Count;
    };
    const auto Peak = [](const TArray<FLinearColor>& Before, const TArray<FLinearColor>& After, bool bRed)
    {
        float Max = 0;
        for (int32 Y = 66; Y < 190; ++Y)
        {
            for (int32 X = 49; X < 207; ++X)
            {
                const int32 I = Y * HairProbeSize + X;
                const auto Delta = After[I] - Before[I];
                Max = FMath::Max(Max, bRed ? Delta.R : Delta.G);
            }
        }
        return Max;
    };

    Main.bEnabled = Second.bEnabled = false;
    const auto Off = Capture(TEXT("NoLayers"));
    Main.bEnabled = true;
    const auto FirstImage = Capture(TEXT("PrimaryBand"));
    Main.Width = 3.f;
    const auto Narrow = Capture(TEXT("NarrowPrimaryBand"));
    Main.Width = 10.f;
    const double WidthDelta = MeanChange(FirstImage, Narrow);
    TestTrue(TEXT("Reducing half width narrows a band without removing its peak"),
        WidthDelta > .02 && Peak(Off, Narrow, true) > .35f);

    Second.bEnabled = true;
    const auto Two = Capture(TEXT("TwoBands"));
    TestTrue(TEXT("Primary and secondary layers independently add their configured colors"),
        Peak(Off, FirstImage, true) > .36f && Peak(Off, FirstImage, false) < .02f &&
        Peak(FirstImage, Two, false) > .32f && Peak(FirstImage, Two, true) < .02f);

    Second.Mask = NPRHairMaterial::DefaultTexture(false);
    const auto Masked = Capture(TEXT("SecondaryMasked"));
    TestTrue(TEXT("One layer mask removes only that layer"), MeanChange(FirstImage, Masked) < .002);
    Second.Mask = nullptr;
    Main.Ramp = NPRHairMaterial::DefaultTexture(false);
    const auto Ramp = Capture(TEXT("PrimaryRampBlack"));
    TestTrue(TEXT("Each layer can use a different angular ramp"),
        Peak(Off, Ramp, true) < .02f && Peak(Off, Ramp, false) > .32f);
    Main.Ramp = nullptr;
    TStrongObjectPtr<UTexture2D> Noise(MakeTexture(FLinearColor(.93f, .93f, .93f)));
    Main.NoiseMap = Noise.Get();
    Main.NoiseAngle = 21.f;
    const auto NoiseImage = Capture(TEXT("DirectionNoise"));
    TestTrue(TEXT("Noise angles visibly move a band"), MeanChange(Two, NoiseImage) > .018);
    Main.NoiseMap = nullptr;

    Scene.SetLightDirection(FRotator(0, -55, 0));
    const auto Relit = Capture(TEXT("SunTurned"));
    const double KeyDelta = MeanChange(Two, Relit);
    TestTrue(TEXT("Rotating the Atmosphere Sun Light moves directional highlights"), KeyDelta > .026);
    Config.KajiyaKay.LightInfluence = 0.f;
    const auto NoKey = Capture(TEXT("ViewOnly"));
    Scene.SetLightDirection(FRotator(0, 70, 0));
    const auto NoKeyTurned = Capture(TEXT("ViewOnlySunTurned"));
    const double NoKeyDelta = MeanChange(NoKey, NoKeyTurned);
    TestTrue(TEXT("Zero light influence ignores directional light rotation"), NoKeyDelta < .002);
    Config.KajiyaKay.ViewOffset = 24.f;
    const auto ShiftedView = Capture(TEXT("ViewOffset"));
    TestTrue(TEXT("Artistic view offset moves bands on the same geometry"), MeanChange(NoKeyTurned, ShiftedView) > .024);

    Config.KajiyaKay.Layers.AddDefaulted(2);
    Config.KajiyaKay.Layers[2].Color = FLinearColor::Blue;
    Config.KajiyaKay.Layers[2].Gain = .3f;
    Config.KajiyaKay.Layers[3].Color = FLinearColor(.35f, .2f, .2f);
    Config.KajiyaKay.Layers[3].Gain = .25f;
    const auto Four = Capture(TEXT("FourBands"));
    TestTrue(TEXT("Four active layers accumulate on the same material"), MeanChange(Four, ShiftedView) > .038);
    Config.KajiyaKay.Layers.AddDefaulted();
    TestFalse(TEXT("A fifth layer is rejected before writing the MID"), Config.Apply(*MID, Error));

    auto* Reference = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/EndfieldRender/Character/Qianyu/SKM_Chen.SKM_Chen"));
    if (!TestNotNull(TEXT("Chen Qianyu reference mesh"), Reference)) return false;
    auto* Character = NewObject<USkeletalMeshComponent>();
    Character->SetSkeletalMeshAsset(Reference);
    Scene.AddComponent(Character, FTransform::Identity);
    const int32 HairSlot = Character->GetMaterialIndex(TEXT("M_actor_chen_hair_01_001"));
    const int32 ShadowSlot = Character->GetMaterialIndex(TEXT("M_hairshadow_common_03_001"));
    if (!TestTrue(TEXT("Reference hair slot and independent hair shadow are present"), HairSlot >= 0 && ShadowSlot >= 0))
        return false;
    const auto* ShadowMaterial = Character->GetMaterial(ShadowSlot);
    TStrongObjectPtr<UMaterialInstanceConstant> CharMaterial(
        NPRHairMaterialBuilder::Build(Character->GetMaterial(HairSlot), Error, ENPRHairModel::KajiyaKay));
    if (!TestNotNull(*Error, CharMaterial.Get())) return false;
    TStrongObjectPtr<UMaterialInstanceDynamic> CharMID(UMaterialInstanceDynamic::Create(CharMaterial.Get(), GetTransientPackage()));
    Character->SetMaterial(HairSlot, CharMID.Get());
    Mesh->SetVisibility(false);
    Camera->ProjectionType = ECameraProjectionMode::Orthographic;
    Camera->OrthoWidth = 63.f;
    const FVector Head = Character->GetBoneLocation(TEXT("Bip001_Head")) + FVector(0, 0, 5);
    Camera->SetWorldLocationAndRotation(Head + FVector(0, 120, 0), FRotator(0, -90, 0));
    Scene.SetLightDirection(FRotator(-28, -70, 0));
    Config = FNPRHairParameters();
    Config.Model = ENPRHairModel::KajiyaKay;
    if (!TestTrue(TEXT("Reference frame has the original Hair contribution"), Config.Apply(*CharMID, Error))) return false;
    const auto CharacterOff = Capture(TEXT("ChenQianyuOriginal"));
    Config.bEnabled = true;
    Config.KajiyaKay.Layers[0].Color = FLinearColor(.45f, .62f, 1.f);
    Config.KajiyaKay.Layers[1].Color = FLinearColor(.9f, .51f, .25f);
    if (!TestTrue(TEXT("Directional layers apply to the reference hair"), Config.Apply(*CharMID, Error))) return false;
    const auto CharacterOn = Capture(TEXT("ChenQianyuKajiya"));
    int32 CharacterPixels = 0;
    for (int32 Index = 0; Index < CharacterOff.Num(); ++Index)
    {
        CharacterPixels += Difference(CharacterOff[Index], CharacterOn[Index]) > .03f ? 1 : 0;
    }
    TestTrue(TEXT("Reference highlights affect the hair while its shadow slot stays intact"),
        CharacterPixels > 180 && Character->GetMaterial(ShadowSlot) == ShadowMaterial);

    const FString Metrics = FString::Printf(TEXT("{\n  \"peakPrimary\": %.6f,\n  \"peakSecondary\": %.6f,\n  \"sunRotationMeanDelta\": %.6f,\n  \"viewOnlySunRotationMeanDelta\": %.6f,\n  \"viewOffsetMeanDelta\": %.6f,\n  \"fourLayersMeanDelta\": %.6f,\n  \"widthMeanDelta\": %.6f,\n  \"characterChangedPixels\": %d\n}\n"),
        Peak(Off, FirstImage, true), Peak(FirstImage, Two, false), KeyDelta, NoKeyDelta,
        MeanChange(NoKeyTurned, ShiftedView), MeanChange(Four, ShiftedView), WidthDelta, CharacterPixels);
    return TestTrue(TEXT("Kajiya–Kay GPU metrics saved"), FFileHelper::SaveStringToFile(Metrics, *(Directory / TEXT("Metrics.json"))));
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNPRHairMarschnerRenderTest, "NPR.Hair.MarschnerGPU",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)

bool FNPRHairMarschnerRenderTest::RunTest(const FString&)
{
    FString Error;
    TStrongObjectPtr<UMaterial> Source(MakeMaterial(MSM_Unlit));
    TStrongObjectPtr<UMaterialInstanceConstant> Derived(
        NPRHairMaterialBuilder::Build(Source.Get(), Error, ENPRHairModel::Marschner));
    if (!TestNotNull(*Error, Derived.Get())) return false;
    TStrongObjectPtr<UMaterialInstanceDynamic> MID(UMaterialInstanceDynamic::Create(Derived.Get(), GetTransientPackage()));
    TestTrue(TEXT("Marschner uses its own generated graph"),
        FNPRHairParameters::SupportsModel(MID.Get(), ENPRHairModel::Marschner) &&
        !FNPRHairParameters::SupportsModel(MID.Get(), ENPRHairModel::KajiyaKay));

    FPreviewScene Scene(FPreviewScene::ConstructionValues().SetCreatePhysicsScene(false).SetTransactional(false));
    auto* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
    if (!TestNotNull(TEXT("Plane with a known tangent frame"), Plane)) return false;
    auto* Mesh = NewObject<UStaticMeshComponent>();
    Mesh->SetStaticMesh(Plane);
    Mesh->SetMaterial(0, MID.Get());
    Scene.AddComponent(Mesh, FTransform(FRotationMatrix::MakeFromZ(-FVector::ForwardVector).Rotator()));
    Scene.DirectionalLight->SetAtmosphereSunLight(true);
    Scene.DirectionalLight->SetAtmosphereSunLightIndex(0);
    Scene.AddComponent(NewObject<USkyAtmosphereComponent>(), FTransform::Identity);

    auto* Camera = NewObject<USceneCaptureComponent2D>();
    Camera->CaptureSource = SCS_SceneColorHDR;
    Camera->ProjectionType = ECameraProjectionMode::Orthographic;
    Camera->OrthoWidth = 140.f;
    Camera->bCaptureEveryFrame = false;
    Camera->bCaptureOnMovement = false;
    Camera->ShowFlags.SetTemporalAA(false);
    Camera->ShowFlags.SetBloom(false);
    Camera->ShowFlags.SetGlobalIllumination(false);
    Camera->PostProcessSettings.bOverride_AutoExposureMethod = true;
    Camera->PostProcessSettings.AutoExposureMethod = AEM_Manual;
    Camera->PostProcessSettings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
    Camera->PostProcessSettings.AutoExposureApplyPhysicalCameraExposure = false;
    auto* Target = NewObject<UTextureRenderTarget2D>();
    Target->RenderTargetFormat = RTF_RGBA16f;
    Target->InitAutoFormat(HairProbeSize, HairProbeSize);
    Target->UpdateResourceImmediate(true);
    Camera->TextureTarget = Target;
    Scene.AddComponent(Camera, FTransform(FRotator::ZeroRotator, FVector(-220, 0, 0)));
    if (GShaderCompilingManager) GShaderCompilingManager->FinishAllCompilation();

    const auto Directory = FPaths::ProjectSavedDir() / TEXT("NPR/Hair/Marschner");
    IFileManager::Get().MakeDirectory(*Directory, true);
    FNPRHairParameters Config;
    Config.Model = ENPRHairModel::Marschner;
    Config.bEnabled = true;
    auto& P = Config.Marschner;
    P.CuticleTilt = 0;
    P.AbsorptionMode = ENPRHairAbsorptionMode::Coefficient;
    P.Absorption = FVector::ZeroVector;
    const FName LightOverride = NPRHairMaterial::Parameter(TEXT("PreviewLight"));
    const auto SetLight = [&](const FVector& L)
    {
        MID->SetVectorParameterValue(LightOverride, FLinearColor(L.X, L.Y, L.Z, 0));
    };
    auto Frame = [&](const TCHAR* Name)
    {
        TestTrue(TEXT("Marschner parameter application"), Config.Apply(*MID, Error));
        Scene.GetWorld()->SendAllEndOfFrameUpdates();
        Camera->CaptureScene();
        FlushRenderingCommands();
        TArray<FLinearColor> Pixels;
        if (!TestTrue(TEXT("Marschner linear GPU readback"), Target->GameThread_GetRenderTargetResource()
            ->ReadLinearColorPixels(Pixels, FReadSurfaceDataFlags(RCM_MinMax)) && Pixels.Num() == HairProbeSize * HairProbeSize))
            return TArray<FLinearColor>();
        TArray<FColor> Preview;
        for (const auto& Pixel : Pixels) Preview.Add(Pixel.CopyWithNewOpacity(1).ToFColorSRGB());
        TArray64<uint8> PNG;
        FImageUtils::PNGCompressImageArray(HairProbeSize, HairProbeSize, Preview, PNG);
        TestTrue(TEXT("Marschner capture saved"), FFileHelper::SaveArrayToFile(PNG, *(Directory / (FString(Name) + TEXT(".png")))));
        return Pixels;
    };
    const int32 Center = HairProbeSize * (HairProbeSize / 2) + HairProbeSize / 2;
    const auto Pixel = [&](const TCHAR* Name)
    {
        const auto Pixels = Frame(Name);
        return Pixels.IsValidIndex(Center) ? Pixels[Center] : FLinearColor::Black;
    };
    const auto Select = [&P](float R, float TT, float TRT)
    {
        P.Reflection = R;
        P.Transmission = TT;
        P.InternalReflection = TRT;
    };

    Select(0, 0, 0);
    SetLight(-FVector::ForwardVector);
    const auto Base = Pixel(TEXT("NoLobes"));
    TestTrue(TEXT("Zero scattering gain preserves the source color"), Difference(Base, SourceColor) < .012f);

    Select(1, 0, 0);
    const FLinearColor R = Pixel(TEXT("ReflectionFront")) - Base;
    SetLight(FVector::ForwardVector);
    const FLinearColor RBack = Pixel(TEXT("ReflectionBack")) - Base;
    Select(0, 1, 0);
    const FLinearColor TT = Pixel(TEXT("TransmissionBack")) - Base;
    SetLight(-FVector::ForwardVector);
    const FLinearColor TTFront = Pixel(TEXT("TransmissionFront")) - Base;
    Select(0, 0, 1);
    const FLinearColor TRT = Pixel(TEXT("InternalReflectionFront")) - Base;

    // For this fixture both longitudinal angles are zero. Use the closed forms for front and back.
    const double Eta = P.IOR;
    const double F0 = FMath::Square((Eta - 1) / (Eta + 1));
    const double F = F0 + (1 - F0) * FMath::Pow(1.0 - FMath::Sqrt(.75), 5.0);
    const double Through = FMath::Square(1 - F);
    const double G = FMath::Asin(.5 / Eta);
    const double GammaI = FMath::Asin(.5);
    const double Width = FMath::DegreesToRadians(static_cast<double>(P.AzimuthalWidth));
    const double ExpectedTT = Through * FMath::Pow(2.0, -FMath::Square((2 * GammaI - 2 * G) / (.6 * Width)));
    const double ExpectedTRT = Through * F * FMath::Pow(2.0, -FMath::Square((4 * G - 2 * GammaI) / (1.35 * Width)));
    TestTrue(TEXT("Each GPU lobe matches the plane's analytical value"),
        FMath::Abs(R.R - F) < .006 && FMath::Abs(TT.R - ExpectedTT) < .012 &&
        FMath::Abs(TRT.R - ExpectedTRT) < .006 && R.R > .04f && TT.R > .12f && TRT.R > .02f);
    TestTrue(TEXT("Front reflection and rear transmission separate by azimuth"),
        FMath::Abs(RBack.R) < .004f && FMath::Abs(TTFront.R) < .004f);

    P.Absorption = FVector(.4, .8, 1.2);
    const FLinearColor TRTAbsorbed = Pixel(TEXT("InternalReflectionWithAbsorption")) - Base;
    Select(0, 1, 0);
    SetLight(FVector::ForwardVector);
    const FLinearColor TTAbsorbed = Pixel(TEXT("TransmissionWithAbsorption")) - Base;
    const double Chord = 2 * FMath::Cos(G);
    const double T = FMath::Exp(-P.Absorption.X * Chord);
    TestTrue(TEXT("Absorption is wavelength dependent and the double path decays faster"),
        FMath::Abs(TTAbsorbed.R / FMath::Max(.001f, TT.R) - T) < .045 &&
        FMath::Abs(TRTAbsorbed.R / FMath::Max(.001f, TRT.R) - T * T) < .045 &&
        TTAbsorbed.R > TTAbsorbed.G && TTAbsorbed.G > TTAbsorbed.B);

    Select(1, 0, 0);
    P.Absorption = FVector::ZeroVector;
    SetLight(FVector::ZeroVector);
    Scene.SetLightDirection(FRotator::ZeroRotator);
    const double NativeFront = (Pixel(TEXT("SunFront")) - Base).R;
    Scene.SetLightDirection(FRotator(0, 180, 0));
    const double NativeBack = (Pixel(TEXT("SunBack")) - Base).R;
    TestTrue(TEXT("Turning the real scene key light moves the R contribution"),
        NativeFront > .035 && FMath::Abs(NativeBack) < .005);
    SetLight(-FVector::ForwardVector);
    P.IOR = 1.9f;
    const double HigherIOR = (Pixel(TEXT("HigherIOR")) - Base).R;
    TestTrue(TEXT("Higher IOR increases front-surface Fresnel"), HigherIOR - R.R > .03);

    auto* Asset = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/EndfieldRender/Character/Qianyu/SKM_Chen.SKM_Chen"));
    if (!TestNotNull(TEXT("Chen Qianyu reference mesh"), Asset)) return false;
    auto* Character = NewObject<USkeletalMeshComponent>();
    Character->SetSkeletalMeshAsset(Asset);
    Scene.AddComponent(Character, FTransform::Identity);
    const int32 HairSlot = Character->GetMaterialIndex(TEXT("M_actor_chen_hair_01_001"));
    const int32 ShadowSlot = Character->GetMaterialIndex(TEXT("M_hairshadow_common_03_001"));
    if (!TestTrue(TEXT("Real Hair slot and separate shadow material"), HairSlot >= 0 && ShadowSlot >= 0)) return false;
    auto* Shadow = Character->GetMaterial(ShadowSlot);
    TStrongObjectPtr<UMaterialInstanceConstant> CharacterGraph(
        NPRHairMaterialBuilder::Build(Character->GetMaterial(HairSlot), Error, ENPRHairModel::Marschner));
    if (!TestNotNull(*Error, CharacterGraph.Get())) return false;
    TStrongObjectPtr<UMaterialInstanceDynamic> CharacterMID(
        UMaterialInstanceDynamic::Create(CharacterGraph.Get(), GetTransientPackage()));
    Character->SetMaterial(HairSlot, CharacterMID.Get());
    Mesh->SetVisibility(false);
    Camera->OrthoWidth = 63.f;
    const FVector Head = Character->GetBoneLocation(TEXT("Bip001_Head")) + FVector(0, 0, 5);
    Camera->SetWorldLocationAndRotation(Head + FVector(0, 120, 0), FRotator(0, -90, 0));
    Scene.SetLightDirection(FRotator(-15, 90, 0));
    Config = FNPRHairParameters();
    Config.Model = ENPRHairModel::Marschner;
    if (!Config.Apply(*CharacterMID, Error)) { AddError(Error); return false; }
    const auto Original = Frame(TEXT("ChenQianyuOriginal"));
    Config.bEnabled = true;
    Config.Marschner.AbsorptionMode = ENPRHairAbsorptionMode::Coefficient;
    Config.Marschner.Reflection = 1.7f;
    Config.Marschner.AzimuthalWidth = 45.f;
    if (!Config.Apply(*CharacterMID, Error)) { AddError(Error); return false; }
    const auto On = Frame(TEXT("ChenQianyuMarschner"));
    int32 Changed = 0;
    for (int32 Index = 0; Index < FMath::Min(Original.Num(), On.Num()); ++Index)
    {
        Changed += Difference(Original[Index], On[Index]) > .018f ? 1 : 0;
    }
    TestTrue(TEXT("Fiber scattering visibly changes actual hair without touching its shadow slot"),
        Changed > 150 && Character->GetMaterial(ShadowSlot) == Shadow);

    Config.Marschner.IOR = 1.f;
    TestFalse(TEXT("Out-of-range IOR is rejected before writing the MID"), Config.Apply(*MID, Error));
    const FString Metrics = FString::Printf(TEXT("{\n  \"R\": %.6f,\n  \"expectedR\": %.6f,\n  \"TT\": %.6f,\n  \"expectedTT\": %.6f,\n  \"TRT\": %.6f,\n  \"expectedTRT\": %.6f,\n  \"TTAbsorbedR\": %.6f,\n  \"TRTAbsorbedR\": %.6f,\n  \"keyFrontR\": %.6f,\n  \"keyBackR\": %.6f,\n  \"characterChangedPixels\": %d\n}\n"),
        R.R, F, TT.R, ExpectedTT, TRT.R, ExpectedTRT, TTAbsorbed.R, TRTAbsorbed.R, NativeFront, NativeBack, Changed);
    return TestTrue(TEXT("Marschner GPU metrics saved"), FFileHelper::SaveStringToFile(Metrics, *(Directory / TEXT("Metrics.json"))));
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNPRHairYanFurRenderTest, "NPR.Hair.YanFurGPU",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)

bool FNPRHairYanFurRenderTest::RunTest(const FString&)
{
    FString Error;
    TStrongObjectPtr<UMaterial> Source(MakeMaterial(MSM_Unlit));
    TStrongObjectPtr<UMaterialInstanceConstant> Marschner(
        NPRHairMaterialBuilder::Build(Source.Get(), Error, ENPRHairModel::Marschner));
    if (!TestNotNull(*Error, Marschner.Get())) return false;
    TStrongObjectPtr<UMaterialInstanceConstant> Fur(
        NPRHairMaterialBuilder::Build(Source.Get(), Error, ENPRHairModel::YanFur));
    if (!TestNotNull(*Error, Fur.Get())) return false;
    TStrongObjectPtr<UMaterialInstanceDynamic> HairMID(UMaterialInstanceDynamic::Create(Marschner.Get(), GetTransientPackage()));
    TStrongObjectPtr<UMaterialInstanceDynamic> FurMID(UMaterialInstanceDynamic::Create(Fur.Get(), GetTransientPackage()));
    TestTrue(TEXT("Fur has a separately baked marker"),
        FNPRHairParameters::SupportsModel(FurMID.Get(), ENPRHairModel::YanFur) &&
        !FNPRHairParameters::SupportsModel(FurMID.Get(), ENPRHairModel::Marschner));

    FPreviewScene Scene(FPreviewScene::ConstructionValues().SetCreatePhysicsScene(false).SetTransactional(false));
    auto* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
    auto* Cone = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
    if (!TestTrue(TEXT("Fur plane and tuft geometry are available"), Plane && Cone)) return false;
    auto* Mesh = NewObject<UStaticMeshComponent>();
    Mesh->SetStaticMesh(Plane);
    Mesh->SetMaterial(0, FurMID.Get());
    Scene.AddComponent(Mesh, FTransform(FRotationMatrix::MakeFromZ(-FVector::ForwardVector).Rotator()));

    auto* Camera = NewObject<USceneCaptureComponent2D>();
    Camera->CaptureSource = SCS_SceneColorHDR;
    Camera->ProjectionType = ECameraProjectionMode::Orthographic;
    Camera->OrthoWidth = 140;
    Camera->bCaptureEveryFrame = false;
    Camera->bCaptureOnMovement = false;
    Camera->ShowFlags.SetTemporalAA(false);
    Camera->ShowFlags.SetBloom(false);
    Camera->ShowFlags.SetGlobalIllumination(false);
    Camera->PostProcessSettings.bOverride_AutoExposureMethod = true;
    Camera->PostProcessSettings.AutoExposureMethod = AEM_Manual;
    Camera->PostProcessSettings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
    Camera->PostProcessSettings.AutoExposureApplyPhysicalCameraExposure = false;
    auto* Target = NewObject<UTextureRenderTarget2D>();
    Target->RenderTargetFormat = RTF_RGBA16f;
    Target->InitAutoFormat(HairProbeSize, HairProbeSize);
    Target->UpdateResourceImmediate(true);
    Camera->TextureTarget = Target;
    Scene.AddComponent(Camera, FTransform(FRotator::ZeroRotator, FVector(-220, 0, 0)));
    if (GShaderCompilingManager) GShaderCompilingManager->FinishAllCompilation();

    FNPRHairParameters Config;
    Config.Model = ENPRHairModel::YanFur;
    Config.bEnabled = true;
    auto& F = Config.YanFur;
    F.Cortex.CuticleTilt = 0;
    F.Cortex.AbsorptionMode = ENPRHairAbsorptionMode::Coefficient;
    F.Cortex.Absorption = FVector::ZeroVector;
    F.RadiusRatio = .60f;
    F.Scattering = 1.f;
    F.Anisotropy = 0;
    F.Absorption = FVector::ZeroVector;
    const FName Light = NPRHairMaterial::Parameter(TEXT("PreviewLight"));
    const auto SetLight = [&](const FVector& L)
    {
        const FLinearColor Direction(L.X, L.Y, L.Z, 0);
        FurMID->SetVectorParameterValue(Light, Direction);
        HairMID->SetVectorParameterValue(Light, Direction);
    };

    const auto Directory = FPaths::ProjectSavedDir() / TEXT("NPR/Hair/YanFur");
    IFileManager::Get().MakeDirectory(*Directory, true);
    const auto Capture = [&](const TCHAR* Name, UMaterialInstanceDynamic* MID)
    {
        if (Mesh->IsVisible()) Mesh->SetMaterial(0, MID);
        Scene.GetWorld()->SendAllEndOfFrameUpdates();
        Camera->CaptureScene();
        FlushRenderingCommands();
        TArray<FLinearColor> Pixels;
        if (!TestTrue(TEXT("Linear GPU readback from Yan Fur"), Target->GameThread_GetRenderTargetResource()
            ->ReadLinearColorPixels(Pixels, FReadSurfaceDataFlags(RCM_MinMax)) && Pixels.Num() == HairProbeSize * HairProbeSize))
            return TArray<FLinearColor>();
        TArray<FColor> Preview;
        for (const auto& Pixel : Pixels) Preview.Add(Pixel.CopyWithNewOpacity(1).ToFColorSRGB());
        TArray64<uint8> PNG;
        FImageUtils::PNGCompressImageArray(HairProbeSize, HairProbeSize, Preview, PNG);
        TestTrue(TEXT("Yan Fur GPU capture saved"),
            FFileHelper::SaveArrayToFile(PNG, *(Directory / (FString(Name) + TEXT(".png")))));
        return Pixels;
    };
    const int32 Center = HairProbeSize * (HairProbeSize / 2) + HairProbeSize / 2;
    const auto Pixel = [&](const TCHAR* Name, UMaterialInstanceDynamic* MID)
    {
        const auto Pixels = Capture(Name, MID);
        return Pixels.IsValidIndex(Center) ? Pixels[Center] : FLinearColor::Black;
    };
    const auto Apply = [&]()
    {
        const bool bUpdated = Config.Apply(*FurMID, Error);
        return TestTrue(*Error, bUpdated);
    };
    const auto Weights = [&](float R, float TT, float TRT, float TTs, float TRTs)
    {
        F.Cortex.Reflection = R;
        F.Cortex.Transmission = TT;
        F.Cortex.InternalReflection = TRT;
        F.ScatteredTransmission = TTs;
        F.ScatteredInternalReflection = TRTs;
    };

    Weights(1, 1, 1, 1, 1);
    F.RadiusRatio = 0;
    FNPRHairParameters Hair = Config;
    Hair.Model = ENPRHairModel::Marschner;
    Hair.Marschner = F.Cortex;
    if (!Apply() || !Hair.Apply(*HairMID, Error)) return false;
    SetLight(-FVector::ForwardVector);
    const float FrontLimit = Difference(Pixel(TEXT("MarschnerFront"), HairMID.Get()), Pixel(TEXT("ZeroRadiusFront"), FurMID.Get()));
    SetLight(FVector::ForwardVector);
    const float BackLimit = Difference(Pixel(TEXT("MarschnerBack"), HairMID.Get()), Pixel(TEXT("ZeroRadiusBack"), FurMID.Get()));
    TestTrue(TEXT("Radius zero degenerates to the existing Marschner graph on both sides"),
        FrontLimit < .002f && BackLimit < .002f);

    F.RadiusRatio = .60f;
    Weights(0, 0, 0, 0, 0);
    if (!Apply()) return false;
    const FLinearColor Base = Pixel(TEXT("NoLobes"), FurMID.Get());
    Weights(0, 0, 0, 1, 0);
    if (!Apply()) return false;
    const FLinearColor TTs = Pixel(TEXT("ScatteredTransmission"), FurMID.Get()) - Base;
    Weights(0, 0, 0, 0, 1);
    SetLight(-FVector::ForwardVector);
    if (!Apply()) return false;
    const FLinearColor TRTs = Pixel(TEXT("ScatteredInternalReflection"), FurMID.Get()) - Base;

    const double Eta = F.Cortex.IOR;
    const double F0 = FMath::Square((Eta - 1) / (Eta + 1));
    const double Fresnel = F0 + (1 - F0) * FMath::Pow(1 - FMath::Sqrt(.75), 5.0);
    const double Through = FMath::Square(1 - Fresnel);
    const double G = FMath::Asin(.5 / Eta);
    const double GammaI = FMath::Asin(.5);
    const double Width = FMath::DegreesToRadians(static_cast<double>(F.Cortex.AzimuthalWidth));
    const double Inner = FMath::DegreesToRadians(90.0) * F.RadiusRatio;
    const double ExpectedTTs = Through * F.RadiusRatio * (1 - FMath::Exp(-Inner)) *
        FMath::Pow(2.0, -FMath::Square((2 * GammaI - 2 * G) / (1.65 * Width)));
    const double ExpectedTRTs = Through * Fresnel * F.RadiusRatio * (1 - FMath::Exp(-2 * Inner)) *
        FMath::Pow(2.0, -FMath::Square((4 * G - 2 * GammaI) / (2.25 * Width)));
    TestTrue(TEXT("Independent medulla paths agree with the one- and two-pass analytical responses"),
        FMath::Abs(TTs.R - ExpectedTTs) < .009 &&
        FMath::Abs(TRTs.R - ExpectedTRTs) < .005);

    F.Scattering = 0;
    if (!Apply()) return false;
    const auto OffTRT = Pixel(TEXT("ZeroScatteringTRT"), FurMID.Get());
    Weights(0, 0, 0, 1, 0);
    SetLight(FVector::ForwardVector);
    if (!Apply()) return false;
    TestTrue(TEXT("Zero scattering removes both broad lobes with a nonzero radius"),
        Difference(OffTRT, Base) < .004f && Difference(Pixel(TEXT("ZeroScatteringTT"), FurMID.Get()), Base) < .004f);

    F.Scattering = 1.f;
    F.Absorption = FVector(.15, .5, 1.2);
    if (!Apply()) return false;
    const FLinearColor Absorbed = Pixel(TEXT("ColoredMedullaAbsorption"), FurMID.Get()) - Base;
    TestTrue(TEXT("RGB medulla absorption colors and reduces the scattered transmission"),
        Absorbed.R < TTs.R - .01f && Absorbed.R > Absorbed.G + .015f && Absorbed.G > Absorbed.B + .015f);

    F.Absorption = FVector::ZeroVector;
    F.Anisotropy = -.55f;
    if (!Apply()) return false;
    const FLinearColor Anisotropic = Pixel(TEXT("NegativeAnisotropy"), FurMID.Get()) - Base;
    TestTrue(TEXT("Changing anisotropy redirects the scattered contribution away from TT's center"),
        Anisotropic.R < TTs.R * .5f);

    F.Anisotropy = 0;
    Weights(0, 1, 0, 0, 0);
    if (!Apply()) return false;
    const FLinearColor DirectWithCore = Pixel(TEXT("BallisticThroughMedulla"), FurMID.Get()) - Base;
    F.RadiusRatio = 0;
    if (!Apply()) return false;
    const FLinearColor DirectWithoutCore = Pixel(TEXT("BallisticWithoutMedulla"), FurMID.Get()) - Base;
    TestTrue(TEXT("Core scattering removes energy from the uninteracted TT path"),
        DirectWithCore.R < DirectWithoutCore.R - .045f);

    Mesh->SetVisibility(false);
    Camera->OrthoWidth = 150;
    // Original procedural short-tuft fixture. Every tuft uses the same effective material slot.
    for (int32 Row = 0; Row < 3; ++Row)
    {
        for (int32 Column = -3; Column <= 3; ++Column)
        {
            auto* Tuft = NewObject<UStaticMeshComponent>();
            Tuft->SetStaticMesh(Cone);
            Tuft->SetMaterial(0, FurMID.Get());
            Scene.AddComponent(Tuft, FTransform(FRotator(0, 0, -Column * 8.f),
                FVector(Row * 12, Column * 13.f + (Row % 2) * 5.f, 8.f - Row * 15.f),
                FVector(.22, .20, .48 - Row * .075)));
        }
    }
    Weights(1, .75f, .65f, .95f, .85f);
    F.Absorption = FVector(.08, .48, 1.2);
    F.Cortex.LongitudinalWidth = 16.f;
    F.Cortex.AzimuthalWidth = 38.f;
    if (!Apply()) return false;
    const auto TuftNoCore = Capture(TEXT("TuftNoMedulla"), FurMID.Get());
    F.RadiusRatio = .75f;
    if (!Apply()) return false;
    const auto TuftCore = Capture(TEXT("TuftWithMedulla"), FurMID.Get());
    int32 Changed = 0;
    for (int32 Index = 0; Index < FMath::Min(TuftNoCore.Num(), TuftCore.Num()); ++Index)
        Changed += Difference(TuftNoCore[Index], TuftCore[Index]) > .013f ? 1 : 0;
    TestTrue(TEXT("Changing the core affects the procedural mesh fixture"), Changed > 200);
    F.RadiusRatio = 1.1f;
    TestFalse(TEXT("Out-of-range radius leaves the MID unchanged"), Config.Apply(*FurMID, Error));

    const FString Metric = FString::Printf(TEXT("{\n  \"noCoreFrontError\": %.6f,\n  \"noCoreBackError\": %.6f,\n  \"TTs\": %.6f,\n  \"expectedTTs\": %.6f,\n  \"TRTs\": %.6f,\n  \"expectedTRTs\": %.6f,\n  \"TTsColoredR\": %.6f,\n  \"TTsColoredB\": %.6f,\n  \"ballisticTTWithCore\": %.6f,\n  \"ballisticTTWithoutCore\": %.6f,\n  \"tuftChangedPixels\": %d\n}\n"),
        FrontLimit, BackLimit, TTs.R, ExpectedTTs, TRTs.R, ExpectedTRTs, Absorbed.R, Absorbed.B,
        DirectWithCore.R, DirectWithoutCore.R, Changed);
    return TestTrue(TEXT("Yan Fur GPU measurements saved"), FFileHelper::SaveStringToFile(Metric, *(Directory / TEXT("Metrics.json"))));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNPRHairIntegrationRenderTest, "NPR.Hair.ColorTransmissionCoverageGPU",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)

bool FNPRHairIntegrationRenderTest::RunTest(const FString&)
{
    const FString Output = FPaths::ProjectSavedDir() / TEXT("NPR/Hair/Integration");
    IFileManager::Get().MakeDirectory(*Output, true);
    FString Error;
    TStrongObjectPtr<UMaterial> Source(MakeMaterial(MSM_Unlit));
    TStrongObjectPtr<UMaterial> Cutout(MakeMaterial(MSM_Unlit, BLEND_Masked));
    TStrongObjectPtr<UMaterial> Shadow(MakeMaterial(MSM_Unlit, BLEND_Translucent));
    auto* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
    if (!TestNotNull(TEXT("Plane for controlled lighting and coverage"), Plane)) return false;
    TStrongObjectPtr<UMaterialInstanceConstant> Masked(NPRHairMaterialBuilder::Build(Cutout.Get(), Error,
        ENPRHairModel::Texture, false, true));
    if (!TestNotNull(*Error, Masked.Get())) return false;
    TStrongObjectPtr<UMaterialInstanceConstant> Overlay(NPRHairMaterialBuilder::Build(Shadow.Get(), Error,
        ENPRHairModel::Texture, true));
    if (!TestNotNull(*Error, Overlay.Get())) return false;
    TestNull(TEXT("Opaque source cannot opt into bangs coverage"),
        NPRHairMaterialBuilder::Build(Source.Get(), Error, ENPRHairModel::Texture, false, true));
    TestNull(TEXT("Opaque source cannot be treated as a translucent receiver overlay"),
        NPRHairMaterialBuilder::Build(Source.Get(), Error, ENPRHairModel::Texture, true));
    TStrongObjectPtr<UMaterialInstanceDynamic> Bangs(UMaterialInstanceDynamic::Create(Masked.Get(), GetTransientPackage()));
    TStrongObjectPtr<UMaterialInstanceDynamic> FaceShadow(UMaterialInstanceDynamic::Create(Overlay.Get(), GetTransientPackage()));

    FPreviewScene Scene(FPreviewScene::ConstructionValues().SetCreatePhysicsScene(false).SetTransactional(false));
    auto* BackPlane = NewObject<UStaticMeshComponent>();
    BackPlane->SetStaticMesh(Plane);
    BackPlane->SetMaterial(0, Source.Get());
    const auto FacingCamera = FRotationMatrix::MakeFromZ(-FVector::ForwardVector).Rotator();
    Scene.AddComponent(BackPlane, FTransform(FacingCamera, FVector(10, 0, 0), FVector(1.4)));
    auto* FrontPlane = NewObject<UStaticMeshComponent>();
    FrontPlane->SetStaticMesh(Plane);
    Scene.AddComponent(FrontPlane, FTransform(FacingCamera));
    auto* Capture = NewObject<USceneCaptureComponent2D>();
    Capture->ProjectionType = ECameraProjectionMode::Orthographic;
    Capture->OrthoWidth = 140;
    Capture->CaptureSource = SCS_SceneColorHDR;
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    Capture->ShowFlags.SetTemporalAA(false);
    Capture->ShowFlags.SetBloom(false);
    Capture->ShowFlags.SetGlobalIllumination(false);
    Capture->PostProcessSettings.bOverride_AutoExposureMethod = true;
    Capture->PostProcessSettings.AutoExposureMethod = AEM_Manual;
    Capture->PostProcessSettings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
    Capture->PostProcessSettings.AutoExposureApplyPhysicalCameraExposure = false;
    auto* RT = NewObject<UTextureRenderTarget2D>();
    RT->RenderTargetFormat = RTF_RGBA16f;
    RT->InitAutoFormat(HairProbeSize, HairProbeSize);
    RT->UpdateResourceImmediate(true);
    Capture->TextureTarget = RT;
    Scene.AddComponent(Capture, FTransform(FRotator::ZeroRotator, FVector(-200, 0, 0)));

    const auto Frame = [&](const TCHAR* Name)
    {
        Scene.GetWorld()->SendAllEndOfFrameUpdates();
        Capture->CaptureScene();
        FlushRenderingCommands();
        TArray<FLinearColor> Pixels;
        if (!TestTrue(TEXT("Linear integration render readback"), RT->GameThread_GetRenderTargetResource()
            ->ReadLinearColorPixels(Pixels, FReadSurfaceDataFlags(RCM_MinMax)) && Pixels.Num() == HairProbeSize * HairProbeSize))
        {
            Pixels.Init(FLinearColor::Black, HairProbeSize * HairProbeSize);
        }
        if (Name)
        {
            TArray<FColor> Preview;
            for (const auto& Pixel : Pixels) Preview.Add(Pixel.ToFColorSRGB().WithAlpha(255));
            TArray64<uint8> PNG;
            FImageUtils::PNGCompressImageArray(HairProbeSize, HairProbeSize, Preview, PNG);
            TestTrue(TEXT("Integration capture saved"), FFileHelper::SaveArrayToFile(PNG, *(Output / (FString(Name) + TEXT(".png")))));
        }
        return Pixels;
    };
    const auto CaptureMedianMs = [&]()
    {
        if (!GSupportsTimestampRenderQueries) return -1.0;
        Frame(nullptr);
        TArray<double> Times;
        for (int32 Index = 0; Index < 9; ++Index)
        {
            FRenderQueryRHIRef Start;
            double Elapsed = -1.0;
            ENQUEUE_RENDER_COMMAND(NPRHairSceneCaptureStart)([&Start](FRHICommandListImmediate& Commands)
            {
                Start = RHICreateRenderQuery(RQT_AbsoluteTime);
                if (Start) Commands.EndRenderQuery(Start.GetReference());
            });
            Capture->CaptureScene();
            ENQUEUE_RENDER_COMMAND(NPRHairSceneCaptureEnd)([&Start, &Elapsed](FRHICommandListImmediate& Commands)
            {
                const FRenderQueryRHIRef End = RHICreateRenderQuery(RQT_AbsoluteTime);
                if (!Start || !End) return;
                Commands.EndRenderQuery(End.GetReference());
                Commands.ImmediateFlush(EImmediateFlushType::FlushRHIThread);
                uint64 BeginUs = 0;
                uint64 EndUs = 0;
                if (RHIGetRenderQueryResult(Start.GetReference(), BeginUs, true) &&
                    RHIGetRenderQueryResult(End.GetReference(), EndUs, true) && EndUs > BeginUs)
                {
                    Elapsed = (EndUs - BeginUs) / 1000.0;
                }
            });
            FlushRenderingCommands();
            if (Elapsed > 0.0) Times.Add(Elapsed);
        }
        Times.Sort();
        return Times.Num() >= 5 ? Times[Times.Num() / 2] : -1.0;
    };
    const int32 Center = HairProbeSize * (HairProbeSize / 2) + HairProbeSize / 2;
    FNPRHairParameters Values;
    Values.bEnabled = true;
    Values.Tint = FLinearColor(2, 1, 1);
    FrontPlane->SetMaterial(0, Bangs.Get());
    if (!TestTrue(*Error, Values.Apply(*Bangs, Error))) return false;
    const auto Full = Frame(TEXT("BangsFull"));
    Values.Bangs.Coverage = 1.f;
    Values.Bangs.Opacity = 0.f;
    if (!TestTrue(*Error, Values.Apply(*Bangs, Error))) return false;
    const auto Hidden = Frame(TEXT("BangsClear"));
    TestTrue(TEXT("Zero bangs opacity reveals the unchanged face underneath"),
        Difference(Hidden[Center], SourceColor) < .015f && Full[Center].R - Hidden[Center].R > .12f);
    Values.Bangs.Opacity = .5f;
    if (!TestTrue(*Error, Values.Apply(*Bangs, Error))) return false;
    const auto Half = Frame(TEXT("BangsHalf"));
    int32 Kept = 0;
    int32 Dropped = 0;
    for (int32 Y = 64; Y < 192; ++Y)
    {
        for (int32 X = 64; X < 192; ++X)
        {
            const float Red = Half[Y * HairProbeSize + X].R;
            Kept += Red > .3f;
            Dropped += Red <= .3f;
        }
    }
    TestTrue(TEXT("Intermediate opacity keeps and discards pixels in the eligible region"), Kept > 3000 && Dropped > 3000);
    Values.Bangs.Mask = NPRHairMaterial::DefaultTexture(false);
    Values.Bangs.Opacity = 0;
    if (!TestTrue(*Error, Values.Apply(*Bangs, Error))) return false;
    TestTrue(TEXT("Black bangs selection restores source coverage without changing tint"),
        Difference(Frame(nullptr)[Center], Full[Center]) < .015f);

    FNPRHairParameters OverlayValues;
    OverlayValues.bEnabled = OverlayValues.bFaceShadowOverlay = true;
    OverlayValues.FaceShadow.Color = FLinearColor(0.2f, 0.3f, 0.4f);
    OverlayValues.FaceShadow.Strength = .7f;
    FrontPlane->SetMaterial(0, FaceShadow.Get());
    if (!TestTrue(*Error, OverlayValues.Apply(*FaceShadow, Error))) return false;
    const auto Shade = Frame(TEXT("FaceShadow"));
    OverlayValues.FaceShadow.bVisible = false;
    if (!TestTrue(*Error, OverlayValues.Apply(*FaceShadow, Error))) return false;
    const auto Face = Frame(TEXT("FaceShadowOff"));
    TestTrue(TEXT("The overlay shadows the receiving face and its toggle leaves the underlying material intact"),
        Face[Center].R - Shade[Center].R > .05f && Difference(Face[Center], SourceColor) < .015f);

    auto* CharacterOverlay = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/EndfieldRender/Character/Common/Materials/MI_Hair_Shadow.MI_Hair_Shadow"));
    if (!TestNotNull(TEXT("Chen Qianyu original hair shadow asset"), CharacterOverlay)) return false;
    TStrongObjectPtr<UMaterialInstanceConstant> CharacterDerived(NPRHairMaterialBuilder::Build(
        CharacterOverlay, Error, ENPRHairModel::Texture, true));
    if (!TestTrue(*Error, CharacterDerived && OverlayValues.SupportsSetup(CharacterDerived.Get()) &&
        !FNPRHairParameters::Supports(CharacterOverlay))) return false;

    TArray<FString> Stats;
    auto* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    if (!TestNotNull(TEXT("Sphere for curved surface cost probe"), Sphere)) return false;
    BackPlane->SetVisibility(false);
    FrontPlane->SetMaterial(0, Source.Get());
    FrontPlane->SetRelativeScale3D(FVector(.65));
    const double SourcePlaneMs = CaptureMedianMs();
    FrontPlane->SetStaticMesh(Sphere);
    FrontPlane->SetRelativeScale3D(FVector(1.3));
    const double SourceSphereMs = CaptureMedianMs();
    for (const auto Model : {ENPRHairModel::Texture, ENPRHairModel::KajiyaKay, ENPRHairModel::Marschner, ENPRHairModel::YanFur})
    {
        TStrongObjectPtr<UMaterialInstanceConstant> Material(NPRHairMaterialBuilder::Build(Source.Get(), Error, Model));
        if (!TestNotNull(*Error, Material.Get())) return false;
        const auto* Resource = Material->GetMaterialResource(GMaxRHIShaderPlatform);
        const auto* ShaderMap = Resource ? Resource->GetGameThreadShaderMap() : nullptr;
        if (!TestNotNull(TEXT("Compiled shader map provides sampler and instruction statistics"), ShaderMap)) return false;
        TMap<FShaderId, TShaderRef<FShader>> Shaders;
        ShaderMap->GetShaderList(Shaders);
        uint32 MaxPixelInstructions = 0;
        for (const auto& Entry : Shaders)
        {
            if (Entry.Value->GetFrequency() == SF_Pixel)
                MaxPixelInstructions = FMath::Max(MaxPixelInstructions, Entry.Value->GetNumInstructions());
        }
        TestTrue(TEXT("Shader map reports nonzero pixel instructions"), MaxPixelInstructions > 0);
        TStrongObjectPtr<UMaterialInstanceDynamic> MID(UMaterialInstanceDynamic::Create(Material.Get(), GetTransientPackage()));
        FNPRHairParameters Config;
        Config.bEnabled = true;
        Config.Model = Model;
        FrontPlane->SetMaterial(0, MID.Get());
        if (!TestTrue(*Error, Config.Apply(*MID, Error))) return false;
        MID->SetVectorParameterValue(NPRHairMaterial::Parameter(TEXT("PreviewLight")), FLinearColor(1, .2f, .3f, 0));
        FrontPlane->SetStaticMesh(Plane);
        FrontPlane->SetRelativeScale3D(FVector(.65));
        const double PlaneMs = CaptureMedianMs();
        FrontPlane->SetStaticMesh(Sphere);
        FrontPlane->SetRelativeScale3D(FVector(1.3));
        const double SphereMs = CaptureMedianMs();
        Stats.Add(FString::Printf(TEXT("    \"%s\": {\"maxPixelInstructions\": %u, \"samplers\": %d, \"planeMs\": %.4f, \"sphereMs\": %.4f}"),
            NPRHairMaterial::ModelMarker(Model), MaxPixelInstructions, Resource->GetSamplerUsage(), PlaneMs, SphereMs));
        if (Model != ENPRHairModel::Texture && Model != ENPRHairModel::KajiyaKay) continue;
        FrontPlane->SetStaticMesh(Plane);
        FrontPlane->SetRelativeScale3D(FVector(1));
        Config.KajiyaKay.Layers.Reset();
        Config.Backlight.Transmission = .6f;
        Config.Backlight.Thickness = 0.f;
        FrontPlane->SetMaterial(0, MID.Get());
        if (!TestTrue(*Error, Config.Apply(*MID, Error))) return false;
        MID->SetVectorParameterValue(NPRHairMaterial::Parameter(TEXT("PreviewLight")), FLinearColor(-1, 0, 0, 0));
        const auto Front = Frame(nullptr)[Center];
        MID->SetVectorParameterValue(NPRHairMaterial::Parameter(TEXT("PreviewLight")), FLinearColor(1, 0, 0, 0));
        const auto Back = Frame(Model == ENPRHairModel::Texture ? TEXT("TextureBacklit") : nullptr)[Center];
        TestTrue(TEXT("Back light produces transmission, front light does not"),
            Difference(Front, SourceColor) < .015f && FMath::Abs(Back.R - Front.R - .6f) < .03f);
        Config.Backlight.Thickness = 2.f;
        if (!TestTrue(*Error, Config.Apply(*MID, Error))) return false;
        const auto Thick = Frame(Model == ENPRHairModel::Texture ? TEXT("TextureAbsorption") : nullptr)[Center];
        TestTrue(TEXT("Transmission agrees with RGB exponential absorption"),
            FMath::Abs(Thick.R - Front.R - .6f * FMath::Exp(-.9f)) < .025f &&
            FMath::Abs(Thick.B - Front.B - .6f * FMath::Exp(-4.4f)) < .025f);
        Config.Backlight.Transmission = 0;
        Config.Melanin = .5f;
        Config.MelaninRedness = 1.f;
        if (!TestTrue(*Error, Config.Apply(*MID, Error))) return false;
        const auto Pigment = Frame(Model == ENPRHairModel::Texture ? TEXT("TextureMelanin") : nullptr)[Center];
        TestTrue(TEXT("Melanin darkens blue more strongly than red"),
            FMath::Abs(Pigment.R - Front.R * FMath::Exp(-.25f)) < .015f &&
            FMath::Abs(Pigment.B - Front.B * FMath::Exp(-1.55f)) < .015f);
    }
    const FString Metric = FString::Printf(TEXT("{\n  \"bangsKept\": %d, \"bangsDropped\": %d,\n  \"faceShadowDeltaR\": %.6f,\n  \"sourceCaptureMs\": {\"plane\": %.4f, \"sphere\": %.4f},\n  \"unlitShaderMap\": {\n%s\n  }\n}\n"),
        Kept, Dropped, Face[Center].R - Shade[Center].R, SourcePlaneMs, SourceSphereMs, *FString::Join(Stats, TEXT(",\n")));
    return TestTrue(TEXT("P5 GPU and shader stats saved"), FFileHelper::SaveStringToFile(Metric, *(Output / TEXT("Metrics.json"))));
}
#endif
