#include "NPREyeBinding.h"

#include "Components/MeshComponent.h"
#include "Components/SkinnedMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "StaticMeshResources.h"
#include "NPRStyleProfile.h"

namespace
{
bool HasEyeUV(const UMeshComponent& Mesh, int32 Channel)
{
    if (const auto* Static = Cast<UStaticMeshComponent>(&Mesh))
    {
        const UStaticMesh* Asset = Static->GetStaticMesh();
        const auto* Data = Asset ? Asset->GetRenderData() : nullptr;
        if (!Data || Data->LODResources.IsEmpty())
        {
            return false;
        }
        for (const FStaticMeshLODResources& LOD : Data->LODResources)
        {
            if (Channel >= int32(LOD.VertexBuffers.StaticMeshVertexBuffer.GetNumTexCoords()))
            {
                return false;
            }
        }
        return true;
    }
    const auto* Skinned = Cast<USkinnedMeshComponent>(&Mesh);
    const auto* Data = Skinned ? Skinned->GetSkeletalMeshRenderData() : nullptr;
    if (!Data || Data->LODRenderData.IsEmpty())
    {
        return false;
    }
    for (const FSkeletalMeshLODRenderData& LOD : Data->LODRenderData)
    {
        if (Channel >= int32(LOD.GetNumTexCoords()))
        {
            return false;
        }
    }
    return true;
}
}

bool FNPREyeWorldFrame::Resolve(const UMeshComponent& Mesh, const FNPREyeFrame& Frame,
    FNPREyeWorldFrame& OutFrame, FString& Error)
{
    if (!Frame.Validate(&Mesh, Error))
    {
        return false;
    }
    FTransform Transform = Mesh.GetComponentTransform();
    if (!Frame.Bone.IsNone())
    {
        const auto& Skinned = static_cast<const USkinnedMeshComponent&>(Mesh);
        Transform = Skinned.GetBoneTransform(Skinned.GetBoneIndex(Frame.Bone));
    }

    const FVector LocalForward = Frame.Forward.GetSafeNormal();
    const FVector LocalRight = FVector::CrossProduct(Frame.Up, LocalForward).GetSafeNormal();
    const FVector LocalUp = FVector::CrossProduct(LocalForward, LocalRight);
    const FVector RightScaled = Transform.TransformVector(LocalRight);
    const FVector UpScaled = Transform.TransformVector(LocalUp);
    const FVector ForwardScaled = Transform.TransformVector(LocalForward);
    if (RightScaled.ContainsNaN() || UpScaled.ContainsNaN() || ForwardScaled.ContainsNaN() ||
        RightScaled.IsNearlyZero() || UpScaled.IsNearlyZero() || ForwardScaled.IsNearlyZero())
    {
        Error = TEXT("眼部骨骼或组件的变换含无效比例。");
        return false;
    }

    FNPREyeWorldFrame Resolved;
    Resolved.Center = Transform.TransformPosition(Frame.Center);
    Resolved.Forward = ForwardScaled.GetSafeNormal();
    Resolved.Right = (RightScaled - FVector::DotProduct(RightScaled, Resolved.Forward) * Resolved.Forward).GetSafeNormal();
    Resolved.Up = FVector::CrossProduct(Resolved.Forward, Resolved.Right);
    if (FVector::DotProduct(Resolved.Up, UpScaled) < 0.)
    {
        Resolved.Right = -Resolved.Right;
        Resolved.Up = -Resolved.Up;
    }
    Resolved.Radius = Frame.Radius * FMath::Sqrt(RightScaled.Size() * UpScaled.Size());

    if (Resolved.Center.ContainsNaN() || Resolved.Right.IsNearlyZero() ||
        !FMath::IsFinite(Resolved.Radius) || Resolved.Radius <= UE_SMALL_NUMBER)
    {
        Error = TEXT("眼部世界空间变换不能构成有效的求交基底。");
        return false;
    }
    OutFrame = Resolved;
    return true;
}

bool FNPREyeSide::Resolve(FNPREyeParameters& OutParameters, FString& Error) const
{
    if (Profile && !IsValid(Profile))
    {
        Error = TEXT("Eye 风格资源引用无效。");
        return false;
    }
    return Profile ? Profile->ResolveEyeParameters(Overrides, OutParameters, Error)
        : Overrides.Resolve(FNPREyeParameters{}, OutParameters, Error);
}

bool FNPREyeSlot::Resolve(FNPREyeParameters& OutPrimary, FNPREyeParameters& OutSecondary, FString& Error) const
{
    Error.Reset();
    if (!IsValid(Mesh) || Slot < 0 || Slot >= Mesh->GetNumMaterials())
    {
        Error = TEXT("请选择有效的眼睛网格和材质槽。");
        return false;
    }

    FNPREyeParameters PrimaryParameters;
    FNPREyeParameters SecondaryParameters;
    if (!Primary.Resolve(PrimaryParameters, Error) ||
        (bSharedSlot && !Secondary.Resolve(SecondaryParameters, Error)))
    {
        return false;
    }

    if ((PrimaryParameters.IsActive() || SecondaryParameters.IsActive()) &&
        (!Primary.Frame.Validate(Mesh, Error) || (bSharedSlot && !Secondary.Frame.Validate(Mesh, Error))))
    {
        return false;
    }

    if ((PrimaryParameters.IsActive() || SecondaryParameters.IsActive()) && !HasEyeUV(*Mesh, Primary.Frame.UVChannel))
    {
        Error = TEXT("所选眼部 UV 通道需要存在于目标网格的全部可用 LOD。");
        return false;
    }
    const auto RequiresGeometry = [](const FNPREyeParameters& Parameters, const FNPREyeFrame& Frame)
    {
        return Parameters.IsActive() && Parameters.DepthMode == ENPREyeDepthMode::Geometry && !Frame.bPhysicalLayers;
    };
    if (RequiresGeometry(PrimaryParameters, Primary.Frame) || RequiresGeometry(SecondaryParameters, Secondary.Frame))
    {
        Error = TEXT("Geometry 需要已制作内层虹膜和外层角膜的网格。请先确认绑定数据中的真实分层。");
        return false;
    }

    if (bSharedSlot && (PrimaryParameters.IsActive() || SecondaryParameters.IsActive()))
    {
        const FVector2D Delta = (Primary.Frame.RegionCenter - Secondary.Frame.RegionCenter).GetAbs();
        const FVector2D Extents = Primary.Frame.RegionExtent + Secondary.Frame.RegionExtent;
        if (Primary.Frame.UVChannel != Secondary.Frame.UVChannel ||
            (Delta.X < Extents.X - UE_SMALL_NUMBER && Delta.Y < Extents.Y - UE_SMALL_NUMBER))
        {
            Error = TEXT("共享眼睛槽需要在同一 UV 通道中声明两个独立且不交叠的分区。");
            return false;
        }
    }

    OutPrimary = MoveTemp(PrimaryParameters);
    OutSecondary = MoveTemp(SecondaryParameters);
    return true;
}
