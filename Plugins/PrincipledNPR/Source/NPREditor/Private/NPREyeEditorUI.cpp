#include "NPREyeEditorUI.h"
#include "Styling/AppStyle.h"

#include "AssetToolsModule.h"
#include "Components/MeshComponent.h"
#include "Factories/DataAssetFactory.h"
#include "FileHelpers.h"
#include "Editor.h"
#include "Engine/Selection.h"
#include "IDetailsView.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/NotifyHook.h"
#include "NPRCharacterPreview.h"
#include "NPREyeEditorOptions.h"
#include "NPREyeMaterial.h"
#include "NPREyeMaterialBuilder.h"
#include "NPRModulationEditorLibrary.h"
#include "NPRStyleBindingComponent.h"
#include "PropertyEditorModule.h"
#include "ScopedTransaction.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSplitter.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/Text/STextBlock.h"

struct SNPREyeEditor::FImpl : FNotifyHook
{
    virtual ~FImpl() = default;
    struct FDraft
    {
        TStrongObjectPtr<UNPREyeEditorOptions> Side[2];
        TStrongObjectPtr<UMaterialInstanceConstant> PreviewAsset;
        TStrongObjectPtr<UMaterialInstanceDynamic> PreviewMID;
        TWeakObjectPtr<UMaterialInterface> Source;
        FNPREyeParameters PreviousValues[2];
        TWeakObjectPtr<UNPRStyleProfile> PreviousProfiles[2];
        int32 UVChannel = INDEX_NONE;
        bool bShared = false;
        bool bPreparedShared = false;
    };

    TWeakObjectPtr<AActor> Actor;
    TWeakObjectPtr<UMeshComponent> Mesh;
    int32 Slot = INDEX_NONE;
    int32 ActiveSide = 0;
    int32 DebugView = 0;
    int32 LightIndex = 0;
    bool bPending = false;
    double LastChange = 0.;
    FString Status;
    TSharedPtr<FNPRCharacterPreview> Preview;
    FNPRMaterialSlotIsolation Isolation;
    TSharedPtr<IDetailsView> Details;
    TSharedPtr<SVerticalBox> Targets;
    FDelegateHandle UndoHandle;
    TMap<TWeakObjectPtr<UMeshComponent>, TMap<int32, FDraft>> Drafts;

    static UNPRStyleBindingComponent* Binding(UMeshComponent* Target, int32 Index)
    {
        for (auto* Candidate : TInlineComponentArray<UNPRStyleBindingComponent*>(Target->GetOwner()))
        {
            if (Candidate->FindEye(Target, Index) || Candidate->GetOwnedMaterial(Target, Index))
            {
                return Candidate;
            }
        }
        return nullptr;
    }

    FDraft* Current()
    {
        auto* Slots = Drafts.Find(Mesh);
        return Slots ? Slots->Find(Slot) : nullptr;
    }

    UNPREyeEditorOptions* Options()
    {
        auto* Draft = Current();
        return Draft ? Draft->Side[ActiveSide].Get() : nullptr;
    }

    static FNPREyeSide GetSide(const UNPREyeEditorOptions& Options)
    {
        FNPREyeSide Side;
        Side.Frame = Options.Frame;
        Side.Profile = Options.Profile;
        Side.Overrides.Values = Options.Parameters;
        Side.Overrides.Fields = Options.ExplicitFields;
        return Side;
    }

    static void LoadSide(UNPREyeEditorOptions& Options, const FNPREyeSide& Side)
    {
        Options.Frame = Side.Frame;
        Options.Profile = Side.Profile;
        Options.ExplicitFields = Side.Overrides.Fields;
        FString Error;
        if (!Side.Resolve(Options.Parameters, Error))
        {
            Options.Parameters = Side.Overrides.Values;
        }
    }

    FNPREyeSlot GetSlot(const FDraft& Draft) const
    {
        FNPREyeSlot Config;
        Config.Mesh = Mesh.Get();
        Config.Slot = Slot;
        Config.Primary = GetSide(*Draft.Side[0]);
        Config.Secondary = GetSide(*Draft.Side[1]);
        Config.bSharedSlot = Draft.bShared;
        return Config;
    }

    virtual void NotifyPostChange(const FPropertyChangedEvent&, FProperty*) override
    {
        auto* Draft = Current();
        auto* Values = Options();
        if (!Draft || !Values)
        {
            return;
        }
        if (Draft->PreviousProfiles[ActiveSide] != Values->Profile)
        {
            FString Error;
            const FNPREyeSide Side = GetSide(*Values);
            Side.Resolve(Values->Parameters, Error);
            Draft->PreviousProfiles[ActiveSide] = Values->Profile;
        }
        else
        {
            for (TFieldIterator<FProperty> It(FNPREyeParameters::StaticStruct()); It; ++It)
            {
                if (!It->Identical_InContainer(&Values->Parameters, &Draft->PreviousValues[ActiveSide]))
                {
                    Values->ExplicitFields.Add(It->GetFName());
                }
            }
        }
        Draft->PreviousValues[ActiveSide] = Values->Parameters;
        LastChange = FPlatformTime::Seconds();
        bPending = true;
    }

    void Select(UMeshComponent* Target, int32 Index)
    {
        if (!IsValid(Target) || Target->GetOwner() != Actor.Get() || Index < 0 || Index >= Target->GetNumMaterials())
        {
            return;
        }
        Mesh = Target;
        Slot = Index;
        ActiveSide = 0;
        auto& Draft = Drafts.FindOrAdd(Target).FindOrAdd(Index);
        if (!Draft.Side[0])
        {
            for (auto& Side : Draft.Side)
            {
                Side.Reset(NewObject<UNPREyeEditorOptions>(GetTransientPackage(), NAME_None, RF_Transactional));
            }
            if (const auto* Component = Binding(Target, Index))
            {
                if (const auto* Saved = Component->FindEye(Target, Index))
                {
                    LoadSide(*Draft.Side[0], Saved->Primary);
                    LoadSide(*Draft.Side[1], Saved->Secondary);
                    Draft.bShared = Saved->bSharedSlot;
                }
            }
            for (int32 Side = 0; Side < 2; ++Side)
            {
                Draft.PreviousValues[Side] = Draft.Side[Side]->Parameters;
                Draft.PreviousProfiles[Side] = Draft.Side[Side]->Profile;
            }
        }
        Details->SetObject(Options());
        Preview->SelectRegion(Target, Index);
        Update();
    }

    void ReadActor(AActor* Selected)
    {
        if (Selected == Actor.Get() && Mesh.IsValid())
        {
            return;
        }
        Actor = Selected;
        Mesh.Reset();
        Slot = INDEX_NONE;
        Details->SetObject(nullptr);
        Targets->ClearChildren();
        Isolation.Clear(*Preview);
        Preview->ClearMaterialOverrides();
        Preview->LoadActor(Selected);
        if (!IsValid(Selected))
        {
            Status = TEXT("请在关卡中选择一个角色或网格对象。");
            return;
        }
        const auto Rows = UNPRModulationEditorLibrary::GetMeshEffects(Selected);
        for (const auto& Row : Rows)
        {
            const TWeakObjectPtr<UMeshComponent> Target = Row.Mesh;
            const int32 Index = Row.SlotIndex;
            const FString Label = FString::Printf(TEXT("[%d]  %s"), Index, *Row.SlotName.ToString());
            const FString MaterialName = GetNameSafe(Row.Mesh->GetMaterial(Index));
            Targets->AddSlot().AutoHeight().Padding(0,3)
            [SNew(SBorder).BorderImage(FAppStyle::GetBrush("WhiteBrush"))
                .BorderBackgroundColor_Lambda([this,Target,Index]{return Isolation.IsIsolated(Target.Get(),Index)?FLinearColor(.045f,.095f,.085f):FLinearColor(.035f,.038f,.042f);})
                .Padding(FMargin(10,8))
                [SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text(FText::FromString(Label)).Font(FAppStyle::GetFontStyle("PropertyWindow.BoldFont")).AutoWrapText(true)]
                    + SVerticalBox::Slot().AutoHeight().Padding(0,3,0,6)[SNew(STextBlock).Text(FText::FromString(MaterialName)).ColorAndOpacity(FSlateColor::UseSubduedForeground()).AutoWrapText(true)]
                    + SVerticalBox::Slot().AutoHeight()[SNew(SHorizontalBox)
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,12,0)[SNew(SCheckBox)
                            .IsChecked_Lambda([this,Target,Index]{return Isolation.IsIsolated(Target.Get(),Index)?ECheckBoxState::Checked:ECheckBoxState::Unchecked;})
                            .OnCheckStateChanged_Lambda([this,Target,Index](ECheckBoxState Value){Isolation.Set(*Preview,Target.Get(),Index,Value==ECheckBoxState::Checked);})
                            .ToolTipText(FText::FromString(TEXT("勾选只预览此材质槽；取消勾选恢复全部材质。隔离不修改关卡。")))
                            [SNew(STextBlock).Text_Lambda([this,Target,Index]{return FText::FromString(Isolation.IsIsolated(Target.Get(),Index)?TEXT("隔离中"):TEXT("隔离"));})]]
                        + SHorizontalBox::Slot().AutoWidth()[SNew(SButton).ButtonStyle(FAppStyle::Get(),"PrimaryButton").ContentPadding(FMargin(10,4))
                            .OnClicked_Lambda([this,Target,Index]{Select(Target.Get(),Index);return FReply::Handled();})
                            [SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold",10)).Text(FText::FromString(TEXT("编辑参数")))]]
                    ]
                ]
            ];
        }
        if (!Rows.IsEmpty())
        {
            Select(Rows[0].Mesh, Rows[0].SlotIndex);
        }
    }

    bool Update()
    {
        using NPREyeMaterial::ESide;
        bPending = false;
        auto* Target = Mesh.Get();
        auto* Draft = Current();
        if (!Draft || !IsValid(Target))
        {
            return false;
        }

        const FNPREyeSlot Config = GetSlot(*Draft);
        FNPREyeParameters A, B;
        if (!Config.Resolve(A, B, Status))
        {
            return false;
        }
        if (!A.IsActive() && !B.IsActive())
        {
            Preview->SetMaterialOverride(Target, Slot, nullptr);
            Status = TEXT("当前 Eye 状态继承原材质。");
            return true;
        }

        auto* BindingComponent = Binding(Target, Slot);
        auto* CurrentMaterial = Target->GetMaterial(Slot);
        const auto* Existing = BindingComponent ? BindingComponent->FindEye(Target, Slot) : nullptr;
        UMaterialInterface* Source = Existing ? Existing->Source.Get() : CurrentMaterial;
        if (auto* CurrentMID = Cast<UMaterialInstanceDynamic>(Source))
        {
            Source = CurrentMID->Parent;
        }
        if (Existing && !BindingComponent->GetOwnedMaterial(Target, Slot) && CurrentMaterial != Existing->Source)
        {
            Status = TEXT("当前眼睛槽的材质已被外部替换。");
            return false;
        }

        const int32 Channel = Config.Primary.Frame.UVChannel;
        if (!Draft->PreviewMID || Draft->Source.Get() != Source || Draft->UVChannel != Channel ||
            Draft->bPreparedShared != Config.bSharedSlot)
        {
            Draft->PreviewAsset.Reset(NPREyeMaterialBuilder::Build(Source, Channel, Config.bSharedSlot, Status));
            if (!Draft->PreviewAsset)
            {
                return false;
            }
            Draft->PreviewMID.Reset(UMaterialInstanceDynamic::Create(Draft->PreviewAsset.Get(), GetTransientPackage()));
            if (!Draft->PreviewMID)
            {
                Status = TEXT("无法创建 Eye 预览实例。");
                return false;
            }
            Draft->Source = Source;
            Draft->UVChannel = Channel;
            Draft->bPreparedShared = Config.bSharedSlot;
        }

        if (!NPREyeMaterial::CanApply(Draft->PreviewAsset.Get(), ESide::Primary, A, Status) ||
            (Config.bSharedSlot && !NPREyeMaterial::CanApply(Draft->PreviewAsset.Get(), ESide::Secondary, B, Status)))
        {
            return false;
        }
        UMeshComponent* Copy = Preview->FindPreviewMesh(Target);
        FNPREyeWorldFrame WorldA, WorldB;
        if (!IsValid(Copy) || (A.IsActive() && !FNPREyeWorldFrame::Resolve(*Copy, Config.Primary.Frame, WorldA, Status)) ||
            (B.IsActive() && !FNPREyeWorldFrame::Resolve(*Copy, Config.Secondary.Frame, WorldB, Status)))
        {
            return false;
        }
        if (auto* CurrentMID = Cast<UMaterialInstanceDynamic>(CurrentMaterial))
        {
            Draft->PreviewMID->CopyParameterOverrides(CurrentMID);
        }
        NPREyeMaterial::Apply(*Draft->PreviewMID.Get(), ESide::Primary, Config.Primary.Frame, WorldA, A);
        Draft->PreviewMID->SetScalarParameterValue(NPREyeMaterial::Parameter(ESide::Primary, TEXT("DebugView")), DebugView);
        if (Config.bSharedSlot)
        {
            NPREyeMaterial::Apply(*Draft->PreviewMID.Get(), ESide::Secondary, Config.Secondary.Frame, WorldB, B);
            Draft->PreviewMID->SetScalarParameterValue(NPREyeMaterial::Parameter(ESide::Secondary, TEXT("DebugView")), DebugView);
        }
        Preview->SetMaterialOverride(Target, Slot, Draft->PreviewMID.Get());
        Status = TEXT("正在预览。应用后保存关卡可重新加载此槽的 Eye 配置。");
        return true;
    }

    bool Apply()
    {
        auto* Target = Mesh.Get();
        auto* Draft = Current();
        if (!Draft || !IsValid(Target) || !Update())
        {
            return false;
        }
        auto* Component = Binding(Target, Slot);
        FNPREyeSlot Config = GetSlot(*Draft);
        FNPREyeParameters A, B;
        if (!Config.Resolve(A, B, Status))
        {
            return false;
        }
        if (Component && Component->HasAnyFlags(RF_Transient))
        {
            Status = TEXT("请先保存同槽已有的 NPR 预览绑定再应用 Eye。");
            return false;
        }

        if (A.IsActive() || B.IsActive())
        {
            Config.Source = Draft->Source.Get();
            if (!IsValid(Config.Source) || !Config.Source->IsAsset() || !Draft->PreviewAsset)
            {
                Status = TEXT("请先保存当前眼睛槽的源材质。");
                return false;
            }
            const auto* Existing = Component ? Component->FindEye(Target, Slot) : nullptr;
            const bool bReuse = Existing && Existing->Source == Config.Source &&
                Existing->Primary.Frame.UVChannel == Config.Primary.Frame.UVChannel &&
                Existing->bSharedSlot == Config.bSharedSlot && IsValid(Existing->Derived);
            Config.Derived = bReuse ? Existing->Derived.Get() :
                NPREyeMaterialBuilder::Bake(Draft->PreviewAsset.Get(), TEXT("/Game/NPR/Generated/Eye"), Status);
            if (!Config.Derived)
            {
                return false;
            }
        }
        else if (Component)
        {
            if (const auto* Existing = Component->FindEye(Target, Slot))
            {
                Config.Source = Existing->Source;
                Config.Derived = Existing->Derived;
            }
        }

        const FScopedTransaction Transaction(NSLOCTEXT("NPR", "ApplyEye", "应用 Eye 到材质槽"));
        if (!UNPRModulationEditorLibrary::InstallEyeBinding(Config, Status))
        {
            return false;
        }
        Preview->Refresh();
        Status = TEXT("已应用 Eye。请保存关卡以保留材质槽配置。");
        return true;
    }

    void Focus(float Yaw = 0.f)
    {
        UMeshComponent* Copy = Preview->FindPreviewMesh(Mesh.Get());
        auto* Config = Options();
        if (!Config || !IsValid(Copy))
        {
            return;
        }
        FNPREyeWorldFrame Frame;
        if (FNPREyeWorldFrame::Resolve(*Copy, Config->Frame, Frame, Status))
        {
            const FVector CameraDirection = Frame.Forward.RotateAngleAxis(Yaw, Frame.Up);
            Preview->AimNear(Frame.Center, CameraDirection, FMath::Max(Frame.Radius * 5.f, 0.3f));
        }
    }

    void SaveProfile()
    {
        auto* Config = Options();
        if (!Config || !Config->Parameters.Validate(Status))
        {
            return;
        }
        UNPRStyleProfile* Profile = Config->Profile;
        if (!IsValid(Profile))
        {
            auto* Factory = NewObject<UDataAssetFactory>();
            Factory->DataAssetClass = UNPRStyleProfile::StaticClass();
            Profile = Cast<UNPRStyleProfile>(FAssetToolsModule::GetModule().Get().CreateAssetWithDialog(
                TEXT("SP_Eye"), TEXT("/Game/NPR/Styles"), UNPRStyleProfile::StaticClass(), Factory, NAME_None, false));
        }
        if (!Profile || Profile->SchemaVersion != 1)
        {
            Status = TEXT("需要有效的 v1 风格资产。");
            return;
        }
        {
            const FScopedTransaction Transaction(NSLOCTEXT("NPR", "SaveEyeProfile", "保存 Eye 风格"));
            Profile->Modify();
            Profile->Eye = Config->Parameters;
            if (Profile->StyleId.IsNone())
            {
                Profile->StyleId = Profile->GetFName();
            }
            Config->Modify();
            Config->Profile = Profile;
            Current()->PreviousProfiles[ActiveSide] = Profile;
            Profile->MarkPackageDirty();
        }
        Status = UEditorLoadingAndSavingUtils::SavePackages({Profile->GetOutermost()}, true)
            ? TEXT("已保存外观到 Eye 风格。网格绑定仍保存在角色上。")
            : TEXT("保存 Eye 风格失败，编辑仍在内存中。");
        Details->ForceRefresh();
    }
    void Reset()
    {
        if (auto* Config = Options())
        {
            const FScopedTransaction Transaction(NSLOCTEXT("NPR", "ResetEye", "恢复 Eye 风格继承"));
            Config->Modify();
            Config->ExplicitFields.Reset();
            const FNPREyeSide Side = GetSide(*Config);
            Side.Resolve(Config->Parameters, Status);
            Current()->PreviousValues[ActiveSide] = Config->Parameters;
            Details->ForceRefresh();
            Update();
        }
    }
};

SNPREyeEditor::SNPREyeEditor() = default;
SNPREyeEditor::~SNPREyeEditor()
{
    if (Impl)
    {
        FEditorDelegates::PostUndoRedo.Remove(Impl->UndoHandle);
    }
}

void SNPREyeEditor::Construct(const FArguments&)
{
    Impl = MakeUnique<FImpl>();
    Impl->Preview = MakeNPRCharacterPreview();
    Impl->Preview->SetRegionPicked([this](UMeshComponent* Mesh, int32 Slot, int32)
    {
        Impl->Select(Mesh, Slot);
    });
    FDetailsViewArgs DetailsArgs;
    DetailsArgs.bAllowSearch = true;
    DetailsArgs.bHideSelectionTip = true;
    DetailsArgs.NotifyHook = Impl.Get();
    Impl->Details = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor").CreateDetailView(DetailsArgs);

    const auto Button = [](const TCHAR* Label, TFunction<void()> Action)
    {
        return SNew(SButton).Text(FText::FromString(Label)).OnClicked_Lambda([Action = MoveTemp(Action)]
        {
            Action();
            return FReply::Handled();
        });
    };

    Impl->UndoHandle = FEditorDelegates::PostUndoRedo.AddLambda([this]
    {
        if (auto* Draft = Impl->Current())
        {
            for (int32 Side = 0; Side < 2; ++Side)
            {
                Draft->PreviousValues[Side] = Draft->Side[Side]->Parameters;
                Draft->PreviousProfiles[Side] = Draft->Side[Side]->Profile;
            }
            Impl->Details->ForceRefresh();
            Impl->Update();
        }
    });

    ChildSlot
    [
        SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().Padding(12, 6)
        [
            SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(6, 4))
            + SWrapBox::Slot()[Button(TEXT("读取角色"), [this] { SyncSelection(); })]
            + SWrapBox::Slot()[Button(TEXT("应用"), [this] { Impl->Apply(); })]
            + SWrapBox::Slot()[Button(TEXT("保存风格"), [this] { Impl->SaveProfile(); })]
            + SWrapBox::Slot()[Button(TEXT("恢复继承"), [this] { Impl->Reset(); })]
            + SWrapBox::Slot()[Button(TEXT("近看"), [this] { Impl->Focus(); })]
            + SWrapBox::Slot()[Button(TEXT("左转 40°"), [this] { Impl->Focus(-40.f); })]
            + SWrapBox::Slot()[Button(TEXT("右转 40°"), [this] { Impl->Focus(40.f); })]
            + SWrapBox::Slot()[Button(TEXT("转动预览灯"), [this]
            {
                Impl->LightIndex = (Impl->LightIndex + 1) % 4;
                Impl->Preview->SetPreviewLightDirection(FRotator(-30, -60 + 60 * Impl->LightIndex, 0));
            })]
            + SWrapBox::Slot()[Button(TEXT("切换深度调试"), [this]
            {
                Impl->DebugView = (Impl->DebugView + 1) % 4;
                Impl->Update();
            })]
            + SWrapBox::Slot()[SNew(SCheckBox)
                .IsChecked_Lambda([this]
                {
                    return Impl->Isolation.IsIsolated(Impl->Mesh.Get(), Impl->Slot) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
                })
                .OnCheckStateChanged_Lambda([this](ECheckBoxState State)
                {
                    Impl->Isolation.Set(*Impl->Preview, Impl->Mesh.Get(), Impl->Slot, State == ECheckBoxState::Checked);
                })
                [ SNew(STextBlock).Text(FText::FromString(TEXT("隔离当前槽"))) ]]
            + SWrapBox::Slot()[Button(TEXT("显示全部材质"), [this] { Impl->Isolation.Clear(*Impl->Preview); })]
            + SWrapBox::Slot()[Button(TEXT("共享双眼槽"), [this]
            {
                if (auto* Draft = Impl->Current())
                {
                    Draft->bShared = !Draft->bShared;
                    Impl->ActiveSide = 0;
                    Impl->Details->SetObject(Impl->Options());
                    Impl->Update();
                }
            })]
            + SWrapBox::Slot()[Button(TEXT("左眼 / 右眼"), [this]
            {
                if (auto* Draft = Impl->Current(); Draft && Draft->bShared)
                {
                    Impl->ActiveSide = 1 - Impl->ActiveSide;
                    Impl->Details->SetObject(Impl->Options());
                }
            })]
        ]
        + SVerticalBox::Slot().FillHeight(1.f)
        [
            SNew(SSplitter)
            + SSplitter::Slot().Value(0.30f)[Impl->Details.ToSharedRef()]
            + SSplitter::Slot().Value(0.53f)[Impl->Preview->Widget()]
            + SSplitter::Slot().Value(0.17f)
            [
                SNew(SBorder).Padding(8)
                [
                    SNew(SScrollBox) + SScrollBox::Slot()[SAssignNew(Impl->Targets, SVerticalBox)]
                ]
            ]
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(12, 6)
        [
            SNew(STextBlock).Text_Lambda([this] { return FText::FromString(Impl->Status); }).AutoWrapText(true)
        ]
    ];
    SyncSelection();
}

void SNPREyeEditor::SyncSelection()
{
    auto* Selection = GEditor ? GEditor->GetSelectedActors() : nullptr;
    AActor* Selected = Selection && Selection->Num() == 1 ? Selection->GetTop<AActor>() : nullptr;
    Impl->ReadActor(Selected);
}

void SNPREyeEditor::EditTarget(UMeshComponent* Mesh, int32 Slot)
{
    if (IsValid(Mesh))
    {
        Impl->ReadActor(Mesh->GetOwner());
        Impl->Select(Mesh, Slot);
    }
}

TSharedPtr<FNPRCharacterPreview> SNPREyeEditor::GetPreview() const
{
    return Impl->Preview;
}

void SNPREyeEditor::Tick(const FGeometry& Geometry, double Time, float Delta)
{
    SCompoundWidget::Tick(Geometry, Time, Delta);
    if (Impl->bPending && FPlatformTime::Seconds() - Impl->LastChange >= 1. / 30.)
    {
        Impl->Update();
    }
}
