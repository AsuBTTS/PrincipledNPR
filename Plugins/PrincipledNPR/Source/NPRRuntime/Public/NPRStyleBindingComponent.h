#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "NPRRimParameters.h"
#include "NPRMatCapParameters.h"
#include "NPRSemanticTypes.h"
#include "NPREyeBinding.h"
#include "NPRHairParameters.h"
#include "NPRFaceBinding.h"
#include "NPRStyleBindingComponent.generated.h"

class UMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UNPRBackendStylePackage;
class UNPRStyleProfile;
class UNPRSurfaceRecipe;
class UTexture2D;

/** Optional surface-model choice. KeepOriginal never changes the source shading model. */
UENUM(BlueprintType)
enum class ENPRRimShadingModel : uint8
{
    KeepOriginal UMETA(DisplayName="保持原着色模型"),
    Subsurface UMETA(DisplayName="Subsurface · 次表面")
};

/** Explicit source values for the prebuilt Surface material. No arbitrary graph conversion occurs. */
USTRUCT(BlueprintType)
struct NPRRUNTIME_API FNPRRimSurfaceInputs
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="NPR|Surface")
    bool bConfigured = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="NPR|Surface", meta=(HideAlphaChannel))
    FLinearColor BaseColor = FLinearColor::White;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="NPR|Surface")
    TObjectPtr<UTexture2D> BaseColorTexture = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="NPR|Surface")
    TObjectPtr<UTexture2D> NormalTexture = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="NPR|Surface", meta=(ClampMin="0", ClampMax="1"))
    float NormalStrength = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="NPR|Surface", meta=(HideAlphaChannel))
    FLinearColor EmissiveColor = FLinearColor::Black;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="NPR|Surface")
    TObjectPtr<UTexture2D> EmissiveTexture = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="NPR|Surface", meta=(ClampMin="0"))
    float EmissiveScale = 1.f;

    bool Validate(FString& OutError) const;
};

/** Minimal explicit binding. Asset streaming, semantic resolving and calibration remain separate. */
UCLASS(ClassGroup = (NPR), meta = (BlueprintSpawnableComponent))
class NPRRUNTIME_API UNPRStyleBindingComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UNPRStyleBindingComponent();

    /** The package must already be loaded; validates every slot before changing the mesh. */
    UFUNCTION(BlueprintCallable, Category = "NPR|Binding")
    bool ApplyPackage(UMeshComponent* Mesh, const UNPRBackendStylePackage* Package, FString& OutError);

    /** Compose one compatible Surface slot, bind its MID, then apply explicit base inputs and Rim. */
    UFUNCTION(BlueprintCallable, Category = "NPR|Rim")
    bool ApplyRimPreview(UMeshComponent* Mesh, int32 SlotIndex, UNPRSurfaceRecipe* Recipe,
        const FNPRRimSurfaceInputs& Inputs, const FNPRRimParameters& Parameters, FString& OutError);

    /** Bind an editor-generated copy of the original surface; only writes the four Rim controls. */
    UFUNCTION(BlueprintCallable, Category = "NPR|Rim")
    bool ApplyRimMaterial(UMeshComponent* Mesh, int32 SlotIndex, UMaterialInterface* Material,
        const FNPRRimParameters& Parameters, FString& OutError);

    /** Reapply the persisted actor/slot/profile configuration after a map is reopened. */
    UFUNCTION(BlueprintCallable, Category = "NPR|Rim")
    bool ApplyConfiguredRim(FString& OutError);

    /** Bind a prebuilt Toon/Lit bundle. Never edits Profile resources at runtime. */
    UFUNCTION(BlueprintCallable, Category = "NPR|Toon")
    bool ApplyConfiguredToon(FString& OutError);

    /** Save/use an editor-prepared MatCap graph on this component's effective material slot. */
    bool ConfigureMatCap(const FNPRMatCapSlot& Settings, FString& OutError);

    const FNPRMatCapSlot* FindMatCap(const UMeshComponent* Mesh, int32 Slot) const;

    UFUNCTION(BlueprintCallable, Category="NPR|MatCap")
    bool ApplyConfiguredMatCap(FString& OutError);

    /** Resolve a loaded style and apply it to the active MID for one configured slot. */
    UFUNCTION(BlueprintCallable, Category="NPR|MatCap")
    bool ApplyMatCapProfile(UMeshComponent* Mesh, int32 SlotIndex, const UNPRStyleProfile* Profile,
        ENPRMaterialKind Kind, FString& OutError);

    UFUNCTION(BlueprintCallable, Category="NPR|MatCap")
    bool SetMatCapParameters(UMeshComponent* Mesh, int32 SlotIndex, const FNPRMatCapParameters& Parameters, FString& OutError);

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "NPR|Toon")
    TObjectPtr<UMeshComponent> ToonMesh = nullptr;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "NPR|Toon")
    TObjectPtr<UNPRBackendStylePackage> ToonPackage = nullptr;

    bool IsRimBoundTo(const UMeshComponent* Mesh, int32 SlotIndex) const;

    /** Read-only ownership queries for the editor's effect inventory and original comparison. */
    bool OwnsBoundMaterials() const;
    int32 GetBoundSlotCount() const { return ActiveMaterials.Num(); }
    bool HasTrackedMaterials() const { return (IsValid(BoundMesh) && !ActiveMaterials.IsEmpty()) || !ActiveFaceSlots.IsEmpty(); }
    UMaterialInstanceDynamic* GetOwnedMaterial(const UMeshComponent* Mesh, int32 SlotIndex) const;
    UMaterialInterface* GetSourceMaterial(const UMeshComponent* Mesh, int32 SlotIndex) const;

    /** Saved actor configuration; preview changes stay transient until the editor saves the level. */
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "NPR|Rim")
    TObjectPtr<UMeshComponent> RimMesh = nullptr;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "NPR|Rim", meta=(ClampMin="0"))
    int32 RimSlotIndex = INDEX_NONE;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "NPR|Rim")
    TObjectPtr<UNPRStyleProfile> RimProfile = nullptr;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "NPR|Rim")
    TObjectPtr<UNPRSurfaceRecipe> RimRecipe = nullptr;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "NPR|Rim")
    ENPRMaterialKind RimMaterialKind = ENPRMaterialKind::Generic;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "NPR|Rim")
    FNPRRimSurfaceInputs RimSurfaceInputs;

    /** Null keeps legacy Recipe bindings readable. New editor bindings preserve the original graph. */
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "NPR|Rim")
    TObjectPtr<UMaterialInterface> RimGeneratedMaterial = nullptr;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "NPR|Rim")
    ENPRRimShadingModel RimShadingModel = ENPRRimShadingModel::KeepOriginal;

    /** New slot authoring saves independently of any shared style asset. Legacy profiles still resolve. */
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "NPR|Rim")
    bool bUseRimLocalParameters = false;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "NPR|Rim")
    FNPRRimParameters RimLocalParameters;

    /** Updates only existing scalar parameters. Does not mutate ToonProfile or static switches. */
    UFUNCTION(BlueprintCallable, Category = "NPR|Binding")
    bool SetScalarParameter(FName ParameterName, float Value, FString& OutError);

    /** Validates the four canonical Rim values and every active slot before any MID write. */
    UFUNCTION(BlueprintCallable, Category = "NPR|Binding")
    bool SetRimParameters(const FNPRRimParameters& Parameters, FString& OutError);
    bool SetRimParametersForSlot(int32 SlotIndex, const FNPRRimParameters& Parameters, FString& OutError);

    UFUNCTION(BlueprintCallable, Category="NPR|Eye")
    bool ConfigureEye(const FNPREyeSlot& Settings, FString& OutError);

    UFUNCTION(BlueprintCallable, Category="NPR|Eye")
    bool ApplyConfiguredEye(FString& OutError);

    const FNPREyeSlot* FindEye(const UMeshComponent* Mesh, int32 SlotIndex) const;
    UFUNCTION(BlueprintCallable, Category="NPR|Hair")
    bool ConfigureHair(const FNPRHairSlot& Settings, FString& Error);

    UFUNCTION(BlueprintCallable, Category="NPR|Hair")
    bool ApplyConfiguredHair(FString& Error);

    UFUNCTION(BlueprintCallable, Category="NPR|Hair")
    bool SetHairParameters(UMeshComponent* Mesh, int32 Slot, const FNPRHairParameters& Parameters, FString& Error);

    UFUNCTION(BlueprintCallable, Category="NPR|Hair")
    bool RemoveHair(UMeshComponent* Mesh, int32 Slot, FString& Error);

    const FNPRHairSlot* FindHair(const UMeshComponent* Mesh, int32 Slot) const;
    bool HasHairSettings() const { return !HairSlots.IsEmpty(); }

    bool HasEyeSettings() const { return !EyeSlots.IsEmpty(); }

    UFUNCTION(BlueprintCallable, Category="NPR|Face")
    bool ConfigureFace(const FNPRFaceSlot& Settings, FString& OutError);

    UFUNCTION(BlueprintCallable, Category="NPR|Face")
    bool ApplyConfiguredFace(FString& OutError);

    const FNPRFaceSlot* FindFace(const UMeshComponent* Mesh, int32 Slot) const;
    bool HasFaceSettings() const { return !FaceSlots.IsEmpty(); }

    bool HasMatCapSettings() const { return !MatCapSlots.IsEmpty(); }
    void ApplySavedEffects();
#if WITH_EDITOR
    void SuspendRuntimeMaterialsForSave();
    void ResumeRuntimeMaterialsAfterSave();
#endif

    UFUNCTION(BlueprintCallable, Category = "NPR|Binding")
    void RestoreMaterials();

protected:
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
    virtual void OnRegister() override;
    virtual void OnUnregister() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
#if WITH_EDITOR
    virtual void PostEditUndo() override;
#endif

private:
    bool ApplyHairConfigurations(TConstArrayView<FNPRHairSlot> Settings, FString& Error);

    UPROPERTY(EditAnywhere, Category="NPR|Hair")
    TArray<FNPRHairSlot> HairSlots;

    UPROPERTY(Transient)
    TMap<int32, TObjectPtr<UMaterialInstanceDynamic>> PreHairMaterials;
    bool ApplyFaceSlot(FNPRFaceSlot& Settings, FString& OutError);
    const FNPRActiveFaceSlot* FindActiveFace(const UMeshComponent* Mesh, int32 Slot) const;
    void RestoreBaseMaterials();
    void RestoreFace();
    void TickFace();

    UPROPERTY()
    TArray<FNPRFaceSlot> FaceSlots;

    UPROPERTY(Transient)
    TArray<FNPRActiveFaceSlot> ActiveFaceSlots;

    bool ApplyEyeConfigurations(TConstArrayView<FNPREyeSlot> Settings, FString& OutError);

    UPROPERTY()
    TArray<FNPREyeSlot> EyeSlots;

    UPROPERTY(Transient)
    TMap<int32, TObjectPtr<UMaterialInstanceDynamic>> PreEyeMaterials;

    bool ApplyMatCapSlot(const FNPRMatCapSlot& Settings, FString& OutError, bool bConfigure = false);
    bool WriteRimParameters(const FNPRRimParameters& Parameters, FString& OutError, TOptional<int32> SlotFilter);

    UPROPERTY()
    TArray<FNPRMatCapSlot> MatCapSlots;

    UPROPERTY(Transient)
    TObjectPtr<UMeshComponent> BoundMesh;

    UPROPERTY(Transient)
    TMap<int32, TObjectPtr<UMaterialInterface>> OriginalMaterials;

    UPROPERTY(Transient)
    TMap<int32, TObjectPtr<UMaterialInstanceDynamic>> ActiveMaterials;
#if WITH_EDITOR
    TSet<int32> SuspendedSaveSlots;
    bool bHadMatCapConfiguration = false;
    bool bHadEyeConfiguration = false;
    bool bHadHairConfiguration = false;
    bool bHadFaceConfiguration = false;
    TSet<int32> SuspendedFaceSaveSlots;
#endif
};
