#include "NPREyeMaterialBuilder.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Editor.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "NPRCharacterPreview.h"
#include "NPREyeMaterial.h"
#include "NPROutlineEditorUI.h"
#include "NPRStyleBindingComponent.h"
#include "NPRStyleProfile.h"
#include "PreviewScene.h"
#include "RHI.h"
#include "Widgets/SWindow.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNPREyeMaterialIntegrationTest, "NPR.Eye.MaterialIntegration",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNPREyeMaterialIntegrationTest::RunTest(const FString&)
{
    if (!TestFalse(TEXT("Run material integration with an actual RHI"), GUsingNullRHI))
    {
        return false;
    }
    auto* Reference = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/EndfieldRender/Character/Qianyu/Materials/MI_Chen_Eye.MI_Chen_Eye"));
    auto* Lit = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/PrincipledNPR/Surface/M_NPRSurface_DefaultLit.M_NPRSurface_DefaultLit"));
    if (!TestNotNull(TEXT("Reference Unlit material exists"), Reference) ||
        !TestNotNull(TEXT("Existing Default Lit Surface exists"), Lit))
    {
        return false;
    }
    FString Error;
    auto* UnlitPrepared = NPREyeMaterialBuilder::Build(Reference, 0, true, Error);
    if (!TestNotNull(*FString::Printf(TEXT("Derive compatible reference Unlit Eye: %s"), *Error), UnlitPrepared))
    {
        return false;
    }
    TestTrue(TEXT("First Eye input is present"), NPREyeMaterial::Supports(UnlitPrepared, NPREyeMaterial::ESide::Primary));
    TestTrue(TEXT("Second Eye input is present"), NPREyeMaterial::Supports(UnlitPrepared, NPREyeMaterial::ESide::Secondary));

    auto* LitPrepared = NPREyeMaterialBuilder::Build(Lit, 0, false, Error);
    if (!TestNotNull(*FString::Printf(TEXT("Derive Default Lit Eye: %s"), *Error), LitPrepared))
    {
        return false;
    }

    auto* Toon = LoadObject<UMaterialInterface>(nullptr, TEXT("/PrincipledNPR/Surface/M_NPRSurface_Toon.M_NPRSurface_Toon"));
    auto* ToonPrepared = NPREyeMaterialBuilder::Build(Toon, 0, false, Error);
    if (!TestNotNull(*FString::Printf(TEXT("Derive Substrate Toon Eye: %s"), *Error), ToonPrepared))
    {
        return false;
    }
    auto* NativeEye = NewObject<UMaterial>();
    NativeEye->SetShadingModel(MSM_Eye);
    NativeEye->PostEditChange();
    auto* NativePrepared = NPREyeMaterialBuilder::Build(NativeEye, 0, false, Error);
    if (!TestNotNull(*FString::Printf(TEXT("Derive native Eye shading model: %s"), *Error), NativePrepared))
    {
        return false;
    }

    FPreviewScene Scene{FPreviewScene::ConstructionValues()};
    auto* Actor = Scene.GetWorld()->SpawnActor<AStaticMeshActor>();
    auto* Mesh = Actor->GetStaticMeshComponent();
    Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
    Mesh->SetMaterial(0, Reference);
    auto* Binding = NewObject<UNPRStyleBindingComponent>(Actor);
    Actor->AddInstanceComponent(Binding);
    Binding->RegisterComponent();
    auto* Style = NewObject<UNPRStyleProfile>();
    Style->Eye.bEnabled = true;
    Style->Eye.DepthMode = ENPREyeDepthMode::Parallax;

    FNPREyeSlot Slot;
    Slot.Mesh = Mesh;
    Slot.Slot = 0;
    Slot.Source = Reference;
    Slot.Derived = UnlitPrepared;
    Slot.bSharedSlot = true;
    for (FNPREyeSide* Side : {&Slot.Primary, &Slot.Secondary})
    {
        Side->Profile = Style;
        Side->Frame.RegionExtent = FVector2D(0.25, 0.5);
    }
    Slot.Primary.Frame.RegionCenter = FVector2D(0.25, 0.5);
    Slot.Secondary.Frame.RegionCenter = FVector2D(0.75, 0.5);
    Slot.Secondary.Overrides.Fields.Add(GET_MEMBER_NAME_CHECKED(FNPREyeParameters, IrisDepth));
    Slot.Secondary.Overrides.Values.IrisDepth = 0.f;

    if (!TestTrue(*FString::Printf(TEXT("Apply the shared Eye slot: %s"), *Error), Binding->ConfigureEye(Slot, Error)))
    {
        AddError(Error);
        return false;
    }
    auto* Owned = Binding->GetOwnedMaterial(Mesh, 0);
    if (!TestNotNull(TEXT("Owned runtime Eye MID"), Owned))
    {
        return false;
    }

    FLinearColor OpticsA, OpticsB;
    using NPREyeMaterial::ESide;
    TestTrue(TEXT("Primary optical state is available"),
        Owned->GetVectorParameterValue(FHashedMaterialParameterInfo(NPREyeMaterial::Parameter(ESide::Primary, TEXT("OpticalSettings"))), OpticsA));
    TestTrue(TEXT("Secondary optical state is available"),
        Owned->GetVectorParameterValue(FHashedMaterialParameterInfo(NPREyeMaterial::Parameter(ESide::Secondary, TEXT("OpticalSettings"))), OpticsB));
    TestEqual(TEXT("Primary keeps its inherited recess"), OpticsA.R, Style->Eye.IrisDepth);
    TestEqual(TEXT("Secondary zero remains isolated"), OpticsB.R, 0.f);

    auto InvalidSlot = Slot;
    InvalidSlot.Secondary.Frame.RegionCenter = InvalidSlot.Primary.Frame.RegionCenter;
    TestFalse(TEXT("Overlapping regions cannot apply"), Binding->ConfigureEye(InvalidSlot, Error));
    TestTrue(TEXT("Invalid binding retains the previously prepared MID"), Mesh->GetMaterial(0) == Owned);

    Style->Eye.bEnabled = false;
    TestTrue(TEXT("Disabling restores the source"), Binding->ApplyConfiguredEye(Error));
    TestTrue(TEXT("Reference source is restored"), Mesh->GetMaterial(0) == Reference);
    Style->Eye.bEnabled = true;
    TestTrue(TEXT("Saved Eye settings can apply again"), Binding->ApplyConfiguredEye(Error));
    Mesh->SetMaterial(0, Lit);
    Binding->RestoreMaterials();
    TestTrue(TEXT("Restoration preserves external replacements"), Mesh->GetMaterial(0) == Lit);
    return true;
}

namespace
{
struct FEyeWorkspaceCapture
{
    FPreviewScene Scene{FPreviewScene::ConstructionValues()};
    TSharedPtr<FNPRCharacterPreview> Preview;
    TWeakObjectPtr<UMeshComponent> Mesh;
    TWeakObjectPtr<UMaterialInterface> Source;
    int32 Frame = 0;
};
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FNPRCaptureEyeWorkspace, FAutomationTestBase*, Test,
    TSharedPtr<FEyeWorkspaceCapture>, State);

bool FNPRCaptureEyeWorkspace::Update()
{
    ++State->Frame;
    if (State->Frame == 30)
    {
        State->Preview->AimNear(FVector::ZeroVector, FVector(1.0, 0.4, 0.15).GetSafeNormal(), 65.f);
    }
    if (State->Frame < 50)
    {
        return false;
    }
    auto& Slate = FSlateApplication::Get();
    const auto Window = Slate.FindWidgetWindow(State->Preview->Widget());
    Test->TestTrue(TEXT("The Eye viewport is attached to the actual workspace window"), Window.IsValid());
    UMeshComponent* Mesh = State->Mesh.Get();
    UMaterialInterface* Current = Mesh ? State->Preview->PreviewMaterial(false, Mesh, 0) : nullptr;
    Test->TestTrue(TEXT("The preview includes the chosen mesh and both comparison materials"),
        Mesh && State->Preview->MeshCount() > 0 &&
        State->Preview->PreviewMaterial(true, Mesh, 0) == State->Source.Get() &&
        Current && Current != State->Source.Get());
    if (Window)
    {
        const FString Directory = FPaths::ProjectSavedDir() / TEXT("EyeWorkspace");
        Test->TestTrue(TEXT("Read back the original and modified preview render targets"), State->Preview->Export(Directory));
        FlushRenderingCommands();
        TArray<FColor> Pixels;
        FIntVector Size;
        if (Test->TestTrue(TEXT("The workspace produced a rendered UI screenshot"),
            Slate.TakeScreenshot(Window.ToSharedRef(), Pixels, Size) && Size.X > 0 && Size.Y > 0 &&
            Pixels.Num() == Size.X * Size.Y))
        {
            int32 IrisPixels = 0;
            for (int32 Y = Size.Y * 45 / 100; Y < Size.Y * 80 / 100; ++Y)
            {
                for (int32 X = Size.X * 38 / 100; X < Size.X * 78 / 100; ++X)
                {
                    const FColor& Color = Pixels[Y * Size.X + X];
                    IrisPixels += Color.B > Color.R + 35 && Color.G > Color.R + 20;
                }
            }
            Test->TestTrue(TEXT("The close-up viewport contains the rendered iris"), IrisPixels > 150);
            TArray64<uint8> PNG;
            FImageUtils::PNGCompressImageArray(Size.X, Size.Y, Pixels, PNG);
            IFileManager::Get().MakeDirectory(*Directory, true);
            Test->TestTrue(TEXT("Saved the Eye workspace evidence"),
                FFileHelper::SaveArrayToFile(PNG, *(Directory / TEXT("EyeWorkspace.png"))));
        }
    }
    State->Preview->LoadActor(nullptr);
    // EditEffect selected an actor from the private preview scene; release it before that scene is destroyed.
    GEditor->SelectNone(false, true, false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNPREyeWorkspaceTest, "NPR.Eye.Workspace",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)

bool FNPREyeWorkspaceTest::RunTest(const FString&)
{
    auto State = MakeShared<FEyeWorkspaceCapture>();
    auto* Actor = State->Scene.GetWorld()->SpawnActor<AStaticMeshActor>();
    auto* Mesh = Actor->GetStaticMeshComponent();
    auto* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/NPR/EyeDemo/Geometry/SM_NPREyePlane.SM_NPREyePlane"));
    auto* Source = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/PrincipledNPR/Surface/M_NPRSurface_DefaultLit.M_NPRSurface_DefaultLit"));
    auto* Derived = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/NPR/EyeDemo/Generated/MI_Eye.MI_Eye"));
    auto* Iris = LoadObject<UTexture2D>(nullptr, TEXT("/Game/NPR/EyeDemo/T_NPREyeDemoIris.T_NPREyeDemoIris"));
    if (!TestTrue(TEXT("The original demo assets are available"), Plane && Source && Derived && Iris))
    {
        return false;
    }
    Actor->SetActorLabel(TEXT("Eye integration"));
    Mesh->ClearFlags(RF_Transient);
    Mesh->SetStaticMesh(Plane);
    Mesh->SetWorldScale3D(FVector(20.f));
    Mesh->SetMaterial(0, Source);
    auto* Binding = NewObject<UNPRStyleBindingComponent>(Actor);
    Actor->AddInstanceComponent(Binding);
    Binding->RegisterComponent();
    FNPREyeSlot Slot;
    Slot.Mesh = Mesh;
    Slot.Slot = 0;
    Slot.Source = Source;
    Slot.Derived = Derived;
    Slot.Primary.Frame.Radius = 1.f;
    Slot.Primary.Overrides.Fields = {
        GET_MEMBER_NAME_CHECKED(FNPREyeParameters, bEnabled),
        GET_MEMBER_NAME_CHECKED(FNPREyeParameters, DepthMode),
        GET_MEMBER_NAME_CHECKED(FNPREyeParameters, IrisTexture),
        GET_MEMBER_NAME_CHECKED(FNPREyeParameters, PupilMode),
        GET_MEMBER_NAME_CHECKED(FNPREyeParameters, EmissionStrength)
    };
    FNPREyeParameters& Values = Slot.Primary.Overrides.Values;
    Values.bEnabled = true;
    Values.DepthMode = ENPREyeDepthMode::Parallax;
    Values.IrisTexture = Iris;
    Values.PupilMode = ENPREyePupilMode::Ellipse;
    Values.EmissionStrength = 0.12f;
    FString Error;
    if (!Binding->ConfigureEye(Slot, Error))
    {
        AddError(Error);
        return false;
    }
    State->Mesh = Mesh;
    State->Source = Source;
    if (!TestTrue(TEXT("Workspace navigates to Specialized Eye"), FNPROutlineEditorUI::SelectFeature(TEXT("Eye"))) ||
        !TestTrue(TEXT("The workspace can edit the chosen material slot"), FNPROutlineEditorUI::EditEffect(Mesh, 0, TEXT("Eye"))))
    {
        return false;
    }
    State->Preview = FNPROutlineEditorUI::CurrentPreview();
    if (!TestTrue(TEXT("The Eye page has the shared character preview"), State->Preview.IsValid()))
    {
        return false;
    }
    ADD_LATENT_AUTOMATION_COMMAND(FNPRCaptureEyeWorkspace(this, MoveTemp(State)));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNPREyeBoneMotionTest, "NPR.Eye.BoneMotion",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNPREyeBoneMotionTest::RunTest(const FString&)
{
    auto* Asset = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/EndfieldRender/Character/Qianyu/SKM_Chen.SKM_Chen"));
    if (!TestNotNull(TEXT("The reference rig is available"), Asset))
    {
        return false;
    }
    FPreviewScene Scene{FPreviewScene::ConstructionValues()};
    auto* Actor = Scene.GetWorld()->SpawnActor<AActor>();
    auto* Mesh = NewObject<UPoseableMeshComponent>(Actor);
    Actor->SetRootComponent(Mesh);
    Actor->AddInstanceComponent(Mesh);
    Mesh->SetSkinnedAssetAndUpdate(Asset);
    Mesh->RegisterComponent();

    FNPREyeFrame Frame;
    Frame.Bone = TEXT("faceLfIrisJoint");
    Frame.Center = FVector(0.2, 0.0, 0.0);
    FNPREyeWorldFrame Before, After;
    FString Error;
    if (!FNPREyeWorldFrame::Resolve(*Mesh, Frame, Before, Error))
    {
        AddError(Error);
        return false;
    }
    const FRotator Original = Mesh->GetBoneRotationByName(Frame.Bone, EBoneSpaces::WorldSpace);
    const FQuat Turn(Before.Up, FMath::DegreesToRadians(30.0));
    Mesh->SetBoneRotationByName(Frame.Bone, (Turn * Original.Quaternion()).Rotator(), EBoneSpaces::WorldSpace);
    Mesh->RefreshBoneTransforms();
    if (!FNPREyeWorldFrame::Resolve(*Mesh, Frame, After, Error))
    {
        AddError(Error);
        return false;
    }
    TestTrue(TEXT("Rotating the reference eye bone changes the optical axis"),
        FVector::DotProduct(Before.Forward, After.Forward) < 0.995);
    TestTrue(TEXT("The rotated frame stays orthonormal and preserves the iris radius"),
        FMath::IsNearlyZero(FVector::DotProduct(After.Up, After.Forward)) &&
        FMath::IsNearlyEqual(Before.Radius, After.Radius));
    Actor->AddActorWorldOffset(FVector(4, 12, 2));
    Mesh->RefreshBoneTransforms();
    FNPREyeWorldFrame Moved;
    if (!FNPREyeWorldFrame::Resolve(*Mesh, Frame, Moved, Error))
    {
        AddError(Error);
        return false;
    }
    return TestTrue(TEXT("The eye origin follows character translation"),
        (Moved.Center - After.Center).Equals(FVector(4, 12, 2), 0.02));
}

#endif
