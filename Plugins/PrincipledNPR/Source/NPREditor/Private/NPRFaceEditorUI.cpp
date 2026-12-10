#include "NPRFaceEditorUI.h"

#include "Components/MeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Editor.h"
#include "Engine/World.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Selection.h"
#include "IDetailsView.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Modules/ModuleManager.h"
#include "NPRCharacterPreview.h"
#include "NPRFaceBakeLibrary.h"
#include "NPRFaceEditorOptions.h"
#include "NPRModulationEditorLibrary.h"
#include "NPRStyleBindingComponent.h"
#include "NPRStyleProfile.h"
#include "PropertyEditorModule.h"
#include "ScopedTransaction.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSplitter.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    TSharedRef<SWidget> Button(const TCHAR* Label, TFunction<void()> Action)
    {
        return SNew(SButton).Text(FText::FromString(Label)).OnClicked_Lambda([Action = MoveTemp(Action)]
        {
            Action();
            return FReply::Handled();
        });
    }

    TSharedRef<SWidget> GroupLabel(const TCHAR* Label)
    {
        return SNew(SBox).VAlign(VAlign_Center).Padding(FMargin(10, 0, 0, 0))
            [SNew(STextBlock).Text(FText::FromString(Label)).ColorAndOpacity(FSlateColor::UseSubduedForeground())];
    }

    UNPRStyleBindingComponent* FindBinding(AActor* Actor, UMeshComponent* Mesh, int32 Slot)
    {
        if (!IsValid(Actor)) return nullptr;
        UNPRStyleBindingComponent* First = nullptr;
        for (auto* Binding : TInlineComponentArray<UNPRStyleBindingComponent*>(Actor))
        {
            if (Binding->FindFace(Mesh, Slot)) return Binding;
            if (!First) First = Binding;
        }
        return First;
    }
}

struct SNPRFaceEditor::FImpl
{
    struct FDraft
    {
        TStrongObjectPtr<UNPRFaceEditorOptions> Options;
        FNPRFaceParameters Previous;
        TWeakObjectPtr<UNPRStyleProfile> PreviousProfile;
    };

    TSharedPtr<FNPRCharacterPreview> Preview;
    TSharedPtr<IDetailsView> Details;
    TSharedPtr<SVerticalBox> Slots;
    FNPRMaterialSlotIsolation Isolation;
    TWeakObjectPtr<AActor> Actor;
    TWeakObjectPtr<UMeshComponent> Mesh;
    TWeakObjectPtr<UMeshComponent> OldCopy;
    TStrongObjectPtr<UNPRStyleBindingComponent> PreviewBinding;
    TMap<TWeakObjectPtr<UMeshComponent>, TMap<int32, FDraft>> Drafts;
    int32 Slot = INDEX_NONE;
    FString Status;
    bool bChanging = false;
    FDelegateHandle UndoHandle;
    FDelegateHandle WorldCleanupHandle;
    /** Content folder that receives baked atlases. Automation redirects it away from user content. */
    FString BakeFolder = TEXT("/Game/NPR/Face");

    /** Drop every strong reference into a level that the editor is unloading. */
    void ForgetWorld(UWorld* World)
    {
        const auto InWorld = [World](const AActor* Candidate) { return Candidate && Candidate->GetWorld() == World; };
        for (auto& ByMesh : Drafts)
        {
            for (auto& BySlot : ByMesh.Value)
            {
                if (auto* O = BySlot.Value.Options.Get())
                {
                    if (InWorld(O->KeyLight)) O->KeyLight = nullptr;
                    if (InWorld(O->SecondBakeActor)) O->SecondBakeActor = nullptr;
                }
            }
        }
        if (InWorld(Actor.Get())) ReadActor(nullptr);
    }
    TOptional<FVector> PreviewLight;

    FDraft* Current()
    {
        auto* BySlot = Drafts.Find(Mesh);
        return BySlot ? BySlot->Find(Slot) : nullptr;
    }

    void ReleasePreview()
    {
        if (PreviewBinding)
        {
            PreviewBinding->RestoreMaterials();
            PreviewBinding->UnregisterComponent();
            PreviewBinding.Reset();
        }
        OldCopy.Reset();
        if (Mesh.IsValid())
        {
            Preview->SetMaterialOverride(Mesh.Get(), Slot, nullptr);
        }
    }

    FNPRFaceSlot Settings(const UNPRFaceEditorOptions& O, UMeshComponent* Target) const
    {
        FNPRFaceSlot S;
        S.Mesh = Target;
        S.Slot = Slot;
        S.Profile = O.Profile;
        S.Overrides.Values = O.Parameters;
        S.Overrides.Fields = O.LocalFields;
        S.HeadSocketOrBone = O.HeadSocketOrBone;
        S.HeadFrame = O.HeadFrame;
        S.KeyLight = O.KeyLight;
        S.FallbackLight = O.FallbackLight;
        S.PoseA = O.PoseA;
        S.PoseB = O.PoseB;
        S.DebugView = O.DebugView;
        return S;
    }

    void Inherit(FDraft& Draft)
    {
        auto& O = *Draft.Options;
        FNPRFaceParameters Result;
        FNPRFaceOverride Patch;
        Patch.Values = O.Parameters;
        Patch.Fields = O.LocalFields;
        if (O.Profile ? O.Profile->ResolveFaceParameters(Patch, Result, Status)
            : Patch.Resolve(FNPRFaceParameters{}, Result, Status))
        {
            O.Parameters = Result;
        }
        Draft.PreviousProfile = O.Profile;
        Draft.Previous = O.Parameters;
    }

    void Select(UMeshComponent* Target, int32 Index)
    {
        if (!IsValid(Target) || Target->GetOwner() != Actor.Get()
            || Index < 0 || Index >= Target->GetNumMaterials())
        {
            return;
        }
        if (Target != Mesh.Get() || Index != Slot)
        {
            ReleasePreview();
            Isolation.Clear(*Preview);
        }
        Mesh = Target;
        Slot = Index;
        FDraft& Draft = Drafts.FindOrAdd(Mesh).FindOrAdd(Index);
        if (!Draft.Options)
        {
            Draft.Options.Reset(NewObject<UNPRFaceEditorOptions>(GetTransientPackage(), NAME_None, RF_Transactional));
            auto& O = *Draft.Options;
            O.BakeGrid.YawDegrees.Reset();
            for (int32 Key = -8; Key <= 8; ++Key) O.BakeGrid.YawDegrees.Add(22.5f * Key);
            O.BakeGrid.PitchDegrees = {-90.f, -45.f, 0.f, 45.f, 90.f};
            O.BakeGrid.UVLayout = Target->GetMaterialSlotNames().IsValidIndex(Index)
                ? Target->GetMaterialSlotNames()[Index] : FName(TEXT("FaceUV"));
            if (const auto* Binding = FindBinding(Actor.Get(), Target, Index))
            {
                if (const auto* Saved = Binding->FindFace(Target, Index))
                {
                    O.Profile = Saved->Profile;
                    O.Parameters = Saved->Overrides.Values;
                    O.LocalFields = Saved->Overrides.Fields;
                    O.HeadSocketOrBone = Saved->HeadSocketOrBone;
                    O.HeadFrame = Saved->HeadFrame;
                    O.KeyLight = Saved->KeyLight;
                    O.FallbackLight = Saved->FallbackLight;
                    O.PoseA = Saved->PoseA;
                    O.PoseB = Saved->PoseB;
                    O.DebugView = Saved->DebugView;
                }
            }
            Inherit(Draft);
        }
        Details->SetObject(Draft.Options.Get());
        Preview->SelectRegion(Target, Index);
        Update();
    }

    void ReadActor(AActor* NewActor)
    {
        if (NewActor == Actor.Get() && Mesh.IsValid()) return;
        ReleasePreview();
        Mesh.Reset();
        Slot = INDEX_NONE;
        Actor = NewActor;
        PreviewLight.Reset();
        Slots->ClearChildren();
        Details->SetObject(nullptr);
        Isolation.Clear(*Preview);
        Preview->ClearMaterialOverrides();
        Preview->LoadActor(NewActor);
        Status = TEXT("在关卡中选中角色后，点“读取角色”。");
        if (!IsValid(NewActor)) return;
        const auto Rows = UNPRModulationEditorLibrary::GetMeshEffects(NewActor);
        TSet<const UMeshComponent*> Meshes;
        for (const auto& Row : Rows) Meshes.Add(Row.Mesh);
        for (const auto& Row : Rows)
        {
            const TWeakObjectPtr<UMeshComponent> Target = Row.Mesh;
            const int32 Index = Row.SlotIndex;
            // Slot names are what artists see in the mesh editor; the component only matters with several meshes.
            FString Label = FString::Printf(TEXT("%d  %s"), Index, *Row.SlotName.ToString());
            if (Meshes.Num() > 1) Label = Row.Mesh->GetName() + TEXT(" · ") + Label;
            Slots->AddSlot().AutoHeight().Padding(0, 2)
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().FillWidth(1.f)[Button(*Label, [this, Target, Index] { Select(Target.Get(), Index); })]
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0)
                [
                    SNew(SCheckBox)
                    .IsChecked_Lambda([this, Target, Index]
                    {
                        return Isolation.IsIsolated(Target.Get(), Index) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
                    })
                    .OnCheckStateChanged_Lambda([this, Target, Index](ECheckBoxState State)
                    {
                        Isolation.Set(*Preview, Target.Get(), Index, State == ECheckBoxState::Checked);
                    })
                    [SNew(STextBlock).Text(FText::FromString(TEXT("隔离")))]
                ]
            ];
        }
        if (!Rows.IsEmpty()) Select(Rows[0].Mesh, Rows[0].SlotIndex);
    }

    void Update()
    {
        auto* Draft = Current();
        UMeshComponent* Copy = Mesh.IsValid() ? Preview->FindPreviewMesh(Mesh.Get()) : nullptr;
        if (!Draft || !IsValid(Copy)) return;
        if (OldCopy.Get() != Copy || !PreviewBinding)
        {
            ReleasePreview();
            Copy = Preview->FindPreviewMesh(Mesh.Get());
            if (!IsValid(Copy) || !IsValid(Copy->GetOwner())) return;
            OldCopy = Copy;
            PreviewBinding.Reset(NewObject<UNPRStyleBindingComponent>(Copy->GetOwner(), NAME_None, RF_Transient));
            PreviewBinding->RegisterComponent();
        }
        const auto& O = *Draft->Options;
        auto S = Settings(O, Copy);
        if (PreviewLight.IsSet())
        {
            S.KeyLight = nullptr;
            S.FallbackLight = PreviewLight.GetValue();
        }
        if (!PreviewBinding->ConfigureFace(S, Status)) return;
        UMaterialInterface* Variant = PreviewBinding->GetOwnedMaterial(Copy, Slot);
        Preview->SetMaterialOverride(Mesh.Get(), Slot, Variant);
        if (Status.IsEmpty()) Status = Variant ? TEXT("正在预览。") : TEXT("全部效果关闭，显示原材质。");
    }

    void Change()
    {
        auto* Draft = Current();
        if (!Draft || bChanging) return;
        TGuardValue<bool> Guard(bChanging, true);
        auto& O = *Draft->Options;
        if (Draft->PreviousProfile.Get() != O.Profile)
        {
            Inherit(*Draft);
            Details->ForceRefresh();
        }
        else
        {
            for (TFieldIterator<FProperty> It(FNPRFaceParameters::StaticStruct()); It; ++It)
            {
                if (!It->Identical_InContainer(&O.Parameters, &Draft->Previous))
                    O.LocalFields.Add(It->GetFName());
            }
            Draft->Previous = O.Parameters;
        }
        Update();
    }

    void Reset()
    {
        if (auto* Draft = Current())
        {
            const FScopedTransaction Transaction(NSLOCTEXT("NPR", "ResetFace", "恢复 Face 风格继承"));
            Draft->Options->Modify();
            Draft->Options->LocalFields.Reset();
            Inherit(*Draft);
            Details->ForceRefresh();
            Update();
        }
    }

    void Preset(ENPRFacePreset P)
    {
        if (auto* Draft = Current())
        {
            const FScopedTransaction Transaction(NSLOCTEXT("NPR", "FacePreset", "套用 Face 组合预设"));
            Draft->Options->Modify();
            Draft->Options->Parameters.ApplyPreset(P);
            Change();
            Details->ForceRefresh();
        }
    }

    void Apply()
    {
        auto* Draft = Current();
        if (!Draft || !Mesh.IsValid() || !Actor.IsValid()) return;
        FScopedTransaction Transaction(NSLOCTEXT("NPR", "ApplyFace", "保存 Face 材质槽配置"));
        if (!UNPRModulationEditorLibrary::InstallFaceBinding(Settings(*Draft->Options, Mesh.Get()), Status))
        {
            Transaction.Cancel();
            return;
        }
        if (Status.IsEmpty()) Status = TEXT("已应用，请保存关卡。");
    }

    void Bake(bool bPainted)
    {
        auto* Draft = Current();
        if (!Draft || !Mesh.IsValid()) return;
        auto& O = *Draft->Options;
        const FString Path = BakeFolder / TEXT("DA_FaceAtlas_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
        UNPRFaceDistanceAtlas* Atlas = nullptr;
        if (bPainted)
        {
            TArray<UTexture2D*> Masks;
            for (const auto& Mask : O.PaintedMasks) Masks.Add(Mask.Get());
            Atlas = UNPRFaceBakeLibrary::BakePaintedFaceAtlas(Path, O.BakeGrid, Masks, O.PaintedReceiver, 0.5f, Status);
        }
        else
        {
            const auto MakePose = [&O, this](UMeshComponent* Component)
            {
                FNPRFaceBakePose Pose;
                Pose.Mesh = Component;
                Pose.Slot = Slot;
                Pose.HeadFrame = O.HeadFrame;
                if (Component->DoesSocketExist(O.HeadSocketOrBone))
                    Pose.HeadFrame *= Component->GetSocketTransform(O.HeadSocketOrBone, RTS_Component);
                Pose.HeadFrame.SetScale3D(FVector::OneVector);
                Pose.bUseFrontmostUV = O.bUseFrontmostUV;
                Pose.CornerRoundingUV = O.CornerRoundingUV;
                return Pose;
            };
            FNPRFaceDistanceGrid Grid = O.BakeGrid;
            TArray<FNPRFaceBakePose> Poses{MakePose(Mesh.Get())};
            if (IsValid(O.SecondBakeActor))
            {
                auto* First = Cast<USkeletalMeshComponent>(Mesh.Get());
                USkeletalMeshComponent* Second = nullptr;
                if (First && O.SecondBakeActor != Actor.Get() && O.SecondBakeActor->GetWorld() == First->GetWorld())
                {
                    for (auto* Candidate : TInlineComponentArray<USkeletalMeshComponent*>(O.SecondBakeActor))
                    {
                        if (Candidate->GetSkeletalMeshAsset() != First->GetSkeletalMeshAsset()) continue;
                        if (Second)
                        {
                            Status = TEXT("第二姿态角色有多个相同网格，请选择仅含一个匹配网格的角色。");
                            return;
                        }
                        Second = Candidate;
                    }
                }
                if (!Second || !Second->IsRegistered()
                    || (!O.HeadSocketOrBone.IsNone() && !Second->DoesSocketExist(O.HeadSocketOrBone)))
                {
                    Status = TEXT("请选择同一关卡中使用相同骨骼网格和头部骨骼的第二姿态角色。");
                    return;
                }
                if (Grid.Poses.Num() == 1)
                    Grid.Poses.Add(Grid.Poses[0] == TEXT("Expression") ? FName(TEXT("PoseB")) : FName(TEXT("Expression")));
                if (Grid.Poses.Num() != 2)
                {
                    Status = TEXT("双姿态网格烘焙需要两个姿态名称。");
                    return;
                }
                Poses.Add(MakePose(Second));
            }
            Atlas = UNPRFaceBakeLibrary::BakeMeshFaceAtlas(Path, Grid, Poses, O.BakeResolution,
                0.12f, 0.015f, Status);
            if (Atlas)
            {
                O.PoseA = Grid.Poses[0];
                O.PoseB = Grid.Poses.Num() == 2 ? Grid.Poses[1] : NAME_None;
            }
        }
        if (!Atlas) return;
        O.Parameters.MultiAtlas = Atlas;
        O.Parameters.bEnableMulti = true;
        O.Parameters.MultiWeight = 1.f;
        O.DebugView = ENPRFaceDebugView::DistanceField;
        Change();
        Details->ForceRefresh();
        Status = FString::Printf(TEXT("图集已保存：%s"), *Path);
    }
};

SNPRFaceEditor::SNPRFaceEditor() = default;
SNPRFaceEditor::~SNPRFaceEditor()
{
    if (Impl)
    {
        FEditorDelegates::PostUndoRedo.Remove(Impl->UndoHandle);
        FWorldDelegates::OnWorldCleanup.Remove(Impl->WorldCleanupHandle);
    }
}

void SNPRFaceEditor::Construct(const FArguments&)
{
    Impl = MakeUnique<FImpl>();
    Impl->Preview = MakeNPRCharacterPreview();
    Impl->Preview->SetRegionPicked([this](UMeshComponent* M, int32 I, int32) { Impl->Select(M, I); });
    FDetailsViewArgs Args;
    Args.bAllowSearch = true;
    Args.bHideSelectionTip = true;
    Impl->Details = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor").CreateDetailView(Args);
    Impl->Details->OnFinishedChangingProperties().AddLambda([this](const FPropertyChangedEvent&) { Impl->Change(); });
    Impl->WorldCleanupHandle = FWorldDelegates::OnWorldCleanup.AddLambda([this](UWorld* World, bool, bool)
    {
        Impl->ForgetWorld(World);
    });
    Impl->UndoHandle = FEditorDelegates::PostUndoRedo.AddLambda([this]
    {
        if (auto* Draft = Impl->Current())
        {
            Draft->Previous = Draft->Options->Parameters;
            Draft->PreviousProfile = Draft->Options->Profile;
            Impl->Details->ForceRefresh();
            Impl->Update();
        }
    });
    auto Controls = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(6, 4))
        + SWrapBox::Slot()[Button(TEXT("读取角色"), [this] { SyncSelection(); })]
        + SWrapBox::Slot()[Button(TEXT("应用"), [this] { Impl->Apply(); })]
        + SWrapBox::Slot()[Button(TEXT("恢复继承"), [this] { Impl->Reset(); })]
        + SWrapBox::Slot()[GroupLabel(TEXT("烘焙"))]
        + SWrapBox::Slot()[Button(TEXT("网格姿态"), [this] { Impl->Bake(false); })]
        + SWrapBox::Slot()[Button(TEXT("手绘图"), [this] { Impl->Bake(true); })]
        + SWrapBox::Slot()[GroupLabel(TEXT("预览"))]
        + SWrapBox::Slot()[Button(TEXT("转动灯光"), [this]
            {
                const FVector L = Impl->PreviewLight.Get(FVector::ForwardVector);
                Impl->PreviewLight = FRotator(0, 45, 0).RotateVector(L);
                Impl->Update();
            })]
        + SWrapBox::Slot()[GroupLabel(TEXT("预设"))];
    for (const auto& Entry : {
        TPair<const TCHAR*, ENPRFacePreset>(TEXT("Texture"), ENPRFacePreset::Texture),
        TPair<const TCHAR*, ENPRFacePreset>(TEXT("Normal"), ENPRFacePreset::Normal),
        TPair<const TCHAR*, ENPRFacePreset>(TEXT("SDF"), ENPRFacePreset::SDF),
        TPair<const TCHAR*, ENPRFacePreset>(TEXT("Multi-SDF"), ENPRFacePreset::MultiSDF),
        TPair<const TCHAR*, ENPRFacePreset>(TEXT("Hybrid"), ENPRFacePreset::Hybrid),
        TPair<const TCHAR*, ENPRFacePreset>(TEXT("SkinLit"), ENPRFacePreset::SkinLit)})
    {
        Controls->AddSlot()[Button(Entry.Key, [this, P = Entry.Value] { Impl->Preset(P); })];
    }
    ChildSlot
    [
        SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().Padding(12, 6)[Controls]
        + SVerticalBox::Slot().FillHeight(1.f)
        [
            SNew(SSplitter)
            + SSplitter::Slot().Value(0.30f)[Impl->Details.ToSharedRef()]
            + SSplitter::Slot().Value(0.52f)[Impl->Preview->Widget()]
            + SSplitter::Slot().Value(0.18f)
            [SNew(SScrollBox) + SScrollBox::Slot()[SAssignNew(Impl->Slots, SVerticalBox)]]
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(12, 6)
        [SNew(STextBlock).Text_Lambda([this] { return FText::FromString(Impl->Status); }).AutoWrapText(true)]
    ];
}

void SNPRFaceEditor::SyncSelection()
{
    auto* Selection = GEditor ? GEditor->GetSelectedActors() : nullptr;
    Impl->ReadActor(Selection && Selection->Num() == 1 ? Selection->GetTop<AActor>() : nullptr);
}

void SNPRFaceEditor::EditTarget(UMeshComponent* Mesh, int32 Slot)
{
    if (!IsValid(Mesh)) return;
    Impl->ReadActor(Mesh->GetOwner());
    Impl->Select(Mesh, Slot);
}

TSharedPtr<FNPRCharacterPreview> SNPRFaceEditor::GetPreview() const
{
    return Impl->Preview;
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"
#include "FileHelpers.h"
#include "Animation/SkeletalMeshActor.h"
#include "Subsystems/EditorAssetSubsystem.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Widgets/SWindow.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNPRFaceDualPoseWorkspaceTest, "NPR.Face.DualPoseWorkspace",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)

bool FNPRFaceDualPoseWorkspaceTest::RunTest(const FString&)
{
    auto* Asset = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/EndfieldRender/Character/Qianyu/SKM_Chen"));
    auto* Animation = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/EndfieldRender/Character/Qianyu/SKM_Qianyu_Anim"));
    if (!TestTrue(TEXT("Chen and its test animation are available"), Asset && Animation)) return false;
    // A previous test may leave a selection whose typed elements belong to a destroyed world.
    GEditor->SelectNone(false, true, false);
    // Each run replaces the previous fixture instead of adding new assets under user content.
    const FString Folder = TEXT("/Game/NPR/Validation/FaceDualPose");
    if (auto* Assets = GEditor->GetEditorSubsystem<UEditorAssetSubsystem>())
    {
        for (const FString& Old : Assets->ListAssets(Folder, false))
        {
            if (FPackageName::ObjectPathToPackageName(Old).Contains(TEXT("DA_FaceAtlas_"))) Assets->DeleteAsset(Old);
        }
    }
    UWorld* World = UEditorLoadingAndSavingUtils::NewBlankMap(false);
    if (!TestNotNull(TEXT("Editor test world"), World)) return false;
    auto* A = World->SpawnActor<ASkeletalMeshActor>();
    auto* B = World->SpawnActor<ASkeletalMeshActor>();
    A->SetActorLabel(TEXT("Chen — Pose A"));
    B->SetActorLabel(TEXT("Chen — Pose B"));
    B->SetActorLocation(FVector(220, 0, 0));
    auto* Mesh = A->GetSkeletalMeshComponent();
    for (auto* Component : {Mesh, B->GetSkeletalMeshComponent()})
    {
        Component->SetSkeletalMeshAsset(Asset);
        Component->PlayAnimation(Animation, false);
        Component->SetPosition(Component == Mesh ? 0.f : 0.8f, false);
        Component->TickAnimation(0.f, false);
        Component->RefreshBoneTransforms();
    }
    int32 FaceSlot = INDEX_NONE;
    for (int32 I = 0; I < Mesh->GetNumMaterials(); ++I)
    {
        if (auto* Material = Mesh->GetMaterial(I); Material && Material->GetFName() == TEXT("MI_Chen_Face"))
            FaceSlot = I;
    }
    if (!TestTrue(TEXT("Chen Face slot identified"), FaceSlot != INDEX_NONE)) return false;
    const auto Panel = SNew(SNPRFaceEditor);
    Panel->Impl->BakeFolder = Folder;
    Panel->EditTarget(Mesh, FaceSlot);
    auto* Draft = Panel->Impl->Current();
    if (!TestNotNull(TEXT("Face workspace opened at the selected slot"), Draft)) return false;
    auto& Options = *Draft->Options;
    Options.HeadFrame = FTransform(FRotator(0, 90, 0), FVector(0, 0, 152.8));
    Options.BakeResolution = FIntPoint(96, 96);
    Options.bUseFrontmostUV = true;
    Options.SecondBakeActor = B;
    Panel->Impl->Bake(false);
    auto* Atlas = Options.Parameters.MultiAtlas.Get();
    if (!TestNotNull(*Panel->Impl->Status, Atlas)) return false;
    TestEqual(TEXT("Both pose names selected"), Options.PoseB, FName(TEXT("Expression")));
    TestEqual(TEXT("Saved atlas holds two poses"), Atlas->Grid.Poses.Num(), 2);
    TestEqual(TEXT("Preview displays distance field"), Options.DebugView, ENPRFaceDebugView::DistanceField);
    const auto Window = SNew(SWindow).Title(FText::FromString(TEXT("Face — Dual Pose"))).ClientSize(FVector2D(1450, 900))[Panel];
    auto& Slate = FSlateApplication::Get();
    Slate.AddWindow(Window);
    Panel->Impl->Details->SetSearchText(FText::FromString(TEXT("第二姿态")));
    Slate.Tick();
    TArray<FColor> Pixels;
    FIntVector Size;
    if (TestTrue(TEXT("Face workspace screenshot captured"), Slate.TakeScreenshot(Window, Pixels, Size)))
    {
        TArray64<uint8> PNG;
        FImageUtils::PNGCompressImageArray(Size.X, Size.Y, Pixels, PNG);
        const FString Directory = FPaths::ProjectSavedDir() / TEXT("FaceDualPoseWorkspace");
        IFileManager::Get().MakeDirectory(*Directory, true);
        TestTrue(TEXT("Real workspace pixels saved"), FFileHelper::SaveArrayToFile(PNG, *(Directory / TEXT("Workspace.png"))));
    }
    Options.DebugView = ENPRFaceDebugView::Beauty;
    Options.Parameters.PoseBlend = .5f;
    Panel->Impl->Change();
    Panel->Impl->Apply();
    const auto* Binding = FindBinding(A, Mesh, FaceSlot);
    const auto* Saved = Binding ? Binding->FindFace(Mesh, FaceSlot) : nullptr;
    TestTrue(TEXT("Apply retains both named poses in the actor binding"), Saved && Saved->PoseA == Options.PoseA && Saved->PoseB == Options.PoseB);
    // Release the panel and its preview before the level is saved or replaced by the next test.
    Panel->Impl->ReadActor(nullptr);
    Slate.DestroyWindowImmediately(Window);
    const FString MapPath = Folder / TEXT("L_FaceDualPose");
    if (!TestTrue(TEXT("Save map with dual-pose binding"), UEditorLoadingAndSavingUtils::SaveMap(World, MapPath)))
        return false;
    return TestTrue(TEXT("Record saved map for the fresh editor reopen test"),
        FFileHelper::SaveStringToFile(MapPath, *(FPaths::ProjectSavedDir() / TEXT("FaceDualPoseWorkspace/Map.txt"))));
}
#endif
