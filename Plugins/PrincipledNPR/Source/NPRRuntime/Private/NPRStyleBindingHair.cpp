#include "NPRStyleBindingComponent.h"

#include "Components/MeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

const FNPRHairSlot* UNPRStyleBindingComponent::FindHair(const UMeshComponent* Mesh, int32 Slot) const
{
    return HairSlots.FindByPredicate([Mesh, Slot](const FNPRHairSlot& Entry)
    {
        return Entry.Mesh == Mesh && Entry.Slot == Slot;
    });
}

bool UNPRStyleBindingComponent::ApplyHairConfigurations(TConstArrayView<FNPRHairSlot> Settings, FString& Error)
{
    struct FPreparedSlot
    {
        UMeshComponent* Mesh;
        int32 Slot;
        UMaterialInterface* Original;
        UMaterialInstanceDynamic* Previous;
        UMaterialInstanceDynamic* Instance;
    };

    Error.Reset();
    UMeshComponent* Target = BoundMesh;
    TSet<int32> Indices;
    TArray<FPreparedSlot> Prepared;
    for (const auto& Config : Settings)
    {
        UMeshComponent* Mesh = Config.Mesh;
        if (FindActiveFace(Mesh, Config.Slot))
        {
            Error = TEXT("该槽已绑定 Face 材质。");
            return false;
        }
        if (!IsValid(Mesh) || Mesh->GetOwner() != GetOwner() || (Target && Target != Mesh) ||
            Config.Slot < 0 || Config.Slot >= Mesh->GetNumMaterials() || Indices.Contains(Config.Slot) ||
            !FNPRHairParameters::Supports(Config.Derived) || FindEye(Mesh, Config.Slot))
        {
            Error = TEXT("Hair 需要当前角色的有效材质槽和已生成的对应模型材质。Eye 与 Hair 应使用各自的材质槽。");
            return false;
        }
        Target = Mesh;
        Indices.Add(Config.Slot);
        auto* Current = GetOwnedMaterial(Mesh, Config.Slot);
        if (!Current && BoundMesh == Mesh && ActiveMaterials.Contains(Config.Slot))
        {
            Error = TEXT("Hair 材质槽已被外部操作替换。");
            return false;
        }
        auto* Original = GetSourceMaterial(Mesh, Config.Slot);
        auto* Previous = PreHairMaterials.Contains(Config.Slot) ? PreHairMaterials.FindRef(Config.Slot).Get() : Current;
        auto* Parent = Previous ? Previous->Parent.Get() : Original;
        if (!IsValid(Config.Source) || Config.Source != Parent)
        {
            Error = TEXT("Hair 派生源与当前槽不匹配。请从当前材质重新派生。");
            return false;
        }
        FNPRHairParameters Values;
        if (!Config.Resolve(Values, Error)) return false;
        auto* Instance = UMaterialInstanceDynamic::Create(Config.Derived, this);
        if (!Instance)
        {
            Error = TEXT("无法创建 Hair 动态材质。");
            return false;
        }
        Instance->SetFlags(RF_Transient);
        if (Current) Instance->CopyParameterOverrides(Current);
        if (!Values.Apply(*Instance, Error)) return false;
        Prepared.Add({Mesh, Config.Slot, Original, Previous, Instance});
    }

    for (const auto& Entry : Prepared)
    {
        BoundMesh = Entry.Mesh;
        OriginalMaterials.FindOrAdd(Entry.Slot) = Entry.Original;
        PreHairMaterials.Add(Entry.Slot, Entry.Previous);
        ActiveMaterials.Add(Entry.Slot, Entry.Instance);
        Entry.Mesh->SetMaterial(Entry.Slot, Entry.Instance);
    }
    return true;
}

bool UNPRStyleBindingComponent::ConfigureHair(const FNPRHairSlot& Settings, FString& Error)
{
    const FNPRHairSlot Saved = Settings;
    if (!ApplyHairConfigurations(MakeArrayView(&Saved, 1), Error)) return false;
    if (auto* Entry = HairSlots.FindByPredicate([&](const FNPRHairSlot& Slot)
        { return Slot.Mesh == Saved.Mesh && Slot.Slot == Saved.Slot; }))
    {
        *Entry = Saved;
    }
    else
    {
        HairSlots.Add(Saved);
    }
#if WITH_EDITOR
    bHadHairConfiguration = true;
#endif
    return true;
}

bool UNPRStyleBindingComponent::ApplyConfiguredHair(FString& Error)
{
    return ApplyHairConfigurations(HairSlots, Error);
}

bool UNPRStyleBindingComponent::SetHairParameters(UMeshComponent* Mesh, int32 Slot,
    const FNPRHairParameters& Parameters, FString& Error)
{
    auto* MID = GetOwnedMaterial(Mesh, Slot);
    if (!MID || !FindHair(Mesh, Slot))
    {
        Error = TEXT("请先在该材质槽应用 Hair。");
        return false;
    }
    return Parameters.Apply(*MID, Error);
}

bool UNPRStyleBindingComponent::RemoveHair(UMeshComponent* Mesh, int32 Slot, FString& Error)
{
    Error.Reset();
    if (!FindHair(Mesh, Slot))
    {
        Error = TEXT("当前材质槽没有 Hair 配置。");
        return false;
    }
    if (GetOwnedMaterial(Mesh, Slot))
    {
        auto* Previous = PreHairMaterials.FindRef(Slot).Get();
        Mesh->SetMaterial(Slot, Previous ? Previous : OriginalMaterials.FindRef(Slot).Get());
        if (Previous) ActiveMaterials.Add(Slot, Previous);
        else
        {
            ActiveMaterials.Remove(Slot);
            OriginalMaterials.Remove(Slot);
        }
    }
    else if (BoundMesh == Mesh)
    {
        ActiveMaterials.Remove(Slot);
        OriginalMaterials.Remove(Slot);
    }
    PreHairMaterials.Remove(Slot);
    HairSlots.RemoveAll([Mesh, Slot](const FNPRHairSlot& Entry) { return Entry.Mesh == Mesh && Entry.Slot == Slot; });
    if (ActiveMaterials.IsEmpty()) BoundMesh = nullptr;
    return true;
}
