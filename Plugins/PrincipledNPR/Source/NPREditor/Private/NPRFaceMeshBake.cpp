#include "NPRFaceMeshBake.h"

#include "Async/ParallelFor.h"
#include "Components/SkinnedMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "NPRFaceBakeLibrary.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "SkeletalRenderPublic.h"
#include "StaticMeshResources.h"

bool FNPRFaceMeshBake::LoadPose(const FNPRFaceBakePose& Pose, FString& OutError)
{
    const UMeshComponent* Component = Pose.Mesh;
    if (!IsValid(Component) || Pose.Slot < 0 || Pose.Slot >= Component->GetNumMaterials()
        || Pose.HeadFrame.ContainsNaN() || !Pose.HeadFrame.IsRotationNormalized()
        || !Pose.HeadFrame.GetScale3D().Equals(FVector::OneVector))
    {
        OutError = TEXT("请提供有效的 Mesh、材质槽与头部坐标。头部坐标使用单位缩放。");
        return false;
    }

    const auto* Static = Cast<UStaticMeshComponent>(Component);
    const auto* Skinned = Cast<USkinnedMeshComponent>(Component);
    const UObject* Asset = Static ? static_cast<const UObject*>(Static->GetStaticMesh())
        : Skinned ? static_cast<const UObject*>(Skinned->GetSkinnedAsset()) : nullptr;
    if (!Asset || (SourceAsset && (SourceAsset != Asset || SourceSlot != Pose.Slot)))
    {
        OutError = TEXT("Face 表情图要求所有姿态使用同一网格资产和材质槽。");
        return false;
    }
    SourceAsset = Asset;
    SourceSlot = Pose.Slot;
    bUseFrontmostUV = Pose.bUseFrontmostUV;
    Receivers.Reset();
    Receivers.SetNum(Size.X * Size.Y);
    Spatial.SetMesh(nullptr, false);
    Mesh.Clear();

    TArray<FVertex> Vertices;
    TArray<uint32> Triangles;
    if (Static)
    {
        const FStaticMeshRenderData* Data = Static->GetStaticMesh()->GetRenderData();
        if (!Data || Data->LODResources.IsEmpty())
        {
            OutError = TEXT("静态网格没有可读取的 LOD0。");
            return false;
        }
        const FStaticMeshLODResources& LOD = Data->LODResources[0];
        const FStaticMeshVertexBuffer& Buffer = LOD.VertexBuffers.StaticMeshVertexBuffer;
        const FPositionVertexBuffer& Positions = LOD.VertexBuffers.PositionVertexBuffer;
        if (UVChannel >= int32(Buffer.GetNumTexCoords()) || !LOD.IndexBuffer.GetAllowCPUAccess())
        {
            OutError = TEXT("静态网格缺少所选 UV 或 CPU 索引数据。请检查 LOD0 和 Allow CPU Access。");
            return false;
        }
        const FIndexArrayView Indices = LOD.IndexBuffer.GetArrayView();
        Vertices.Reserve(Buffer.GetNumVertices());
        for (uint32 Index = 0; Index < Buffer.GetNumVertices(); ++Index)
        {
            Vertices.Add({FVector(Positions.VertexPosition(Index)), FVector(FVector3f(Buffer.VertexTangentZ(Index))),
                FVector2D(Buffer.GetVertexUV(Index, UVChannel))});
        }
        for (const FStaticMeshSection& Section : LOD.Sections)
        {
            if (Section.MaterialIndex == Pose.Slot)
            {
                for (uint32 Index = Section.FirstIndex; Index < Section.FirstIndex + 3 * Section.NumTriangles; ++Index)
                {
                    Triangles.Add(Indices[Index]);
                }
            }
        }
    }
    else
    {
        const FSkeletalMeshRenderData* Data = Skinned->GetSkeletalMeshRenderData();
        if (!Data || Data->LODRenderData.IsEmpty() || !Skinned->IsRenderStateCreated()
            || !Skinned->GetMeshObject())
        {
            OutError = TEXT("请在已打开的 UE 场景中为骨骼网格生成可读取的姿态。");
            return false;
        }
        const FSkeletalMeshLODRenderData& LOD = Data->LODRenderData[0];
        if (UVChannel >= int32(LOD.StaticVertexBuffers.StaticMeshVertexBuffer.GetNumTexCoords()))
        {
            OutError = TEXT("骨骼网格 LOD0 缺少选定的 UV 通道。");
            return false;
        }
        TArray<FFinalSkinVertex> SkinnedVertices;
        Skinned->GetCPUSkinnedVertices(SkinnedVertices, 0);
        if (SkinnedVertices.Num() != int32(LOD.GetNumVertices()))
        {
            OutError = TEXT("Face 烘焙无法读取 LOD0 的完整姿态。");
            return false;
        }
        Vertices.Reserve(SkinnedVertices.Num());
        for (const FFinalSkinVertex& Vertex : SkinnedVertices)
        {
            Vertices.Add({FVector(Vertex.Position), Vertex.TangentZ.ToFVector(),
                Vertex.TextureCoordinates[UVChannel]});
        }

        const auto* SkeletalAsset = Cast<USkeletalMesh>(Asset);
        const FSkeletalMeshLODInfo* LODInfo = SkeletalAsset ? SkeletalAsset->GetLODInfo(0) : nullptr;
        TArray<uint32> Indices;
        LOD.MultiSizeIndexContainer.GetIndexBuffer(Indices);
        for (int32 SectionIndex = 0; SectionIndex < LOD.RenderSections.Num(); ++SectionIndex)
        {
            const FSkelMeshRenderSection& Section = LOD.RenderSections[SectionIndex];
            const int32 Override = LODInfo && LODInfo->LODMaterialMap.IsValidIndex(SectionIndex)
                ? LODInfo->LODMaterialMap[SectionIndex] : INDEX_NONE;
            const int32 Slot = Override == INDEX_NONE ? Section.MaterialIndex : Override;
            if (!Section.bDisabled && Slot == Pose.Slot)
            {
                Triangles.Append(Indices.GetData() + Section.BaseIndex, 3 * Section.NumTriangles);
            }
        }
    }

    for (FVertex& Vertex : Vertices)
    {
        Vertex.Position = Pose.HeadFrame.InverseTransformPositionNoScale(Vertex.Position);
        Vertex.Normal = Pose.HeadFrame.InverseTransformVectorNoScale(Vertex.Normal).GetSafeNormal();
    }
    for (int32 Index = 0; Index < Triangles.Num(); Index += 3)
    {
        if (!Rasterize(Vertices[Triangles[Index]], Vertices[Triangles[Index + 1]],
            Vertices[Triangles[Index + 2]], OutError))
        {
            return false;
        }
    }

    if (!Receivers.ContainsByPredicate([](const FReceiver& Entry) { return Entry.Triangle != INDEX_NONE; }))
    {
        OutError = TEXT("此槽位没有可烘焙的 UV 像素。请检查 UV 通道、材质槽和分辨率。");
        return false;
    }

    Spatial.SetMesh(&Mesh, true);
    return true;
}

bool FNPRFaceMeshBake::Rasterize(const FVertex& A, const FVertex& B, const FVertex& C, FString& OutError)
{
    for (const FVertex* Vertex : {&A, &B, &C})
    {
        if (Vertex->UV.ContainsNaN() || Vertex->UV.X < -KINDA_SMALL_NUMBER || Vertex->UV.Y < -KINDA_SMALL_NUMBER
            || Vertex->UV.X > 1.0 + KINDA_SMALL_NUMBER || Vertex->UV.Y > 1.0 + KINDA_SMALL_NUMBER)
        {
            OutError = TEXT("Face 烘焙需要单个 0–1 UV 图块。所选槽位有顶点超出范围。");
            return false;
        }
    }

    const FVector2D AB = B.UV - A.UV;
    const FVector2D AC = C.UV - A.UV;
    const double Area = FVector2D::CrossProduct(AB, AC);
    const int32 Triangle = Mesh.AppendTriangle(Mesh.AppendVertex(A.Position),
        Mesh.AppendVertex(B.Position), Mesh.AppendVertex(C.Position));
    if (FMath::Abs(Area) <= UE_DOUBLE_SMALL_NUMBER)
    {
        return true;
    }

    const FVector2D UVMin(FMath::Min3(A.UV.X, B.UV.X, C.UV.X), FMath::Min3(A.UV.Y, B.UV.Y, C.UV.Y));
    const FVector2D UVMax(FMath::Max3(A.UV.X, B.UV.X, C.UV.X), FMath::Max3(A.UV.Y, B.UV.Y, C.UV.Y));
    const int32 MinX = FMath::Max(0, FMath::CeilToInt(UVMin.X * Size.X - 0.5));
    const int32 MinY = FMath::Max(0, FMath::CeilToInt(UVMin.Y * Size.Y - 0.5));
    const int32 MaxX = FMath::Min(Size.X - 1, FMath::FloorToInt(UVMax.X * Size.X - 0.5));
    const int32 MaxY = FMath::Min(Size.Y - 1, FMath::FloorToInt(UVMax.Y * Size.Y - 0.5));
    for (int32 Y = MinY; Y <= MaxY; ++Y)
    {
        for (int32 X = MinX; X <= MaxX; ++X)
        {
            const FVector2D Point((X + 0.5) / Size.X, (Y + 0.5) / Size.Y);
            const FVector2D Delta = Point - A.UV;
            const double WeightB = FVector2D::CrossProduct(Delta, AC) / Area;
            const double WeightC = FVector2D::CrossProduct(AB, Delta) / Area;
            const double WeightA = 1.0 - WeightB - WeightC;
            if (FMath::Min3(WeightA, WeightB, WeightC) < -UE_DOUBLE_SMALL_NUMBER)
            {
                continue;
            }
            const FVector Position = WeightA * A.Position + WeightB * B.Position + WeightC * C.Position;
            FReceiver& Receiver = Receivers[Y * Size.X + X];
            if (Receiver.Triangle != INDEX_NONE && !Receiver.Position.Equals(Position, 0.001))
            {
                if (!bUseFrontmostUV)
                {
                    OutError = FString::Printf(TEXT("Face UV 在 (%d, %d) 覆盖了多个表面。请选择不重叠的 UV 或开启保留最靠前表面。"), X, Y);
                    return false;
                }
                if (Position.X <= Receiver.Position.X)
                {
                    continue;
                }
            }
            Receiver.Position = Position;
            Receiver.Normal = (WeightA * A.Normal + WeightB * B.Normal + WeightC * C.Normal).GetSafeNormal();
            Receiver.Triangle = Triangle;
        }
    }
    return true;
}

void FNPRFaceMeshBake::Classify(const FVector& Light, float Threshold, float RayBiasCm, TArray<uint8>& OutMask) const
{
    OutMask.SetNumUninitialized(Receivers.Num());
    ParallelFor(Receivers.Num(), [&](int32 Index)
    {
        const FReceiver& Receiver = Receivers[Index];
        if (Receiver.Triangle == INDEX_NONE)
        {
            OutMask[Index] = 0;
            return;
        }
        const bool bFacesLight = FVector::DotProduct(Receiver.Normal, Light) > Threshold;
        const FRay3d Ray(Receiver.Position + RayBiasCm * Light, Light, true);
        OutMask[Index] = bFacesLight && !Spatial.TestAnyHitTriangle(Ray) ? 2 : 1;
    });
}
