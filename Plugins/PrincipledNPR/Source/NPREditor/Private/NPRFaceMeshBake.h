#pragma once

#include "CoreMinimal.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAABBTree3.h"

struct FNPRFaceBakePose;

class FNPRFaceMeshBake
{
public:
    FNPRFaceMeshBake(FIntPoint InSize, int32 InUVChannel) : Size(InSize), UVChannel(InUVChannel) {}

    bool LoadPose(const FNPRFaceBakePose& Pose, FString& OutError);
    void Classify(const FVector& Light, float Threshold, float RayBiasCm, TArray<uint8>& OutMask) const;

private:
    struct FReceiver
    {
        FVector Position = FVector::ZeroVector;
        FVector Normal = FVector::ZeroVector;
        int32 Triangle = INDEX_NONE;
    };

    struct FVertex
    {
        FVector Position;
        FVector Normal;
        FVector2D UV;
    };

    bool Rasterize(const FVertex& A, const FVertex& B, const FVertex& C, FString& OutError);

    FIntPoint Size;
    int32 UVChannel;
    const UObject* SourceAsset = nullptr;
    int32 SourceSlot = INDEX_NONE;
    bool bUseFrontmostUV = false;
    TArray<FReceiver> Receivers;
    UE::Geometry::FDynamicMesh3 Mesh;
    UE::Geometry::FDynamicMeshAABBTree3 Spatial;
};
