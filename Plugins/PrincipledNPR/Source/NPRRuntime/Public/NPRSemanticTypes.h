#pragma once

#include "CoreMinimal.h"
#include "NPRSemanticTypes.generated.h"

UENUM(BlueprintType)
enum class ENPRMaterialKind : uint8
{
    Generic,
    Face,
    Hair,
    Eye
};

UENUM(BlueprintType)
enum class ENPRMappingLevel : uint8
{
    NotEvaluated,
    Exact,
    Approximate,
    Unsupported
};

/** Sparse patch entry. An explicit zero is valid; reset removes the entry. */
USTRUCT(BlueprintType)
struct NPRRUNTIME_API FNPRFloatOverride
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPR")
    bool bIsSet = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPR")
    double Value = 0.0;
};

/** Sparse linear RGB entry. Alpha is ignored; black is an explicit value. */
USTRUCT(BlueprintType)
struct NPRRUNTIME_API FNPRColorOverride
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPR")
    bool bIsSet = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPR", meta = (HideAlphaChannel))
    FLinearColor Value = FLinearColor::White;
};

USTRUCT(BlueprintType)
struct NPRRUNTIME_API FNPRParameterPatch
{
    GENERATED_BODY()

    /** Keys are canonical IDs from NPRParameterContract.v1.json, not shader pin names. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPR")
    TMap<FName, FNPRFloatOverride> Values;

    /** Typed RGB values coexist with the v1 scalar map for old assets. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPR")
    TMap<FName, FNPRColorOverride> Colors;
};

USTRUCT(BlueprintType)
struct NPRRUNTIME_API FNPRMappingQuality
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPR")
    FName SemanticId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPR")
    ENPRMappingLevel Level = ENPRMappingLevel::NotEvaluated;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPR")
    FString Scope;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPR")
    FString Conditions;
};
