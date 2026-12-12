#include "NPRToonBackend.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "AssetCompilingManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/ToonProfile.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "PreviewScene.h"
#include "RenderingThread.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
constexpr int32 Width = 640;
constexpr int32 Height = 480;
constexpr int32 ClothSlot = 2;

struct FGalleryCase
{
    const TCHAR* Name;
    FLinearColor Tint;
    double Center;
    double HalfWidth;
    bool bToon;
};

const FGalleryCase Cases[] = {
    {TEXT("Neutral"), FLinearColor::White, 0, .08, false},
    {TEXT("Warm"), FLinearColor(1.f, .48f, .32f), 0, .08, false},
    {TEXT("Cool"), FLinearColor(.37f, .68f, 1.f), 0, .08, false},
    {TEXT("CenterLow"), FLinearColor::White, -.28, .08, true},
    {TEXT("CenterMid"), FLinearColor::White, 0, .08, true},
    {TEXT("CenterHigh"), FLinearColor::White, .28, .08, true},
    {TEXT("EdgeHard"), FLinearColor::White, 0, .015, true},
    {TEXT("EdgeSoft"), FLinearColor::White, 0, .24, true},
};
constexpr int32 Angles[] = {30, 45};

struct FGalleryScene
{
    FPreviewScene Scene{FPreviewScene::ConstructionValues()
        .SetCreateDefaultLighting(false).SetCreatePhysicsScene(false).SetTransactional(false)};
    TStrongObjectPtr<UMaterialInstanceDynamic> Base;
    TStrongObjectPtr<UMaterialInstanceConstant> Toon;
    TStrongObjectPtr<UToonProfile> Profile;
    TStrongObjectPtr<UTextureRenderTarget2D> Target;
    USkeletalMeshComponent* Mesh = nullptr;
    USceneCaptureComponent2D* Capture = nullptr;
    TArray<UMaterialInterface*> OriginalMaterials;
    FString Output = FPaths::ProjectSavedDir() / TEXT("FeatureCharacterGallery");
    int32 Index = 0;
    int32 FramesLeft = 0;
};

class FCaptureGallery final : public IAutomationLatentCommand
{
public:
    FCaptureGallery(FAutomationTestBase& InTest, TSharedRef<FGalleryScene> InFixture)
        : Test(InTest), Fixture(MoveTemp(InFixture)) {}

    bool Update() override
    {
        FGalleryScene& F = *Fixture;
        if (F.Index == UE_ARRAY_COUNT(Cases) * UE_ARRAY_COUNT(Angles))
        {
            return true;
        }

        const auto& Case = Cases[F.Index % UE_ARRAY_COUNT(Cases)];
        const int32 Angle = Angles[F.Index / UE_ARRAY_COUNT(Cases)];
        if (F.FramesLeft == 0)
        {
            const float Radians = FMath::DegreesToRadians(static_cast<float>(Angle));
            const FVector Eye(162 * FMath::Sin(Radians), 162 * FMath::Cos(Radians), 142);
            F.Capture->SetWorldLocationAndRotation(Eye, (FVector(0, 0, 132) - Eye).Rotation());
            if (Case.bToon)
            {
                FNPRToonParameters Params;
                Params.TerminatorDotCenter = Case.Center;
                Params.TerminatorDotHalfWidth = Case.HalfWidth;
                FNPRToonResponseSettings Response;
                FString Error;
                if (!Test.TestTrue(*Error, NPRToonBackend::UpdateProfile(F.Profile.Get(), Params, Response, Error)))
                {
                    return true;
                }
                F.Mesh->SetMaterial(ClothSlot, F.Toon.Get());
            }
            else
            {
                F.Base->SetVectorParameterValue(TEXT("NPR_BaseColor"), Case.Tint);
                F.Mesh->SetMaterial(ClothSlot, F.Base.Get());
            }
            for (int32 Slot = 0; Slot < F.OriginalMaterials.Num(); ++Slot)
            {
                if (Slot != ClothSlot && F.Mesh->GetMaterial(Slot) != F.OriginalMaterials[Slot])
                {
                    Test.AddError(TEXT("An unrelated character material slot changed."));
                    return true;
                }
            }
            F.FramesLeft = 14;
        }

        F.Scene.GetWorld()->Tick(LEVELTICK_All, 1.f / 60.f);
        F.Scene.GetWorld()->SendAllEndOfFrameUpdates();
        F.Capture->CaptureScene();
        if (--F.FramesLeft > 0)
        {
            return false;
        }

        FlushRenderingCommands();
        TArray<FColor> Colors;
        if (!Test.TestTrue(TEXT("Character scene read back from GPU"),
            F.Target->GameThread_GetRenderTargetResource()->ReadPixels(Colors) && Colors.Num() == Width * Height))
        {
            return true;
        }
        TArray64<uint8> Png;
        FImageUtils::PNGCompressImageArray(Width, Height, Colors, Png);
        const FString Name = FString::Printf(TEXT("%d_%s.png"), Angle, Case.Name);
        Test.TestTrue(*Name, FFileHelper::SaveArrayToFile(Png, *(F.Output / Name)));
        ++F.Index;
        return false;
    }

private:
    FAutomationTestBase& Test;
    TSharedRef<FGalleryScene> Fixture;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNPRCharacterGalleryTest, "NPR.Docs.CharacterGallery",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)

bool FNPRCharacterGalleryTest::RunTest(const FString&)
{
    auto F = MakeShared<FGalleryScene>();
    auto* Character = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/EndfieldRender/Character/Qianyu/SKM_Chen"));
    auto* Cloth = LoadObject<UTexture2D>(nullptr, TEXT("/Game/EndfieldRender/Character/Qianyu/Tex/T_actor_chen_cloth_01_D"));
    auto* Normal = LoadObject<UTexture2D>(nullptr, TEXT("/Game/EndfieldRender/Character/Qianyu/Tex/T_actor_chen_cloth_01_N"));
    auto* BaseSource = LoadObject<UMaterialInterface>(nullptr, TEXT("/PrincipledNPR/Surface/M_NPRSurface_DefaultLit"));
    auto* ToonSource = LoadObject<UMaterialInterface>(nullptr, TEXT("/PrincipledNPR/Surface/M_NPRSurface_Toon"));
    if (!TestTrue(TEXT("Character, garment textures and Surface materials load"),
        Character && Cloth && Normal && BaseSource && ToonSource))
    {
        return false;
    }

    F->Mesh = NewObject<USkeletalMeshComponent>();
    F->Mesh->SetSkeletalMeshAsset(Character);
    for (int32 Slot = 0; Slot < F->Mesh->GetNumMaterials(); ++Slot)
    {
        F->OriginalMaterials.Add(F->Mesh->GetMaterial(Slot));
    }
    if (!TestTrue(TEXT("Cloth slot exists"), F->OriginalMaterials.IsValidIndex(ClothSlot)))
    {
        return false;
    }
    TestTrue(TEXT("Cloth slot matches the reference material"),
        GetNameSafe(F->OriginalMaterials[ClothSlot]).Contains(TEXT("Cloth"), ESearchCase::IgnoreCase));
    F->Scene.AddComponent(F->Mesh, FTransform::Identity);

    const auto ConfigureInputs = [Cloth, Normal](UMaterialInstanceDynamic& Inputs)
    {
        Inputs.SetTextureParameterValue(TEXT("NPR_BaseColorTexture"), Cloth);
        Inputs.SetTextureParameterValue(TEXT("NPR_NormalTexture"), Normal);
        Inputs.SetVectorParameterValue(TEXT("NPR_BaseColor"), FLinearColor::White);
        Inputs.SetScalarParameterValue(TEXT("NPR_NormalStrength"), 1.f);
        Inputs.SetScalarParameterValue(TEXT("NPR_EmissiveScale"), 0.f);
    };
    F->Base.Reset(UMaterialInstanceDynamic::Create(BaseSource, GetTransientPackage()));
    ConfigureInputs(*F->Base);
    TStrongObjectPtr<UMaterialInstanceDynamic> ToonInputs(UMaterialInstanceDynamic::Create(ToonSource, GetTransientPackage()));
    ConfigureInputs(*ToonInputs.Get());
    FNPRToonParameters Params;
    FNPRToonResponseSettings Response;
    UToonProfile* Profile = nullptr;
    FString Error;
    F->Toon.Reset(NPRToonBackend::BuildPreview(ToonInputs.Get(), ENPRShadingModel::SubstrateToon, Params,
        Response, Profile, Error));
    F->Profile.Reset(Profile);
    if (!TestTrue(*Error, F->Toon.IsValid() && F->Profile.IsValid()))
    {
        return false;
    }

    auto* Light = NewObject<UDirectionalLightComponent>();
    Light->SetMobility(EComponentMobility::Movable);
    Light->SetIntensity(4.f);
    F->Scene.AddComponent(Light, FTransform(FRotator(-22, -125, 0)));

    F->Capture = NewObject<USceneCaptureComponent2D>();
    F->Capture->FOVAngle = 33.f;
    F->Capture->CaptureSource = SCS_FinalColorLDR;
    F->Capture->bCaptureEveryFrame = false;
    F->Capture->bCaptureOnMovement = false;
    F->Capture->bAlwaysPersistRenderingState = true;
    F->Capture->ShowFlags.SetTemporalAA(false);
    F->Capture->ShowFlags.SetBloom(false);
    F->Capture->ShowFlags.SetMotionBlur(false);
    auto& Post = F->Capture->PostProcessSettings;
    Post.bOverride_AutoExposureMethod = true;
    Post.AutoExposureMethod = AEM_Manual;
    Post.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
    Post.AutoExposureApplyPhysicalCameraExposure = false;
    F->Target.Reset(NewObject<UTextureRenderTarget2D>());
    F->Target->RenderTargetFormat = RTF_RGBA8;
    F->Target->InitAutoFormat(Width, Height);
    F->Target->UpdateResourceImmediate(true);
    F->Capture->TextureTarget = F->Target.Get();
    F->Scene.AddComponent(F->Capture, FTransform::Identity);

    FAssetCompilingManager::Get().FinishAllCompilation();
    F->Toon->EnsureIsComplete();
    IFileManager::Get().MakeDirectory(*F->Output, true);
    ADD_LATENT_AUTOMATION_COMMAND(FCaptureGallery(*this, F));
    return true;
}
#endif
