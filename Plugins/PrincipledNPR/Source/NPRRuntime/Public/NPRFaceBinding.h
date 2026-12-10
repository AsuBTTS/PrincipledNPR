#pragma once

#include "CoreMinimal.h"
#include "NPRFaceParameters.h"
#include "NPRFaceBinding.generated.h"

class ADirectionalLight;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UMeshComponent;
class UNPRStyleProfile;

UENUM(BlueprintType)
enum class ENPRFaceDebugView : uint8
{
    Beauty,
    DiffuseNormal,
    DistanceField,
    ShadowWeight,
    SkinResponse
};

USTRUCT(BlueprintType)
struct NPRRUNTIME_API FNPRFaceSlot
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face")
    TObjectPtr<UMeshComponent> Mesh;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face")
    int32 Slot = INDEX_NONE;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face")
    TObjectPtr<UNPRStyleProfile> Profile;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face")
    FNPRFaceOverride Overrides;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face")
    FName HeadSocketOrBone;

    /** Relative to the selected socket or bone. With no socket it is relative to the mesh. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face")
    FTransform HeadFrame = FTransform::Identity;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face")
    TObjectPtr<ADirectionalLight> KeyLight;

    /** World-space vector pointing toward the fallback light. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face")
    FVector FallbackLight = FVector::ForwardVector;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face")
    FName PoseA;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face")
    FName PoseB;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face")
    ENPRFaceDebugView DebugView = ENPRFaceDebugView::Beauty;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Face")
    TObjectPtr<UMaterialInterface> Source;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Face")
    TObjectPtr<UMaterialInterface> Material;

    /** Explicit cook references let a loaded style switch between these shader families. */
    UPROPERTY()
    TArray<TObjectPtr<UMaterialInterface>> BackendMaterials;
};

USTRUCT()
struct FNPRActiveFaceSlot
{
    GENERATED_BODY()

    UPROPERTY()
    FNPRFaceSlot Settings;

    UPROPERTY()
    FNPRFaceParameters Parameters;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> Original;

    UPROPERTY()
    TObjectPtr<UMaterialInstanceDynamic> Instance;
};
