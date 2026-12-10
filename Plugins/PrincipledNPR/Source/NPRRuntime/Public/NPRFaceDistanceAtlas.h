#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "NPRFaceDistanceAtlas.generated.h"

class UTexture2DArray;

// The indices are exact array slices, and the two fractions are for blending signed UV distances.
// Values are in row order: low pitch/low yaw, low pitch/high yaw, high pitch/low yaw, high pitch/high yaw.
struct NPRRUNTIME_API FNPRFaceDirectionSample
{
    FIntVector4 Slices = FIntVector4(0, 0, 0, 0);
    FVector2D Blend = FVector2D::ZeroVector;
};

/** Direction components in head space: X forward, Y right, Z up. */
struct NPRRUNTIME_API FNPRFaceLightAngles
{
    double YawDegrees = 0.0;
    double PitchDegrees = 0.0;
    double Horizontal = 0.0;

    static FNPRFaceLightAngles FromDirection(const FVector& HeadLocalLight);
};


/** Grid layout shared by authoring and the renderer. Slices are yaw-fastest, then pitch, then pose. */
USTRUCT(BlueprintType)
struct NPRRUNTIME_API FNPRFaceDistanceGrid
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face")
    TArray<float> YawDegrees = {-180.f, -90.f, 0.f, 90.f, 180.f};

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face")
    TArray<float> PitchDegrees = {-90.f, 0.f, 90.f};

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face")
    TArray<FName> Poses = {TEXT("Neutral")};

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face", meta=(ClampMin="0", ClampMax="7"))
    int32 UVChannel = 0;

    /** Identifier for the shared topology and UV layout of all poses. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face")
    FName UVLayout;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face", meta=(ClampMin="0.001", ClampMax="0.5"))
    float DistanceLimitUV = 0.11f;

    bool Validate(FString& OutError) const;
    int32 NumSlices() const;
    FNPRFaceDirectionSample SelectDirection(const FNPRFaceLightAngles& Angles, int32 PoseIndex) const;
    int32 SliceIndex(int32 YawIndex, int32 PitchIndex, int32 PoseIndex) const;
};

/** Linear R16F atlas. The signed red channel stores positive lit distances directly in UV units. */
UCLASS(BlueprintType)
class NPRRUNTIME_API UNPRFaceDistanceAtlas : public UDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Face")
    FNPRFaceDistanceGrid Grid;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Face")
    TObjectPtr<UTexture2DArray> Distances;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Face")
    FIntPoint Resolution = FIntPoint::ZeroValue;

    bool Validate(FString& OutError) const;
};
