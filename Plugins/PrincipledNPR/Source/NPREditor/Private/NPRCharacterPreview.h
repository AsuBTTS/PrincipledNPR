#pragma once

#include "CoreMinimal.h"

class AActor;
class UMeshComponent;
class UMaterialInterface;
class SWidget;

/** Shared Outline-style preview. All geometry, isolation and effect filtering live in preview worlds. */
class FNPRCharacterPreview
{
public:
    virtual ~FNPRCharacterPreview() = default;
    virtual TSharedRef<SWidget> Widget() = 0;
    virtual void LoadActor(AActor* Actor) = 0;
    virtual void Refresh() = 0;
    virtual bool Isolate(UMeshComponent* Mesh, int32 SlotIndex) = 0;
    virtual void SetRimTarget(UMeshComponent* Mesh, int32 SlotIndex) = 0;
    virtual void SetRimSolo(bool bSolo) = 0;
    virtual void SetEffectFilter(FName Effect) = 0;
    virtual bool Focus() = 0;
    /** Optional eye authoring hooks operate in the shared preview worlds. */
    virtual UMeshComponent* FindPreviewMesh(UMeshComponent* Source) const { return nullptr; }
    virtual void AimNear(const FVector& Center, const FVector& Forward, float Distance) {}
    virtual FVector PreviewSurfaceToLight() const { return FVector::ZeroVector; }
    virtual void SetPreviewLightDirection(const FRotator& Direction) {}
    virtual int32 MeshCount() const = 0;
    virtual bool Export(const FString& Directory) = 0;
    virtual UMaterialInterface* PreviewMaterial(bool bOriginal, UMeshComponent* Mesh, int32 SlotIndex) const = 0;
    virtual bool IsMeshVisible(bool bOriginal, UMeshComponent* Mesh) const = 0;
    /** Optional Toon authoring hooks. Overrides only affect preview-world copies. */
    virtual void SetMaterialOverride(UMeshComponent* Mesh,int32 SlotIndex,UMaterialInterface* Material) {}
    virtual void ClearMaterialOverrides() {}
    virtual void SetRegionPicked(TFunction<void(UMeshComponent*,int32,int32)> Callback) {}
    virtual void SelectRegion(UMeshComponent* Mesh,int32 SlotIndex) {}
    /** Native viewport hit-proxy query; also used by isolated UI integration tests. */
    virtual bool PickRegionAtNormalized(float X,float Y) { return false; }
};

/** Keeps the checked state for the single isolated material slot in a shared preview. */
class FNPRMaterialSlotIsolation
{
public:
    bool IsIsolated(const UMeshComponent* Mesh, int32 SlotIndex) const
    {
        return IsValid(Mesh) && SlotIndex >= 0 && IsolatedMesh.Get() == Mesh && IsolatedSlot == SlotIndex;
    }

    void Set(FNPRCharacterPreview& Preview, UMeshComponent* Mesh, int32 SlotIndex, bool bIsolated)
    {
        if (bIsolated)
        {
            if (IsValid(Mesh) && Preview.Isolate(Mesh, SlotIndex))
            {
                IsolatedMesh = Mesh;
                IsolatedSlot = SlotIndex;
            }
            return;
        }

        if (IsIsolated(Mesh, SlotIndex))
        {
            Clear(Preview);
        }
    }

    void Clear(FNPRCharacterPreview& Preview)
    {
        Preview.Isolate(nullptr, INDEX_NONE);
        IsolatedMesh.Reset();
        IsolatedSlot = INDEX_NONE;
    }

private:
    TWeakObjectPtr<UMeshComponent> IsolatedMesh;
    int32 IsolatedSlot = INDEX_NONE;
};

TSharedRef<FNPRCharacterPreview> MakeNPRCharacterPreview();
