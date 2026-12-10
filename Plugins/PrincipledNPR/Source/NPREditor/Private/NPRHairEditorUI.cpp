#include "NPRHairEditorUI.h"

#include "AssetToolsModule.h"
#include "Components/MeshComponent.h"
#include "Editor.h"
#include "Engine/Selection.h"
#include "Engine/Texture2D.h"
#include "Factories/DataAssetFactory.h"
#include "FileHelpers.h"
#include "IDetailsView.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/NotifyHook.h"
#include "Misc/PackageName.h"
#include "NPRCharacterPreview.h"
#include "NPRHairEditorOptions.h"
#include "NPRHairMaterialBuilder.h"
#include "NPRModulationEditorLibrary.h"
#include "NPRRimMaterialBuilder.h"
#include "PropertyEditorModule.h"
#include "ScopedTransaction.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSplitter.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

struct SNPRHairEditor::FImpl : FNotifyHook
{
    struct FDraft
    {
        TStrongObjectPtr<UNPRHairEditorOptions> Options;
        TStrongObjectPtr<UMaterialInstanceConstant> Prepared;
        TStrongObjectPtr<UMaterialInstanceDynamic> MID;
        TWeakObjectPtr<UMaterialInterface> Source;
        TSet<FName> OverrideFields;
    };

    TWeakObjectPtr<AActor> Actor;
    TWeakObjectPtr<UMeshComponent> Mesh;
    int32 Slot = INDEX_NONE;
    TMap<TWeakObjectPtr<UMeshComponent>, TMap<int32, FDraft>> Drafts;
    TSharedPtr<FNPRCharacterPreview> Preview;
    FNPRMaterialSlotIsolation Isolation;
    TSharedPtr<IDetailsView> Details;
    uint8 PreviewChannel = 0;
    TSharedPtr<SVerticalBox> Targets;
    FDelegateHandle Undo;
    FString Status;
    bool bPending = false;
    double NextUpdate = 0;
    FVector LastPreviewLight = FVector::ZeroVector;

    void UpdatePreviewLighting(const FVector& Direction, UMaterialInstanceDynamic& MID) const
    {
        MID.SetVectorParameterValue(NPRHairMaterial::Parameter(TEXT("PreviewLight")),
            FLinearColor(Direction.X, Direction.Y, Direction.Z, 0));
    }

    void SyncPreviewLighting()
    {
        const FVector Direction = Preview->PreviewSurfaceToLight();
        if (LastPreviewLight.Equals(Direction)) return;
        LastPreviewLight = Direction;
        for (auto& MeshDrafts : Drafts)
        {
            for (auto& Entry : MeshDrafts.Value)
            {
                if (Entry.Value.MID && Entry.Value.Options->Parameters.UsesDirectionalLight())
                {
                    UpdatePreviewLighting(Direction, *Entry.Value.MID);
                }
            }
        }
    }

    void NotifyPostChange(const FPropertyChangedEvent& Event, FProperty*) override
    {
        if (Event.GetMemberPropertyName() != GET_MEMBER_NAME_CHECKED(UNPRHairEditorOptions, Profile)) bPending = true;
    }

    static UNPRStyleBindingComponent* Binding(UMeshComponent* Mesh, int32 Slot)
    {
        if (!IsValid(Mesh)) return nullptr;
        for (auto* Component : TInlineComponentArray<UNPRStyleBindingComponent*>(Mesh->GetOwner()))
        {
            if (Component->FindHair(Mesh, Slot) || Component->GetOwnedMaterial(Mesh, Slot)) return Component;
        }
        return nullptr;
    }

    FDraft* Current()
    {
        auto* Slots = Drafts.Find(Mesh);
        return Slots ? Slots->Find(Slot) : nullptr;
    }

    void LoadActor(AActor* Selected)
    {
        if (Actor == Selected && Mesh.IsValid()) return;
        bPending = false;
        Actor = Selected;
        Mesh.Reset();
        Slot = INDEX_NONE;
        Drafts.Reset();
        Details->SetObject(nullptr);
        Isolation.Clear(*Preview);
        Preview->ClearMaterialOverrides();
        Preview->LoadActor(Selected);
        Targets->ClearChildren();
        Status = TEXT("选中一个有网格的角色，再选择 Hair 材质槽。");
        const auto Rows = UNPRModulationEditorLibrary::GetMeshEffects(Selected);
        for (const auto& Row : Rows)
        {
            const TWeakObjectPtr<UMeshComponent> Target = Row.Mesh;
            const int32 Index = Row.SlotIndex;
            const FText Label = FText::FromString(FString::Printf(TEXT("%s · [%d] %s"),
                *Row.Mesh->GetName(), Index, *Row.SlotName.ToString()));
            Targets->AddSlot().AutoHeight().Padding(0, 2)
            [SNew(SHorizontalBox)
                + SHorizontalBox::Slot().FillWidth(1.f)
                [SNew(SButton).Text(Label)
                    .ButtonColorAndOpacity_Lambda([this, Target, Index]
                    {
                        return Mesh == Target && Slot == Index ? FLinearColor(1.f, .55f, .12f) : FLinearColor::White;
                    })
                    .OnClicked_Lambda([this, Target, Index] { Select(Target.Get(), Index); return FReply::Handled(); })]
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0)
                [SNew(SCheckBox)
                    .IsChecked_Lambda([this, Target, Index]
                    {
                        return Isolation.IsIsolated(Target.Get(), Index) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
                    })
                    .OnCheckStateChanged_Lambda([this, Target, Index](ECheckBoxState State)
                    {
                        Isolation.Set(*Preview, Target.Get(), Index, State == ECheckBoxState::Checked);
                    })
                    [SNew(STextBlock).Text(FText::FromString(TEXT("隔离")))]]];
        }
        if (!Rows.IsEmpty()) Select(Rows[0].Mesh, Rows[0].SlotIndex);
    }

    void Select(UMeshComponent* Target, int32 Index)
    {
        if (!IsValid(Target) || Target->GetOwner() != Actor || Index < 0 || Index >= Target->GetNumMaterials()) return;
        if (bPending) Update();
        Mesh = Target;
        Slot = Index;
        FDraft& Draft = Drafts.FindOrAdd(Target).FindOrAdd(Index);
        if (!Draft.Options)
        {
            Draft.Options.Reset(NewObject<UNPRHairEditorOptions>(GetTransientPackage(), NAME_None, RF_Transactional));
            Draft.Source = Target->GetMaterial(Index);
            if (auto* Component = Binding(Target, Index))
            {
                if (const auto* Saved = Component->FindHair(Target, Index))
                {
                    if (!Saved->Resolve(Draft.Options->Parameters, Status)) Draft.Options->Parameters = Saved->Parameters;
                    Draft.Options->Profile = Saved->Profile;
                    Draft.OverrideFields = Saved->OverrideFields;
                }
            }
        }
        Details->SetObject(Draft.Options.Get());
        Preview->SelectRegion(Target, Index);
    }

    bool Update()
    {
        bPending = false;
        auto* Draft = Current();
        auto* Target = Mesh.Get();
        if (!Draft || !Target) return false;
        const auto& Values = Draft->Options->Parameters;
        if (!Values.Validate(Status)) return false;
        auto* CurrentSource = Target->GetMaterial(Slot);
        if (!IsValid(CurrentSource) || Draft->Source != CurrentSource)
        {
            Status = TEXT("材质已经改变，请重新读取选中角色。");
            return false;
        }
        if (!Values.bEnabled && !Draft->MID && !FNPRHairParameters::Supports(CurrentSource))
        {
            Preview->SetMaterialOverride(Target, Slot, nullptr);
            Status = TEXT("启用 Hair 后可预览所选模型。");
            return true;
        }
        if (Draft->MID && !Values.SupportsSetup(Draft->MID.Get()))
        {
            Draft->MID.Reset();
            Draft->Prepared.Reset();
        }
        if (!Draft->MID)
        {
            auto* CurrentMID = Cast<UMaterialInstanceDynamic>(CurrentSource);
            UMaterialInterface* Parent = CurrentMID ? CurrentMID->Parent.Get() : CurrentSource;
            if (!Values.SupportsSetup(Parent))
            {
                auto* Component = Binding(Target, Slot);
                const auto* Saved = Component ? Component->FindHair(Target, Slot) : nullptr;
                UMaterialInterface* Source = Saved ? Saved->Source.Get() : CurrentSource;
                Draft->Prepared.Reset(NPRHairMaterialBuilder::Build(Source, Status, Values.Model, Values.bFaceShadowOverlay,
                    Values.Bangs.Coverage > 0.f));
                if (!Draft->Prepared) return false;
                Parent = Draft->Prepared.Get();
            }
            Draft->MID.Reset(UMaterialInstanceDynamic::Create(Parent, GetTransientPackage()));
            if (!Draft->MID) return false;
            if (CurrentMID) Draft->MID->CopyParameterOverrides(CurrentMID);
        }
        if (!Values.Apply(*Draft->MID, Status)) return false;
        if (Values.UsesDirectionalLight())
        {
            UpdatePreviewLighting(Preview->PreviewSurfaceToLight(), *Draft->MID);
        }
        Draft->MID->SetScalarParameterValue(NPRHairMaterial::Parameter(TEXT("PreviewChannel")), PreviewChannel);
        Preview->SetMaterialOverride(Target, Slot, Draft->MID.Get());
        Status = TEXT("已更新预览。应用后保存关卡可恢复此材质槽。");
        return true;
    }

    void Replace(const FNPRHairParameters& Values, const FText& Text, bool bResetOverrides)
    {
        auto* Draft = Current();
        if (!Draft) return;
        const FScopedTransaction Transaction(Text);
        Draft->Options->Modify();
        Draft->Options->Parameters = Values;
        if (bResetOverrides) Draft->OverrideFields.Reset();
        Details->ForceRefresh();
        Update();
    }

    void LoadProfile()
    {
        const auto* Draft = Current();
        if (!Draft || !IsValid(Draft->Options->Profile))
        {
            Status = TEXT("请先选择 Style Profile。");
            return;
        }
        Replace(Draft->Options->Profile->Hair, NSLOCTEXT("NPR", "LoadHair", "读取 Hair 风格"), true);
    }

    void SaveProfile()
    {
        auto* Draft = Current();
        if (!Draft || !Draft->Options->Parameters.Validate(Status)) return;
        if (!ValidateAssets(Draft->Options->Parameters)) return;
        auto* Profile = Draft->Options->Profile.Get();
        if (!Profile)
        {
            auto* Factory = NewObject<UDataAssetFactory>();
            Factory->DataAssetClass = UNPRStyleProfile::StaticClass();
            auto& Tools = FAssetToolsModule::GetModule().Get();
            Profile = Cast<UNPRStyleProfile>(Tools.CreateAssetWithDialog(TEXT("SP_Hair"), TEXT("/Game"),
                UNPRStyleProfile::StaticClass(), Factory));
            if (!Profile) return;
        }
        {
            const FScopedTransaction Transaction(NSLOCTEXT("NPR", "SaveHair", "保存 Hair 风格"));
            Profile->Modify();
            Draft->Options->Modify();
            Profile->Hair = Draft->Options->Parameters;
            Draft->Options->Profile = Profile;
            Profile->MarkPackageDirty();
        }
        Status = UEditorLoadingAndSavingUtils::SavePackages({Profile->GetOutermost()}, true)
            ? TEXT("已保存 Hair 风格。") : TEXT("未能写入 Hair 风格资产。");
        Details->ForceRefresh();
    }

    bool ValidateAssets(const FNPRHairParameters& Values)
    {
        const auto IsSaved = [&](const UTexture2D* Texture)
        {
            if (Texture && !FPackageName::DoesPackageExist(Texture->GetOutermost()->GetName()))
            {
                Status = TEXT("先把 Hair 贴图保存为工程资产。");
                return false;
            }
            return true;
        };
        for (const auto* Texture : {Values.BaseTexture.Get(), Values.DirectionMap.Get(), Values.Occlusion.Get(),
            Values.HighlightMask.Get(), Values.HighlightRamp.Get(), Values.FirstHighlight.Texture.Get(),
            Values.SecondHighlight.Texture.Get(), Values.Bangs.Mask.Get(), Values.FaceShadow.Mask.Get()})
        {
            if (!IsSaved(Texture)) return false;
        }
        for (const auto& Layer : Values.KajiyaKay.Layers)
        {
            if (!IsSaved(Layer.Mask) || !IsSaved(Layer.Ramp) || !IsSaved(Layer.NoiseMap)) return false;
        }
        return true;
    }

    bool Apply(const FString& Destination = TEXT("/Game/NPR/Generated/Hair"))
    {
        if (!Update()) return false;
        auto* Target = Mesh.Get();
        auto* Draft = Current();
        if (!Draft || !Target || !Draft->MID) return false;
        auto* Component = Binding(Target, Slot);
        if (Component && Component->HasAnyFlags(RF_Transient))
        {
            Status = TEXT("请先保存此槽的其他效果。");
            return false;
        }
        auto* CurrentMID = Component ? Component->GetOwnedMaterial(Target, Slot) : nullptr;
        const auto* Existing = Component ? Component->FindHair(Target, Slot) : nullptr;
        FNPRHairSlot Config;
        Config.Mesh = Target;
        Config.Slot = Slot;
        Config.Parameters = Draft->Options->Parameters;
        Config.Profile = Draft->Options->Profile;
        Config.Source = Existing ? Existing->Source.Get() : CurrentMID ? CurrentMID->Parent.Get() : Target->GetMaterial(Slot);
        if (!IsValid(Config.Source) || !FPackageName::DoesPackageExist(Config.Source->GetOutermost()->GetName()) ||
            (Config.Profile && !FPackageName::DoesPackageExist(Config.Profile->GetOutermost()->GetName())))
        {
            Status = TEXT("请先保存源材质和 Style Profile。");
            return false;
        }
        if (!ValidateAssets(Config.Parameters)) return false;
        if (Config.Profile)
        {
            Config.OverrideFields = Draft->OverrideFields;
            for (TFieldIterator<FProperty> It(FNPRHairParameters::StaticStruct()); It; ++It)
            {
                if (!It->Identical_InContainer(&Config.Parameters, &Config.Profile->Hair))
                    Config.OverrideFields.Add(It->GetFName());
            }
        }
        Config.Derived = Draft->Prepared ? NPRMatCapMaterialBuilder::Bake(Draft->Prepared.Get(), Destination, Status, TEXT("Hair"))
            : Draft->MID->Parent.Get();
        if (!Config.Derived) return false;

        FScopedTransaction Transaction(NSLOCTEXT("NPR", "ApplyHair", "应用 Hair 到材质槽"));
        Actor->Modify();
        Target->Modify();
        const bool bCreated = !Component;
        if (bCreated)
        {
            Component = NewObject<UNPRStyleBindingComponent>(Actor.Get(), NAME_None, RF_Transactional);
            Actor->AddInstanceComponent(Component);
            Component->RegisterComponent();
        }
        Component->Modify();
        if (!Component->ConfigureHair(Config, Status))
        {
            if (bCreated) Component->DestroyComponent();
            Transaction.Cancel();
            return false;
        }
        Actor->MarkPackageDirty();
        Draft->MID.Reset();
        Draft->Prepared.Reset();
        Draft->Source = Target->GetMaterial(Slot);
        Draft->OverrideFields = Config.OverrideFields;
        Preview->SetMaterialOverride(Target, Slot, nullptr);
        Preview->Refresh();
        Status = TEXT("已应用 Hair。请保存关卡。");
        return true;
    }

    void Remove()
    {
        auto* Target = Mesh.Get();
        auto* Component = Binding(Target, Slot);
        if (!Component || !Component->FindHair(Target, Slot)) return;
        const FScopedTransaction Transaction(NSLOCTEXT("NPR", "RemoveHair", "恢复原 Hair 材质"));
        Actor->Modify();
        Target->Modify();
        Component->Modify();
        if (!Component->RemoveHair(Target, Slot, Status)) return;
        Actor->MarkPackageDirty();
        Details->SetObject(nullptr);
        Drafts.FindOrAdd(Target).Remove(Slot);
        Preview->SetMaterialOverride(Target, Slot, nullptr);
        Preview->Refresh();
        Select(Target, Slot);
        Status = TEXT("已恢复 Hair 应用前的材质。请保存关卡。");
    }
};

SNPRHairEditor::SNPRHairEditor() = default;
SNPRHairEditor::~SNPRHairEditor()
{
    if (Impl) FEditorDelegates::PostUndoRedo.Remove(Impl->Undo);
}

void SNPRHairEditor::Construct(const FArguments&)
{
    Impl = MakeUnique<FImpl>();
    Impl->Preview = MakeNPRCharacterPreview();
    Impl->Preview->SetRegionPicked([this](UMeshComponent* Mesh, int32 Slot, int32) { Impl->Select(Mesh, Slot); });
    FDetailsViewArgs Args;
    Args.bAllowSearch = false;
    Args.NameAreaSettings = FDetailsViewArgs::HideNameArea;
    Args.NotifyHook = Impl.Get();
    Impl->Details = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor").CreateDetailView(Args);
    Impl->Undo = FEditorDelegates::PostUndoRedo.AddLambda([this]
    {
        if (Impl->Current() && Impl->Mesh.IsValid() && Impl->Current()->Source == Impl->Mesh->GetMaterial(Impl->Slot))
        {
            Impl->bPending = true;
        }
        else
        {
            Impl->Mesh.Reset();
            SyncSelection();
        }
    });
    const auto Button = [](const TCHAR* Label, TFunction<void()> Clicked)
    {
        return SNew(SButton).Text(FText::FromString(Label))
            .OnClicked_Lambda([Clicked = MoveTemp(Clicked)] { Clicked(); return FReply::Handled(); });
    };

    ChildSlot
    [SNew(SSplitter)
        + SSplitter::Slot().Value(.36f)
        [SNew(SScrollBox)
            + SScrollBox::Slot().Padding(8)
            [SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(6, 4))
                + SWrapBox::Slot()[Button(TEXT("读取选中角色"), [this] { Impl->Mesh.Reset(); SyncSelection(); })]
                + SWrapBox::Slot()[Button(TEXT("显示全部材质"), [this] { Impl->Isolation.Clear(*Impl->Preview); })]]
            + SScrollBox::Slot().Padding(8, 0)[SAssignNew(Impl->Targets, SVerticalBox)]
            + SScrollBox::Slot().Padding(8)
            [SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(6, 4))
                + SWrapBox::Slot()[Button(TEXT("读取风格"), [this] { Impl->LoadProfile(); })]
                + SWrapBox::Slot()[Button(TEXT("保存风格"), [this] { Impl->SaveProfile(); })]
                + SWrapBox::Slot()[Button(TEXT("恢复默认值"), [this]
                {
                    if (const auto* Draft = Impl->Current())
                    {
                        FNPRHairParameters Defaults;
                        Defaults.bFaceShadowOverlay = Draft->Options->Parameters.bFaceShadowOverlay;
                        Impl->Replace(Defaults, NSLOCTEXT("NPR", "ResetHair", "恢复 Hair 默认值"), true);
                    }
                })]
                + SWrapBox::Slot()[Button(TEXT("应用到所选槽"), [this] { Impl->Apply(); })]
                + SWrapBox::Slot()[Button(TEXT("恢复原材质"), [this] { Impl->Remove(); })]]
            + SScrollBox::Slot().Padding(8)
            [SNew(STextBlock).AutoWrapText(true).Text_Lambda([this] { return FText::FromString(Impl->Status); })]
            + SScrollBox::Slot().Padding(8, 0)
            [SNew(SButton)
                .IsEnabled_Lambda([this]
                {
                    const auto* Draft = Impl->Current();
                    return Draft && Draft->Options->Parameters.bEnabled && !Draft->Options->Parameters.bFaceShadowOverlay;
                })
                .Text_Lambda([this]
                {
                    const TCHAR* Labels[] = {TEXT("预览 · 材质效果"), TEXT("预览 · 发轴 RG"), TEXT("预览 · 根梢灰阶")};
                    return FText::FromString(Labels[Impl->PreviewChannel]);
                })
                .OnClicked_Lambda([this]
                {
                    Impl->PreviewChannel = (Impl->PreviewChannel + 1) % 3;
                    Impl->Update();
                    return FReply::Handled();
                })]
            + SScrollBox::Slot().Padding(8)[Impl->Details.ToSharedRef()]]
        + SSplitter::Slot().Value(.64f)[Impl->Preview->Widget()]];
}

void SNPRHairEditor::SyncSelection()
{
    auto* Selected = GEditor && GEditor->GetSelectedActorCount() == 1
        ? Cast<AActor>(GEditor->GetSelectedActors()->GetSelectedObject(0)) : nullptr;
    Impl->LoadActor(Selected);
}

void SNPRHairEditor::EditTarget(UMeshComponent* Mesh, int32 Slot)
{
    if (!IsValid(Mesh)) return;
    Impl->LoadActor(Mesh->GetOwner());
    Impl->Select(Mesh, Slot);
}

TSharedPtr<FNPRCharacterPreview> SNPRHairEditor::GetPreview() const
{
    return Impl->Preview;
}

void SNPRHairEditor::Tick(const FGeometry& Geometry, double Time, float Delta)
{
    SCompoundWidget::Tick(Geometry, Time, Delta);
    Impl->SyncPreviewLighting();
    if (Impl->bPending && Time >= Impl->NextUpdate)
    {
        Impl->NextUpdate = Time + 1.0 / 30.0;
        Impl->Update();
    }
}
#if WITH_DEV_AUTOMATION_TESTS
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Misc/FileHelper.h"
#include "UObject/SavePackage.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNPRHairEditorTextureTest, "NPR.Hair.EditorWorkflow",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)

bool FNPRHairEditorTextureTest::RunTest(const FString&)
{
    const FString Root = TEXT("/Game/Developers/NPRHairTests/") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const FString Path = Root / TEXT("L_HairTexture");
    auto* MapPackage = CreatePackage(*Path);
    MapPackage->SetPackageFlags(PKG_ContainsMap);
    auto* World = UWorld::CreateWorld(EWorldType::Editor, false, TEXT("L_HairTexture"), MapPackage);
    World->SetFlags(RF_Public | RF_Standalone);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        World->RemoveFromRoot();
    };

    const auto Asset = []<class T>(const FString& Package, const TCHAR* Name)
    {
        return NewObject<T>(CreatePackage(*Package), Name, RF_Public | RF_Standalone | RF_Transactional);
    };
    auto* Profile = Asset.operator()<UNPRStyleProfile>(Root / TEXT("SP_HairProbe"), TEXT("SP_HairProbe"));
    auto* Source = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/DefaultMaterial.DefaultMaterial"));
    auto* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    if (!TestTrue(TEXT("Mesh and material available"), Sphere && Source)) return false;
    Profile->Hair.bEnabled = true;
    Profile->Hair.FirstHighlight.Texture = NPRHairMaterial::DefaultTexture(true);
    Profile->Hair.FirstHighlight.Strength = .4f;
    Profile->Hair.TipTint = FLinearColor(.7f, .3f, .2f);
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    Args.SaveFlags = SAVE_NoError;
    if (!TestTrue(TEXT("Hair Profile saved"), UPackage::SavePackage(Profile->GetOutermost(), Profile,
        *FPackageName::LongPackageNameToFilename(Profile->GetOutermost()->GetName(), FPackageName::GetAssetPackageExtension()), Args)))
        return false;

    FActorSpawnParameters Spawn;
    Spawn.Name = TEXT("NPRHairTextureProbe");
    auto* Actor = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator, Spawn);
    auto* First = NewObject<UStaticMeshComponent>(Actor, TEXT("HairProbe"), RF_Transactional);
    auto* Second = NewObject<UStaticMeshComponent>(Actor, TEXT("UnrelatedProbe"), RF_Transactional);
    auto* Third = NewObject<UStaticMeshComponent>(Actor, TEXT("FiberProbe"), RF_Transactional);
    auto* Fourth = NewObject<UStaticMeshComponent>(Actor, TEXT("FurProbe"), RF_Transactional);
    auto* Fifth = NewObject<UStaticMeshComponent>(Actor, TEXT("FaceShadowProbe"), RF_Transactional);
    auto* Sixth = NewObject<UStaticMeshComponent>(Actor, TEXT("BangsProbe"), RF_Transactional);
    Actor->SetRootComponent(First);
    Fourth->SetupAttachment(First);
    Fourth->SetRelativeLocation(FVector(0, 280, 0));
    Fifth->SetupAttachment(First);
    Fifth->SetRelativeLocation(FVector(0, -280, 0));
    Sixth->SetupAttachment(First);
    Sixth->SetRelativeLocation(FVector(0, 420, 0));
    Third->SetupAttachment(First);
    Third->SetRelativeLocation(FVector(0, -140, 0));
    Second->SetupAttachment(First);
    Second->SetRelativeLocation(FVector(0, 140, 0));
    for (auto* Mesh : {First, Second, Third, Fourth, Fifth, Sixth})
    {
        Mesh->SetStaticMesh(Sphere);
        Mesh->SetMaterial(0, Source);
        Actor->AddInstanceComponent(Mesh);
        Mesh->RegisterComponent();
    }

    TSharedRef<SNPRHairEditor> Panel = SNew(SNPRHairEditor);
    auto& UI = *Panel->Impl;
    Panel->EditTarget(First, 0);
    auto* Draft = UI.Current();
    if (!TestNotNull(TEXT("Hair panel selects a material slot"), Draft)) return false;
    Draft->Options->Profile = Profile;
    UI.LoadProfile();
    auto* PreviewMID = Draft->MID.Get();
    if (!TestNotNull(*UI.Status, PreviewMID)) return false;
    Draft->Options->Parameters.FirstHighlight.Strength = 0;
    Draft->Options->Parameters.Melanin = .45f;
    Draft->Options->Parameters.Backlight.Transmission = .3f;
    if (!TestTrue(*UI.Status, UI.Update() && PreviewMID == Draft->MID.Get())) return false;
    if (!TestTrue(*UI.Status, UI.Apply(Root))) return false;
    auto* Binding = SNPRHairEditor::FImpl::Binding(First, 0);
    if (!TestTrue(TEXT("Application keeps the other mesh untouched"),
        Binding && Binding->GetOwnedMaterial(First, 0) && Second->GetMaterial(0) == Source)) return false;
    const auto* Slot = Binding->FindHair(First, 0);
    if (!TestTrue(TEXT("The Hair profile and explicit layer override are saved"),
        Slot && Slot->Profile == Profile && Slot->OverrideFields.Contains(GET_MEMBER_NAME_CHECKED(FNPRHairParameters, FirstHighlight))))
        return false;
    const auto Saved = *Slot;
    Draft->Options->Parameters.Model = ENPRHairModel::KajiyaKay;
    Draft->Options->Parameters.KajiyaKay.Layers[0].Shift = -17.f;
    if (!TestTrue(*UI.Status, UI.Update() && FNPRHairParameters::SupportsModel(Draft->MID.Get(), ENPRHairModel::KajiyaKay)))
        return false;
    if (!TestTrue(*UI.Status, UI.Apply(Root))) return false;
    FNPRHairParameters Changed;
    FString Error;
    const auto* KajiyaSlot = Binding->FindHair(First, 0);
    if (!TestTrue(TEXT("Model switching preserves the prior Texture overrides and saves new Kajiya inputs"),
        KajiyaSlot && KajiyaSlot->Resolve(Changed, Error) && Changed.Model == ENPRHairModel::KajiyaKay &&
        Changed.FirstHighlight.Strength == 0 && Changed.KajiyaKay.Layers[0].Shift == -17.f &&
        Second->GetMaterial(0) == Source))
        return false;
    Draft->Options->Parameters.Model = ENPRHairModel::Marschner;
    Draft->Options->Parameters.Marschner.IOR = 1.7f;
    Draft->Options->Parameters.Marschner.Transmission = 0;
    if (!TestTrue(*UI.Status, UI.Apply(Root))) return false;
    FNPRHairParameters SavedFiber;
    const auto* FiberSlot = Binding->FindHair(First, 0);
    if (!TestTrue(TEXT("Marschner saves its controls and keeps both prior models"),
        FiberSlot && FiberSlot->Resolve(SavedFiber, Error) && SavedFiber.Model == ENPRHairModel::Marschner &&
        SavedFiber.Marschner.IOR == 1.7f && SavedFiber.Marschner.Transmission == 0.f &&
        SavedFiber.KajiyaKay.Layers[0].Shift == -17.f && SavedFiber.FirstHighlight.Strength == 0.f))
        return false;
    Draft->Options->Parameters.Model = ENPRHairModel::YanFur;
    Draft->Options->Parameters.YanFur.Cortex.IOR = 1.45f;
    Draft->Options->Parameters.YanFur.RadiusRatio = .67f;
    Draft->Options->Parameters.YanFur.ScatteredTransmission = 0;
    if (!TestTrue(*UI.Status, UI.Apply(Root))) return false;
    FNPRHairParameters SavedFur;
    const auto* FurSlot = Binding->FindHair(First, 0);
    if (!TestTrue(TEXT("Yan Fur keeps its own cortex and medulla settings and retains prior models"),
        FurSlot && FurSlot->Resolve(SavedFur, Error) && SavedFur.Model == ENPRHairModel::YanFur &&
        SavedFur.YanFur.Cortex.IOR == 1.45f && SavedFur.YanFur.RadiusRatio == .67f &&
        SavedFur.YanFur.ScatteredTransmission == 0 && SavedFur.Marschner.IOR == 1.7f &&
        SavedFur.KajiyaKay.Layers[0].Shift == -17.f && SavedFur.FirstHighlight.Strength == 0.f))
        return false;
    Draft->Options->Parameters.Model = ENPRHairModel::Texture;
    if (!TestTrue(*UI.Status, UI.Update() && FNPRHairParameters::SupportsModel(Draft->MID.Get(), ENPRHairModel::Texture)))
        return false;
    TestTrue(TEXT("Switching back preserves the Kajiya settings in the draft"),
        Draft->Options->Parameters.KajiyaKay.Layers[0].Shift == -17.f);
    UI.Remove();
    if (!TestTrue(TEXT("Removing Hair restores the original material"), First->GetMaterial(0) == Source)) return false;
    if (!TestTrue(*Error, Binding->ConfigureHair(Saved, Error))) return false;

    Panel->EditTarget(Second, 0);
    auto* SecondDraft = UI.Current();
    if (!TestNotNull(TEXT("Second mesh has its own Hair draft"), SecondDraft)) return false;
    SecondDraft->Options->Profile = Profile;
    UI.LoadProfile();
    SecondDraft->Options->Parameters = Changed;
    SecondDraft->Options->Parameters.KajiyaKay.Layers[1].Gain = 0.f;
    if (!TestTrue(*UI.Status, UI.Apply(Root))) return false;
    auto* SecondBinding = SNPRHairEditor::FImpl::Binding(Second, 0);
    if (!TestTrue(TEXT("Different models remain isolated across meshes"),
        SecondBinding && FNPRHairParameters::SupportsModel(Binding->GetOwnedMaterial(First, 0), ENPRHairModel::Texture) &&
        FNPRHairParameters::SupportsModel(SecondBinding->GetOwnedMaterial(Second, 0), ENPRHairModel::KajiyaKay)))
        return false;

    Panel->EditTarget(Third, 0);
    auto* FiberDraft = UI.Current();
    if (!TestNotNull(TEXT("Marschner has an independent slot draft"), FiberDraft)) return false;
    FiberDraft->Options->Profile = Profile;
    FiberDraft->Options->Parameters = SavedFiber;
    if (!TestTrue(*UI.Status, UI.Apply(Root))) return false;
    auto* ThirdBinding = SNPRHairEditor::FImpl::Binding(Third, 0);
    if (!TestTrue(TEXT("The level has three independent baked Hair backends"),
        ThirdBinding && FNPRHairParameters::SupportsModel(ThirdBinding->GetOwnedMaterial(Third, 0), ENPRHairModel::Marschner) &&
        FNPRHairParameters::SupportsModel(Binding->GetOwnedMaterial(First, 0), ENPRHairModel::Texture) &&
        FNPRHairParameters::SupportsModel(SecondBinding->GetOwnedMaterial(Second, 0), ENPRHairModel::KajiyaKay)))
        return false;
    Panel->EditTarget(Fourth, 0);
    auto* FurDraft = UI.Current();
    if (!TestNotNull(TEXT("Fur has an independent slot draft"), FurDraft)) return false;
    FurDraft->Options->Profile = Profile;
    FurDraft->Options->Parameters = SavedFur;
    if (!TestTrue(*UI.Status, UI.Apply(Root))) return false;
    auto* FourthBinding = SNPRHairEditor::FImpl::Binding(Fourth, 0);
    if (!TestTrue(TEXT("Yan Fur and Marschner keep distinct baked material instances"),
        FourthBinding && FNPRHairParameters::SupportsModel(FourthBinding->GetOwnedMaterial(Fourth, 0), ENPRHairModel::YanFur) &&
        FNPRHairParameters::SupportsModel(ThirdBinding->GetOwnedMaterial(Third, 0), ENPRHairModel::Marschner)))
        return false;
    auto* ShadowSource = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/EndfieldRender/Character/Common/Materials/MI_Hair_Shadow.MI_Hair_Shadow"));
    if (!TestNotNull(TEXT("Reference face shadow material"), ShadowSource)) return false;
    Fifth->SetMaterial(0, ShadowSource);
    Panel->EditTarget(Fifth, 0);
    auto* ShadowDraft = UI.Current();
    if (!TestNotNull(TEXT("Face shadow has an independent draft"), ShadowDraft)) return false;
    ShadowDraft->Options->Parameters.bEnabled = true;
    ShadowDraft->Options->Parameters.bFaceShadowOverlay = true;
    ShadowDraft->Options->Parameters.FaceShadow.Strength = .6f;
    if (!TestTrue(*UI.Status, UI.Apply(Root))) return false;
    auto* FifthBinding = SNPRHairEditor::FImpl::Binding(Fifth, 0);
    if (!TestTrue(TEXT("The face shadow is saved independently from the four Hair models"),
        FifthBinding && ShadowDraft->Options->Parameters.SupportsSetup(FifthBinding->GetOwnedMaterial(Fifth, 0)))) return false;
    auto* MaskedSource = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/EndfieldRender/Character/Qianyu/Materials/MI_Chen_Hair_Inst.MI_Chen_Hair_Inst"));
    if (!TestNotNull(TEXT("Reference masked hair material"), MaskedSource)) return false;
    Sixth->SetMaterial(0, MaskedSource);
    Panel->EditTarget(Sixth, 0);
    auto* BangsDraft = UI.Current();
    if (!TestNotNull(TEXT("Masked hair has an independent draft"), BangsDraft)) return false;
    BangsDraft->Options->Parameters.bEnabled = true;
    BangsDraft->Options->Parameters.Bangs.Coverage = .8f;
    BangsDraft->Options->Parameters.Bangs.Opacity = .3f;
    if (!TestTrue(*UI.Status, UI.Apply(Root))) return false;
    auto* SixthBinding = SNPRHairEditor::FImpl::Binding(Sixth, 0);
    if (!TestTrue(TEXT("Masked hair keeps its coverage on a distinct slot"),
        SixthBinding && BangsDraft->Options->Parameters.SupportsSetup(SixthBinding->GetOwnedMaterial(Sixth, 0)))) return false;
    for (auto* Item : {Binding, SecondBinding, ThirdBinding, FourthBinding, FifthBinding, SixthBinding})
        Item->SuspendRuntimeMaterialsForSave();
    const bool bSaved = UPackage::SavePackage(MapPackage, World,
        *FPackageName::LongPackageNameToFilename(Path, FPackageName::GetMapPackageExtension()), Args);
    for (auto* Item : {Binding, SecondBinding, ThirdBinding, FourthBinding, FifthBinding, SixthBinding})
        Item->ResumeRuntimeMaterialsAfterSave();
    const FString Marker = FPaths::ProjectSavedDir() / TEXT("NPR/Hair/TextureMap.txt");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Marker), true);
    return TestTrue(TEXT("A fresh process can load the saved level"), bSaved && FFileHelper::SaveStringToFile(Path, *Marker));
}
#endif
