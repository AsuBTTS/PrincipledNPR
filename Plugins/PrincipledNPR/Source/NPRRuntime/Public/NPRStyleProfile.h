#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "NPRSemanticTypes.h"
#include "NPRRimParameters.h"
#include "NPRToonParameters.h"
#include "NPRMatCapParameters.h"
#include "NPREyeParameters.h"
#include "NPRHairParameters.h"
#include "NPRFaceParameters.h"
#include "NPRStyleProfile.generated.h"

class UCurveFloat;

/** Semantic style data. This asset never stores or mutates UToonProfile settings. */
UCLASS(BlueprintType)
class NPRRUNTIME_API UNPRStyleProfile : public UDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FName StyleId;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Identity")
    int32 SchemaVersion = 1;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Identity")
    int32 ResponseModelVersion = 1;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Semantics")
    FNPRParameterPatch Defaults;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Semantics")
    TMap<ENPRMaterialKind, FNPRParameterPatch> MaterialOverrides;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Semantics")
    TMap<FName, TSoftObjectPtr<UCurveFloat>> ResponseCurves;

    /** Named semantic strategies; backend-specific pin names do not belong here. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Semantics")
    TMap<FName, FName> RenderingPolicies;

    /** Inherit preserves old assets; an explicit choice selects a backend material family. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Semantics")
    ENPRShadingModel ShadingModel = ENPRShadingModel::Inherit;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Semantics")
    FNPRToonResponseSettings ToonResponse;

    /** Typed MatCap settings. A sparse MatCapWeight override takes precedence over Weight here. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MatCap")
    FNPRMatCapParameters MatCap;

    /** Eye appearance, independent of model-specific UVs and skeleton data. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Eye")
    FNPREyeParameters Eye;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hair")
    FNPRHairParameters Hair;
    /** Typed Face style. Old assets default to all Face effects off. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Face")
    FNPRFaceParameters Face;

    UFUNCTION(BlueprintCallable, Category = "NPR|Face")
    bool ResolveFaceParameters(const FNPRFaceOverride& Local, FNPRFaceParameters& OutParameters, FString& OutError) const;

    UFUNCTION(BlueprintCallable, Category = "NPR|Eye")
    bool ResolveEyeParameters(const FNPREyeOverride& Local, FNPREyeParameters& OutParameters, FString& OutError) const;

    UFUNCTION(BlueprintCallable, Category = "NPR|MatCap")
    bool ResolveMatCapParameters(ENPRMaterialKind Kind, FNPRMatCapParameters& OutParameters, FString& OutError) const;

    UFUNCTION(BlueprintCallable, Category = "NPR|Toon")
    bool ResolveToonParameters(ENPRMaterialKind Kind, FNPRToonParameters& OutParameters, FString& OutError) const;

    /** Resolve defaults then the selected material kind. Missing v1 RGB inherits white. */
    UFUNCTION(BlueprintCallable, Category = "NPR|Rim")
    bool ResolveRimParameters(ENPRMaterialKind Kind, FNPRRimParameters& OutParameters, FString& OutError) const;
};
