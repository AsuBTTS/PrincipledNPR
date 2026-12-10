#include "NPRStyleBindingComponent.h"

#include "Components/MeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NPREyeMaterial.h"

const FNPREyeSlot* UNPRStyleBindingComponent::FindEye(const UMeshComponent* Mesh, int32 SlotIndex) const
{
    return EyeSlots.FindByPredicate([Mesh, SlotIndex](const FNPREyeSlot& Entry)
    {
        return Entry.Mesh == Mesh && Entry.Slot == SlotIndex;
    });
}

bool UNPRStyleBindingComponent::ConfigureEye(const FNPREyeSlot& Settings, FString& OutError)
{
    if (!ApplyEyeConfigurations(MakeArrayView(&Settings, 1), OutError))
    {
        return false;
    }

    if (FNPREyeSlot* Existing = EyeSlots.FindByPredicate([&Settings](const FNPREyeSlot& Entry)
    {
        return Entry.Mesh == Settings.Mesh && Entry.Slot == Settings.Slot;
    }))
    {
        *Existing = Settings;
    }
    else
    {
        EyeSlots.Add(Settings);
    }
#if WITH_EDITOR
    bHadEyeConfiguration = true;
#endif
    return true;
}

bool UNPRStyleBindingComponent::ApplyConfiguredEye(FString& OutError)
{
    return ApplyEyeConfigurations(EyeSlots, OutError);
}

bool UNPRStyleBindingComponent::ApplyEyeConfigurations(TConstArrayView<FNPREyeSlot> Settings, FString& OutError)
{
    using NPREyeMaterial::ESide;
    OutError.Reset();
    if (Settings.IsEmpty())
    {
        return true;
    }

    struct FPreparedEye
    {
        const FNPREyeSlot* Config = nullptr;
        UMaterialInterface* Original = nullptr;
        UMaterialInstanceDynamic* Previous = nullptr;
        UMaterialInstanceDynamic* Replacement = nullptr;
        bool bDisable = false;
    };

    TSet<int32> Slots;
    TArray<FPreparedEye> Prepared;
    UMeshComponent* TargetMesh = BoundMesh;
    for (const FNPREyeSlot& Config : Settings)
    {
        FNPREyeParameters A, B;
        if (!Config.Resolve(A, B, OutError))
        {
            return false;
        }
        UMeshComponent* Mesh = Config.Mesh;
        if (FindActiveFace(Mesh, Config.Slot))
        {
            OutError = TEXT("该槽已绑定 Face 材质。");
            return false;
        }
        if ((IsValid(TargetMesh) && TargetMesh != Mesh) || Slots.Contains(Config.Slot) || FindHair(Mesh, Config.Slot))
        {
            OutError = TEXT("单个 Style Binding 组件只接管一个网格，Eye 材质槽不能重复。");
            return false;
        }
        TargetMesh = Mesh;
        Slots.Add(Config.Slot);
        UMaterialInterface* Current = Mesh->GetMaterial(Config.Slot);
        UMaterialInstanceDynamic* Owned = GetOwnedMaterial(Mesh, Config.Slot);
        if (ActiveMaterials.Contains(Config.Slot) && !Owned)
        {
            OutError = TEXT("眼睛槽的材质已经被外部替换。");
            return false;
        }
        const auto* SerializedMID = Cast<UMaterialInstanceDynamic>(Current);
        const bool bSerializedOwnedMID = !Owned && SerializedMID && SerializedMID->GetOuter() == this &&
            SerializedMID->Parent == Config.Derived && IsValid(Config.Source);
        if (!A.IsActive() && !B.IsActive())
        {
            if (PreEyeMaterials.Contains(Config.Slot))
            {
                Prepared.Add({&Config, nullptr, PreEyeMaterials.FindRef(Config.Slot), nullptr, true});
            }
            else if (bSerializedOwnedMID)
            {
                Prepared.Add({&Config, Config.Source, nullptr, nullptr, true});
            }
            continue;
        }

        UMaterialInstanceDynamic* Previous = PreEyeMaterials.Contains(Config.Slot)
            ? PreEyeMaterials.FindRef(Config.Slot).Get() : Owned;
        UMaterialInterface* Original = Owned ? GetSourceMaterial(Mesh, Config.Slot)
            : bSerializedOwnedMID ? Config.Source.Get() : Current;
        UMaterialInterface* Source = Previous ? Previous->Parent.Get() : Original;
        if (!IsValid(Config.Source) || (Config.Source != Source && Config.Source != Original))
        {
            OutError = FString::Printf(TEXT("Eye 保存的源材质 %s 与当前槽材质 %s 不匹配。"),
                *GetNameSafe(Config.Source), *GetNameSafe(Source));
            return false;
        }
        if (!NPREyeMaterial::Supports(Config.Derived, ESide::Primary) ||
            (Config.bSharedSlot && !NPREyeMaterial::Supports(Config.Derived, ESide::Secondary)))
        {
            OutError = TEXT("Eye 派生材质缺少所需的单眼或双眼输入。");
            return false;
        }

        if (!NPREyeMaterial::CanApply(Config.Derived, ESide::Primary, A, OutError) ||
            (Config.bSharedSlot && !NPREyeMaterial::CanApply(Config.Derived, ESide::Secondary, B, OutError)))
        {
            return false;
        }
        FNPREyeWorldFrame WorldA, WorldB;
        if ((A.IsActive() && !FNPREyeWorldFrame::Resolve(*Mesh, Config.Primary.Frame, WorldA, OutError)) ||
            (B.IsActive() && !FNPREyeWorldFrame::Resolve(*Mesh, Config.Secondary.Frame, WorldB, OutError)))
        {
            return false;
        }

        auto* Replacement = UMaterialInstanceDynamic::Create(Config.Derived, this);
        if (!IsValid(Replacement))
        {
            OutError = TEXT("无法创建 Eye 动态材质实例。");
            return false;
        }
        Replacement->SetFlags(RF_Transient);
        if (Owned)
        {
            Replacement->CopyParameterOverrides(Owned);
        }
        NPREyeMaterial::Apply(*Replacement, ESide::Primary, Config.Primary.Frame, WorldA, A);
        if (NPREyeMaterial::Supports(Replacement, ESide::Secondary))
        {
            NPREyeMaterial::Apply(*Replacement, ESide::Secondary, Config.Secondary.Frame, WorldB, B);
        }
        Prepared.Add({&Config, Original, Previous, Replacement, false});
    }

    for (const FPreparedEye& Entry : Prepared)
    {
        const int32 Index = Entry.Config->Slot;
        if (Entry.bDisable)
        {
            if (Entry.Previous)
            {
                TargetMesh->SetMaterial(Index, Entry.Previous);
                ActiveMaterials.Add(Index, Entry.Previous);
            }
            else
            {
                TargetMesh->SetMaterial(Index, Entry.Original ? Entry.Original : OriginalMaterials.FindRef(Index).Get());
                ActiveMaterials.Remove(Index);
                OriginalMaterials.Remove(Index);
            }
            PreEyeMaterials.Remove(Index);
            continue;
        }
        BoundMesh = TargetMesh;
        OriginalMaterials.FindOrAdd(Index) = Entry.Original;
        PreEyeMaterials.Add(Index, Entry.Previous);
        ActiveMaterials.Add(Index, Entry.Replacement);
        TargetMesh->SetMaterial(Index, Entry.Replacement);
    }

    if (ActiveMaterials.IsEmpty())
    {
        BoundMesh = nullptr;
    }
    SetComponentTickEnabled(!PreEyeMaterials.IsEmpty() || !ActiveFaceSlots.IsEmpty());
    return true;
}

void UNPRStyleBindingComponent::TickComponent(float DeltaTime, ELevelTick TickType,
    FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    TickFace();
    using NPREyeMaterial::ESide;
    for (const FNPREyeSlot& Config : EyeSlots)
    {
        if (!PreEyeMaterials.Contains(Config.Slot))
        {
            continue;
        }
        UMaterialInstanceDynamic* Material = GetOwnedMaterial(Config.Mesh, Config.Slot);
        if (!Material)
        {
            continue;
        }

        FNPREyeWorldFrame WorldFrame;
        FString Error;
        if (FNPREyeWorldFrame::Resolve(*Config.Mesh, Config.Primary.Frame, WorldFrame, Error))
        {
            NPREyeMaterial::ApplyFrame(*Material, ESide::Primary, WorldFrame);
        }
        if (Config.bSharedSlot && FNPREyeWorldFrame::Resolve(*Config.Mesh, Config.Secondary.Frame, WorldFrame, Error))
        {
            NPREyeMaterial::ApplyFrame(*Material, ESide::Secondary, WorldFrame);
        }
    }
}
