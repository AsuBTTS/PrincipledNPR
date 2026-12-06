#pragma once

#include "CoreMinimal.h"
#include "NPREyeParameters.h"
#include "NPREyeBinding.generated.h"

class UMaterialInterface;
class UMeshComponent;
class UNPRStyleProfile;

/** Explicit world inputs for the material ray. Local directions retain a consistent handedness. */
struct NPRRUNTIME_API FNPREyeWorldFrame
{
    FVector Center = FVector::ZeroVector;
    FVector Right = FVector::RightVector;
    FVector Up = FVector::UpVector;
    FVector Forward = FVector::ForwardVector;
    float Radius = 0.55f;

    static bool Resolve(const UMeshComponent& Mesh, const FNPREyeFrame& Frame,
        FNPREyeWorldFrame& OutFrame, FString& Error);
};

USTRUCT(BlueprintType)
struct NPRRUNTIME_API FNPREyeSide
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Eye")
    FNPREyeFrame Frame;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Eye")
    TObjectPtr<UNPRStyleProfile> Profile = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Eye")
    FNPREyeOverride Overrides;

    bool Resolve(FNPREyeParameters& OutParameters, FString& Error) const;
};

USTRUCT(BlueprintType)
struct NPRRUNTIME_API FNPREyeSlot
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Eye")
    TObjectPtr<UMeshComponent> Mesh = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Eye")
    int32 Slot = INDEX_NONE;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Eye")
    FNPREyeSide Primary;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Eye")
    bool bSharedSlot = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Eye", meta=(EditCondition="bSharedSlot"))
    FNPREyeSide Secondary;

    /** The material from which this Eye asset was derived, and the actual cooked asset. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Eye", AdvancedDisplay)
    TObjectPtr<UMaterialInterface> Source = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Eye", AdvancedDisplay)
    TObjectPtr<UMaterialInterface> Derived = nullptr;

    bool Resolve(FNPREyeParameters& OutPrimary, FNPREyeParameters& OutSecondary, FString& Error) const;
};
