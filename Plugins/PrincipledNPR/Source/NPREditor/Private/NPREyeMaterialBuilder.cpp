#include "NPREyeMaterialBuilder.h"

#include "Materials/Material.h"
#include "Materials/MaterialExpressionAdd.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionConstant4Vector.h"
#include "Materials/MaterialExpressionFunctionInput.h"
#include "Materials/MaterialExpressionGetMaterialAttributes.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/MaterialExpressionMaterialFunctionCall.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionSetMaterialAttributes.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionSubstrate.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureObject.h"
#include "Materials/MaterialExpressionTextureObjectParameter.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialFunctionInterface.h"
#include "Materials/MaterialInstanceConstant.h"
#include "MaterialShared.h"
#include "NPREyeMaterial.h"
#include "NPRRimMaterialBuilder.h"
#include "RHI.h"

namespace
{
using NPREyeMaterial::ESide;

class FEyeMaterialGraph
{
public:
    explicit FEyeMaterialGraph(UMaterial& InMaterial) : Material(InMaterial) {}

    template<typename T> T* Add()
    {
        T* Expression = NewObject<T>(&Material, NAME_None, RF_Transactional);
        Expression->Material = &Material;
        Material.GetExpressionCollection().AddExpression(Expression);
        return Expression;
    }

    static FExpressionInput Output(UMaterialExpression* Expression, int32 Index = 0)
    {
        FExpressionInput Input;
        Input.Connect(Index, Expression);
        return Input;
    }

    FExpressionInput Color(FLinearColor ColorValue)
    {
        auto* Expression = Add<UMaterialExpressionConstant3Vector>();
        Expression->Constant = ColorValue;
        return Output(Expression);
    }

    FExpressionInput Scalar(float ScalarValue)
    {
        auto* Expression = Add<UMaterialExpressionConstant>();
        Expression->R = ScalarValue;
        return Output(Expression);
    }

    FExpressionInput Mix(const FExpressionInput& A, const FExpressionInput& B, const FExpressionInput& Coverage)
    {
        auto* Expression = Add<UMaterialExpressionLinearInterpolate>();
        Expression->A = A;
        Expression->B = B;
        Expression->Alpha = Coverage;
        return Output(Expression);
    }

    FExpressionInput Sum(const FExpressionInput& A, const FExpressionInput& B)
    {
        auto* Expression = Add<UMaterialExpressionAdd>();
        Expression->A = A;
        Expression->B = B;
        return Output(Expression);
    }

    FExpressionInput Multiply(const FExpressionInput& A, const FExpressionInput& B)
    {
        auto* Expression = Add<UMaterialExpressionMultiply>();
        Expression->A = A;
        Expression->B = B;
        return Output(Expression);
    }

    UMaterialExpressionMaterialFunctionCall* Eye(UMaterialFunctionInterface& Function,
        const FExpressionInput& SourceColor, int32 UVChannel, ESide Side, bool bUnlit)
    {
        auto* UV = Add<UMaterialExpressionTextureCoordinate>();
        UV->CoordinateIndex = UVChannel;
        auto* Call = Add<UMaterialExpressionMaterialFunctionCall>();
        Call->SetMaterialFunction(&Function);

        for (FFunctionExpressionInput& Binding : Call->FunctionInputs)
        {
            const UMaterialExpressionFunctionInput* Pin = Binding.ExpressionInput;
            if (!Pin)
            {
                return nullptr;
            }
            if (Pin->InputName == TEXT("MeshUV"))
            {
                Binding.Input = Output(UV);
                continue;
            }
            if (Pin->InputName == TEXT("SourceColor"))
            {
                Binding.Input = SourceColor;
                continue;
            }

            const FName Name = NPREyeMaterial::Parameter(Side, *Pin->InputName.ToString());
            UMaterialExpression* Preview = Pin->Preview.Expression;
            if (const auto* Texture = Cast<UMaterialExpressionTextureObject>(Preview))
            {
                auto* Param = Add<UMaterialExpressionTextureObjectParameter>();
                Param->ParameterName = Name;
                Param->Group = TEXT("Eye");
                Param->Texture = Texture->Texture;
                Param->SamplerType = Texture->SamplerType;
                Binding.Input = Output(Param);
            }
            else if (const auto* Value = Cast<UMaterialExpressionConstant>(Preview))
            {
                auto* Param = Add<UMaterialExpressionScalarParameter>();
                Param->ParameterName = Name;
                Param->Group = TEXT("Eye");
                Param->DefaultValue = Value->R;
                Binding.Input = Output(Param);
            }
            else
            {
                auto* Param = Add<UMaterialExpressionVectorParameter>();
                Param->ParameterName = Name;
                Param->Group = TEXT("Eye");
                if (const auto* RGBA = Cast<UMaterialExpressionConstant4Vector>(Preview))
                {
                    Param->DefaultValue = RGBA->Constant;
                }
                else if (const auto* RGB = Cast<UMaterialExpressionConstant3Vector>(Preview))
                {
                    Param->DefaultValue = RGB->Constant;
                }
                else
                {
                    return nullptr;
                }
                // Unlit receives its color through the Emissive replacement below. Its added
                // Eye emission must not add another full copy of the pigment.
                if (bUnlit && Pin->InputName == TEXT("SurfaceControls"))
                {
                    Param->DefaultValue.G = 1.f;
                }
                Binding.Input = Output(Param, Pin->InputType == FunctionInput_Vector4 ? 5 : 0);
            }
        }
        return Call;
    }

private:
    UMaterial& Material;
};

struct FSurfaceWires
{
    FExpressionInput Base;
    FExpressionInput Emission;
    FExpressionInput Roughness;
    FExpressionInput Specular;
    FExpressionInput Normal;
};

bool ConnectEyeSurface(FEyeMaterialGraph& Graph, UMaterialFunctionInterface& Function, FSurfaceWires& Surface,
    int32 UVChannel, bool bSharedSlot, bool bUnlit, bool bUseNormal, FString& Error)
{
    const FExpressionInput Source = bUnlit ? Surface.Emission : Surface.Base;
    const int32 Count = bSharedSlot ? 2 : 1;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const ESide Side = Index == 0 ? ESide::Primary : ESide::Secondary;
        auto* Call = Graph.Eye(Function, Source, UVChannel, Side, bUnlit);
        if (!Call || Call->FunctionOutputs.Num() != 8)
        {
            Error = TEXT("Eye 材质函数的实际输入或输出与后端契约不匹配。");
            return false;
        }

        const auto EyeColor = Graph.Output(Call, 0);
        const auto Coverage = Graph.Output(Call, 1);
        const auto Emission = Graph.Output(Call, 2);
        if (bUnlit)
        {
            Surface.Emission = Graph.Sum(Graph.Mix(Surface.Emission, EyeColor, Coverage), Emission);
        }
        else
        {
            Surface.Base = Graph.Mix(Surface.Base, Graph.Multiply(EyeColor, Graph.Output(Call, 7)), Coverage);
            Surface.Emission = Graph.Sum(Surface.Emission, Emission);
            Surface.Roughness = Graph.Mix(Surface.Roughness, Graph.Output(Call, 3), Coverage);
            Surface.Specular = Graph.Mix(Surface.Specular, Graph.Output(Call, 4), Coverage);
            if (bUseNormal)
            {
                Surface.Normal = Graph.Mix(Surface.Normal, Graph.Output(Call, 5), Graph.Output(Call, 6));
            }
        }
    }
    return true;
}

// Existing named sources can carry the Eye graph as independent surface color/emission pins.
bool ExtendEyeMaterial(UMaterial& Material, UMaterialFunctionInterface& Function, int32 UVChannel,
    bool bSharedSlot, FString& Error)
{
    FEyeMaterialGraph Graph(Material);
    auto* Data = Material.GetEditorOnlyData();
    auto* Root = Data->FrontMaterial.Expression;
    bool bUnlit = Material.GetShadingModels().IsUnlit();
    FExpressionInput *Base = nullptr, *Emission = nullptr, *Roughness = nullptr, *Specular = nullptr, *Normal = nullptr;
    if (auto* Toon = Cast<UMaterialExpressionSubstrateToonBSDF>(Root))
    {
        Base = &Toon->BaseColor; Emission = &Toon->EmissiveColor;
        Roughness = &Toon->Roughness; Specular = &Toon->Specular; Normal = &Toon->Normal;
    }
    else if (auto* Models = Cast<UMaterialExpressionSubstrateShadingModels>(Root))
    {
        Base = &Models->BaseColor; Emission = &Models->EmissiveColor;
        Roughness = &Models->Roughness; Specular = &Models->Specular; Normal = &Models->Normal;
        bUnlit = Models->ShadingModelOverride == MSM_Unlit;
    }
    else if (auto* Eye = Cast<UMaterialExpressionSubstrateEyeBSDF>(Root))
    {
        Base = &Eye->DiffuseColor; Emission = &Eye->EmissiveColor;
        Roughness = &Eye->Roughness; Normal = &Eye->CorneaNormal;
    }
    else if (auto* Unlit = Cast<UMaterialExpressionSubstrateUnlitBSDF>(Root))
    {
        Emission = &Unlit->EmissiveColor; bUnlit = true;
    }
    else if (Root)
    {
        Error = TEXT("当前 Substrate 材质采用 Eye 暂不支持的根节点。请选择兼容的单层眼部材质。");
        return false;
    }

    const auto MixSurface = [&](FSurfaceWires& Wires, bool bNormal)
    {
        return ConnectEyeSurface(Graph, Function, Wires, UVChannel, bSharedSlot, bUnlit, bNormal, Error);
    };
    if (Root)
    {
        FSurfaceWires Wires{
            Base && Base->Expression ? *Base : Graph.Color(FLinearColor(0.18f, 0.18f, 0.18f)),
            Emission->Expression ? *Emission : Graph.Color(FLinearColor::Black),
            Roughness && Roughness->Expression ? *Roughness : Graph.Scalar(0.5f),
            Specular && Specular->Expression ? *Specular : Graph.Scalar(0.5f),
            Normal && Normal->Expression ? *Normal : Graph.Color(FLinearColor(0, 0, 1))
        };
        // Direct Substrate graphs can carry world-space normal contracts. Keep original normal pins
        // until a source explicitly declares the sampled normal's coordinate space.
        if (!MixSurface(Wires, false))
        {
            return false;
        }
        *Emission = Wires.Emission;
        if (!bUnlit)
        {
            *Base = Wires.Base;
            *Roughness = Wires.Roughness;
            if (Specular)
            {
                *Specular = Wires.Specular;
            }
        }
        return true;
    }

    if (Material.bUseMaterialAttributes && Data->MaterialAttributes.Expression)
    {
        const FExpressionInput Source = Data->MaterialAttributes;
        auto* Get = Graph.Add<UMaterialExpressionGetMaterialAttributes>();
        Get->MaterialAttributes.Connect(Source.OutputIndex, Source.Expression);
        FSurfaceWires Wires{
            Graph.Output(Get, Get->CreateOrGetOutputAttribute(MP_BaseColor)),
            Graph.Output(Get, Get->CreateOrGetOutputAttribute(MP_EmissiveColor)),
            Graph.Output(Get, Get->CreateOrGetOutputAttribute(MP_Roughness)),
            Graph.Output(Get, Get->CreateOrGetOutputAttribute(MP_Specular)),
            Graph.Output(Get, Get->CreateOrGetOutputAttribute(MP_Normal))
        };
        const bool bUseNormal = Material.bTangentSpaceNormal;
        if (!MixSurface(Wires, bUseNormal))
        {
            return false;
        }
        auto* Set = Graph.Add<UMaterialExpressionSetMaterialAttributes>();
        *Set->GetInput(0) = Source;
        Set->ConnectInputAttribute(MP_EmissiveColor, Wires.Emission.Expression, Wires.Emission.OutputIndex);
        if (!bUnlit)
        {
            Set->ConnectInputAttribute(MP_BaseColor, Wires.Base.Expression, Wires.Base.OutputIndex);
            Set->ConnectInputAttribute(MP_Roughness, Wires.Roughness.Expression, Wires.Roughness.OutputIndex);
            Set->ConnectInputAttribute(MP_Specular, Wires.Specular.Expression, Wires.Specular.OutputIndex);
            if (bUseNormal)
            {
                Set->ConnectInputAttribute(MP_Normal, Wires.Normal.Expression, Wires.Normal.OutputIndex);
            }
        }
        Data->MaterialAttributes.Connect(0, Set);
        return true;
    }

    FSurfaceWires Wires{
        Data->BaseColor.Expression ? FExpressionInput(Data->BaseColor) : Graph.Color(FLinearColor(Data->BaseColor.Constant)),
        Data->EmissiveColor.Expression ? FExpressionInput(Data->EmissiveColor) : Graph.Color(FLinearColor(Data->EmissiveColor.Constant)),
        Data->Roughness.Expression ? FExpressionInput(Data->Roughness) : Graph.Scalar(Data->Roughness.Constant),
        Data->Specular.Expression ? FExpressionInput(Data->Specular) : Graph.Scalar(Data->Specular.Constant),
        Data->Normal.Expression ? FExpressionInput(Data->Normal) : Graph.Color(FLinearColor(0, 0, 1))
    };
    const bool bUseNormal = Material.bTangentSpaceNormal;
    if (!MixSurface(Wires, bUseNormal))
    {
        return false;
    }
    const auto ConnectProperty = [&Material](EMaterialProperty Property, const FExpressionInput& Wire)
    {
        Material.GetExpressionInputForProperty(Property)->Connect(Wire.OutputIndex, Wire.Expression);
    };
    Data->EmissiveColor.UseConstant = false;
    ConnectProperty(MP_EmissiveColor, Wires.Emission);
    if (!bUnlit)
    {
        Data->BaseColor.UseConstant = Data->Specular.UseConstant = Data->Roughness.UseConstant = false;
        ConnectProperty(MP_BaseColor, Wires.Base);
        ConnectProperty(MP_Roughness, Wires.Roughness);
        ConnectProperty(MP_Specular, Wires.Specular);
        if (bUseNormal)
        {
            Data->Normal.UseConstant = false;
            ConnectProperty(MP_Normal, Wires.Normal);
        }
    }
    return true;
}
}

UMaterialInstanceConstant* NPREyeMaterialBuilder::Build(UMaterialInterface* Source, int32 UVChannel,
    bool bSharedSlot, FString& Error)
{
    Error.Reset();
    if (!IsValid(Source) || !IsValid(Source->GetMaterial()) || Source->GetMaterial()->MaterialDomain != MD_Surface ||
        (Source->GetBlendMode() != BLEND_Opaque && Source->GetBlendMode() != BLEND_Masked) ||
        UVChannel < 0 || UVChannel > 7)
    {
        Error = TEXT("Eye 派生需要有效的不透明或 Masked 表面材质，以及 0–7 的 UV 通道。");
        return nullptr;
    }
    auto* Function = LoadObject<UMaterialFunctionInterface>(
        nullptr, TEXT("/PrincipledNPR/Eye/MF_NPREyeAppearance.MF_NPREyeAppearance"));
    if (!Function)
    {
        Error = TEXT("缺少已保存的 MF_NPREyeAppearance。");
        return nullptr;
    }
    auto* Material = DuplicateObject<UMaterial>(Source->GetMaterial(), GetTransientPackage());
    Material->ClearFlags(RF_Public | RF_Standalone);
    Material->SetFlags(RF_Transient);
    if (!ExtendEyeMaterial(*Material, *Function, UVChannel, bSharedSlot, Error))
    {
        return nullptr;
    }
    Material->PostEditChange();
    auto* Preview = NewObject<UMaterialInstanceConstant>(GetTransientPackage(), NAME_None, RF_Transient);
    Preview->SetParentEditorOnly(Material);
    CopyNPRSurfaceParameters(*Source, *Preview, true);
    Preview->PostEditChange();
    Preview->EnsureIsComplete();
    const FMaterialResource* Resource = Preview->GetMaterialResource(GMaxRHIShaderPlatform);
    if (!Resource || !Resource->GetCompileErrors().IsEmpty())
    {
        Error = TEXT("Eye 预览材质未编译成功：") + (Resource
            ? FString::Join(Resource->GetCompileErrors(), LINE_TERMINATOR) : FString(TEXT("没有材质资源")));
        return nullptr;
    }
    return Preview;
}

UMaterialInstanceConstant* NPREyeMaterialBuilder::Bake(UMaterialInstanceConstant* Preview,
    const FString& Root, FString& Error)
{
    return NPRMatCapMaterialBuilder::Bake(Preview, Root, Error, TEXT("Eye"));
}
