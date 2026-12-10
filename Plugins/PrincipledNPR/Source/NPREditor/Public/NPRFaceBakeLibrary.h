#pragma once

#include "Kismet/BlueprintFunctionLibrary.h"
#include "NPRFaceDistanceAtlas.h"
#include "NPRFaceBakeLibrary.generated.h"

class UMeshComponent;
class UTexture2D;
class UTexture2DArray;

USTRUCT(BlueprintType)
struct FNPRFaceBakePose
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face")
    TObjectPtr<UMeshComponent> Mesh;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face")
    int32 Slot = INDEX_NONE;

    /** Head basis in mesh component space. Local X is forward, Y is right, and Z is up. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face")
    FTransform HeadFrame = FTransform::Identity;

    /** If UVs overlap, select the outer surface along the calibrated forward axis. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face")
    bool bUseFrontmostUV = false;

    /** Optional rounding of small cast-shadow corners in UV space. Zero retains the projected contour. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face", meta=(ClampMin="0", ClampMax="0.1"))
    float CornerRoundingUV = 0.f;
};

UCLASS()
class NPREDITOR_API UNPRFaceBakeLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:
    /** Create the material's neutral single-slice lookup resource. */
    UFUNCTION(BlueprintCallable, Category="NPR|Face")
    static UTexture2DArray* CreateFaceNeutralArray(FString& OutError);

    /**
     * Bake one painted red-channel light mask per grid slice, in yaw/pitch/pose order.
     * Provide a red-channel receiver mask to delimit the UV island, or leave it empty to use the full image.
     * The bookend yaw masks and the masks in a pitch pole row must match inside the receiver.
     */
    UFUNCTION(BlueprintCallable, Category="NPR|Face")
    static UNPRFaceDistanceAtlas* BakePaintedFaceAtlas(const FString& PackageName,
        const FNPRFaceDistanceGrid& Grid, const TArray<UTexture2D*>& LightMasks,
        UTexture2D* ReceiverMask, float Cutoff, FString& OutError);

    /** Bake geometry and self-shadowing of one material slot from the current LOD0 pose of each component. */
    UFUNCTION(BlueprintCallable, Category="NPR|Face")
    static UNPRFaceDistanceAtlas* BakeMeshFaceAtlas(const FString& PackageName,
        const FNPRFaceDistanceGrid& Grid, const TArray<FNPRFaceBakePose>& Poses, FIntPoint Size,
        float LightThreshold, float RayBiasCm, FString& OutError);
};
