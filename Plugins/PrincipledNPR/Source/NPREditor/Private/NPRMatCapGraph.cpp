#include "NPRMatCapGraph.h"

#include "Engine/Texture2D.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionAdd.h"
#include "Materials/MaterialExpressionCameraVectorWS.h"
#include "Materials/MaterialExpressionComponentMask.h"
#include "Materials/MaterialExpressionFunctionInput.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/MaterialExpressionMaterialFunctionCall.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionNormalize.h"
#include "Materials/MaterialExpressionPixelNormalWS.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionSubstrate.h"
#include "Materials/MaterialExpressionTextureObjectParameter.h"
#include "Materials/MaterialExpressionTransform.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionVertexNormalWS.h"
#include "Materials/MaterialFunctionInterface.h"

namespace NPRMatCapGraph
{
namespace
{
class FNodes
{
public:
    explicit FNodes(UMaterial& InMaterial) : Material(InMaterial) {}

    template<class T>
    T* Create(int32 Column, const TCHAR* Description = TEXT(""))
    {
        auto* Node = NewObject<T>(&Material, NAME_None, RF_Transactional);
        Node->Material = &Material;
        Node->Desc = Description;
        Node->MaterialExpressionEditorX = -2560 + 240 * Column;
        Node->MaterialExpressionEditorY = 640 + 185 * Rows[Column]++;
        Material.GetExpressionCollection().AddExpression(Node);
        return Node;
    }

    UMaterialExpression* Channels(int32 Column, UMaterialExpression* Source, bool R, bool G, bool B)
    {
        auto* Node = Create<UMaterialExpressionComponentMask>(Column);
        Node->Input.Connect(0, Source);
        Node->R = R;
        Node->G = G;
        Node->B = B;
        Node->A = false;
        return Node;
    }

    UMaterialExpression* Scalar(const TCHAR* Name, float Default, float Min = 0, float Max = 1)
    {
        auto* Node = Create<UMaterialExpressionScalarParameter>(0);
        Node->Group = TEXT("MatCap");
        Node->ParameterName = Name;
        Node->DefaultValue = Default;
        Node->SliderMin = Min;
        Node->SliderMax = Max;
        return Node;
    }

    UMaterialExpression* ToCamera(int32 Column, UMaterialExpression* Source)
    {
        auto* Node = Create<UMaterialExpressionTransform>(Column);
        Node->Input.Connect(0, Source);
        Node->TransformSourceType = TRANSFORMSOURCE_World;
        Node->TransformType = TRANSFORM_Camera;
        return Node;
    }

    UMaterialExpressionLinearInterpolate* Lerp(int32 Column, UMaterialExpression* A, UMaterialExpression* B, UMaterialExpression* Alpha)
    {
        auto* Node = Create<UMaterialExpressionLinearInterpolate>(Column);
        Node->A.Connect(0, A);
        Node->B.Connect(0, B);
        Node->Alpha.Connect(0, Alpha);
        return Node;
    }

    UMaterialExpression* TextureObject(const TCHAR* Name, UTexture2D* Default)
    {
        auto* Node = Create<UMaterialExpressionTextureObjectParameter>(0);
        Node->Group = TEXT("MatCap");
        Node->ParameterName = Name;
        Node->Texture = Default;
        Node->SamplerType = SAMPLERTYPE_Color;
        return Node;
    }

    UMaterialExpression* Vector(const TCHAR* Name, FLinearColor Default)
    {
        auto* Node = Create<UMaterialExpressionVectorParameter>(0);
        Node->ParameterName = Name;
        Node->Group = TEXT("MatCap");
        Node->DefaultValue = Default;
        return Node;
    }

private:
    UMaterial& Material;
    int32 Rows[12] = {};
};

const FExpressionInput* GetSubstrateNormal(const UMaterial& Material)
{
    const auto* Root = Material.GetEditorOnlyData()->FrontMaterial.Expression;
    if (const auto* Toon = Cast<UMaterialExpressionSubstrateToonBSDF>(Root)) return &Toon->Normal;
    if (const auto* Slab = Cast<UMaterialExpressionSubstrateSlabBSDF>(Root)) return &Slab->Normal;
    if (const auto* Models = Cast<UMaterialExpressionSubstrateShadingModels>(Root)) return &Models->Normal;
    return nullptr;
}

UMaterialExpressionLinearInterpolate* FindLegacyNormalBlend(const UMaterial& Material)
{
    if (!GetSubstrateNormal(Material)) return nullptr;
    for (UMaterialExpression* Expression : Material.GetExpressions())
    {
        auto* Blend = Cast<UMaterialExpressionLinearInterpolate>(Expression);
        if (!Blend || !Blend->A.Expression || !Blend->A.Expression->IsA<UMaterialExpressionVertexNormalWS>() ||
            !Blend->B.Expression || !Blend->B.Expression->IsA<UMaterialExpressionPixelNormalWS>()) continue;
        const auto* Influence = Cast<UMaterialExpressionScalarParameter>(Blend->Alpha.Expression);
        if (Influence && Influence->ParameterName == NormalInfluence) return Blend;
    }
    return nullptr;
}

void ConnectSubstrateNormal(FNodes& Nodes, const UMaterial& Material, const FExpressionInput& Normal,
    UMaterialExpressionLinearInterpolate& Blend)
{
    if (Normal.GetTracedInput().Expression)
    {
        auto* ToWorld = Nodes.Create<UMaterialExpressionTransform>(0);
        ToWorld->Input = Normal;
        ToWorld->TransformSourceType = Material.bTangentSpaceNormal ? TRANSFORMSOURCE_Tangent : TRANSFORMSOURCE_World;
        ToWorld->TransformType = TRANSFORM_World;
        ToWorld->MaterialExpressionEditorY = Blend.MaterialExpressionEditorY - 185;
        Blend.B.Connect(0, ToWorld);
    }
    else
    {
        Blend.B = Blend.A;
    }
}
}

bool NeedsSubstrateNormalUpgrade(const UMaterial& Material)
{
    return FindLegacyNormalBlend(Material) != nullptr;
}

void UpgradeSubstrateNormal(UMaterial& Material)
{
    if (auto* Blend = FindLegacyNormalBlend(Material))
    {
        FNodes Nodes(Material);
        ConnectSubstrateNormal(Nodes, Material, *GetSubstrateNormal(Material), *Blend);
    }
}

UMaterialExpressionMaterialFunctionCall* Add(UMaterial& Material)
{
    auto* White = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));
    auto* Black = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/Black.Black"));
    auto* Function = LoadObject<UMaterialFunctionInterface>(nullptr, TEXT("/PrincipledNPR/MatCap/MF_MatCap.MF_MatCap"));
    if (!White || !Black || !Function)
    {
        return nullptr;
    }

    FNodes Nodes(Material);
    auto* Call = Nodes.Create<UMaterialExpressionMaterialFunctionCall>(5, TEXT("NPR MatCap"));
    if (!Call->SetMaterialFunction(Function))
    {
        return nullptr;
    }

    auto* SmoothNormal = Nodes.Create<UMaterialExpressionVertexNormalWS>(0);
    auto* NormalBlend = Nodes.Lerp(1, SmoothNormal, SmoothNormal, Nodes.Scalar(NormalInfluence, 1));
    if (const auto* SubstrateNormal = GetSubstrateNormal(Material))
    {
        // A Substrate BSDF owns its normal. PixelNormalWS does not read the BSDF input.
        ConnectSubstrateNormal(Nodes, Material, *SubstrateNormal, *NormalBlend);
    }
    else
    {
        NormalBlend->B.Connect(0, Nodes.Create<UMaterialExpressionPixelNormalWS>(0));
    }
    auto* Normalize = Nodes.Create<UMaterialExpressionNormalize>(2);
    Normalize->VectorInput.Connect(0, NormalBlend);

    auto* Ray = Nodes.Create<UMaterialExpressionMultiply>(3);
    Ray->A.Connect(0, Nodes.ToCamera(2, Nodes.Create<UMaterialExpressionCameraVectorWS>(1)));
    Ray->ConstB = -1.f;

    const TPair<FName, UMaterialExpression*> Pins[] = {
        {TEXT("CameraNormal"), Nodes.ToCamera(3, Normalize)},
        {TEXT("CameraRay"), Ray},
        {TEXT("Perspective"), Nodes.Scalar(Perspective, 0)},
        {TEXT("MatCapTexture"), Nodes.TextureObject(Texture, Black)},
        {TEXT("MaskTexture"), Nodes.TextureObject(Mask, White)},
        {TEXT("Weight"), Nodes.Scalar(Weight, 0)},
        {TEXT("Tint"), Nodes.Channels(1, Nodes.Vector(Tint, FLinearColor::White), true, true, true)},
        {TEXT("UVScale"), Nodes.Channels(1, Nodes.Vector(UVScale, FLinearColor(1, 1, 0)), true, true, false)},
        {TEXT("UVOffset"), Nodes.Channels(1, Nodes.Vector(UVOffset, FLinearColor(0, 0, 0)), true, true, false)},
        {TEXT("RotationDegrees"), Nodes.Scalar(Rotation, 0, -180, 180)},
        {TEXT("MipBias"), Nodes.Scalar(MipBias, 0, 0, 8)},
        {TEXT("Intensity"), Nodes.Scalar(Intensity, 1, 0, 4)},
        {TEXT("MaskChannel"), Nodes.Scalar(MaskChannel, 0, 0, 3)},
        {TEXT("MaskStrength"), Nodes.Scalar(MaskStrength, 1)},
        {TEXT("InvertMask"), Nodes.Scalar(InvertMask, 0)},
    };
    for (const auto& Pin : Pins)
    {
        auto* Input = Call->FunctionInputs.FindByPredicate([&Pin](const FFunctionExpressionInput& Entry)
        {
            return Entry.ExpressionInput && Entry.ExpressionInput->InputName == Pin.Key;
        });
        if (!Input)
        {
            return nullptr;
        }
        Input->Input.Connect(0, Pin.Value);
    }
    return Call;
}
}
