#include "NPRHairMaterialBuilder.h"

#include "Engine/Texture2D.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionAdd.h"
#include "Materials/MaterialExpressionCameraVectorWS.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionFunctionInput.h"
#include "Materials/MaterialExpressionFunctionOutput.h"
#include "Materials/MaterialExpressionGetMaterialAttributes.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/MaterialExpressionMaterialFunctionCall.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionSetMaterialAttributes.h"
#include "Materials/MaterialExpressionSkyAtmosphereLightDirection.h"
#include "Materials/MaterialExpressionSubstrate.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Materials/MaterialExpressionTransform.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionVertexColor.h"
#include "Materials/MaterialFunction.h"
#include "Materials/MaterialFunctionInterface.h"
#include "Materials/MaterialInstanceConstant.h"
#include "MaterialShared.h"
#include "NPRHairParameters.h"
#include "NPRRimMaterialBuilder.h"

namespace
{
class FHairGraph
{
public:
    explicit FHairGraph(UMaterial& InMaterial) : Material(InMaterial) {}

    template<class T>
    T* Add(const TCHAR* Description = TEXT(""))
    {
        auto* Node = NewObject<T>(&Material, NAME_None, RF_Transactional);
        Node->Material = &Material;
        Node->Desc = Description;
        const int32 Index = NodeIndex++;
        Node->MaterialExpressionEditorX = -3000 + 300 * (Index / 14);
        Node->MaterialExpressionEditorY = 1200 + 180 * (Index % 14);
        Material.GetExpressionCollection().AddExpression(Node);
        return Node;
    }

    FExpressionInput UV(int32 Channel = 0)
    {
        auto* Coordinate = Add<UMaterialExpressionTextureCoordinate>();
        Coordinate->CoordinateIndex = Channel;
        return Out(Coordinate);
    }

    static FExpressionInput Out(UMaterialExpression* Node, int32 OutputIndex = 0)
    {
        FExpressionInput W;
        W.Connect(OutputIndex, Node);
        return W;
    }

    FExpressionInput Value(float V)
    {
        auto* N = Add<UMaterialExpressionConstant>();
        N->R = V;
        return Out(N);
    }

    FExpressionInput Color(FLinearColor V)
    {
        auto* N = Add<UMaterialExpressionConstant3Vector>();
        N->Constant = V;
        return Out(N);
    }

    FExpressionInput Scalar(FName Name, float V)
    {
        auto* N = Add<UMaterialExpressionScalarParameter>();
        N->Group = TEXT("Hair");
        N->ParameterName = Name;
        N->DefaultValue = V;
        return Out(N);
    }

    FExpressionInput Scalar(const TCHAR* Name, float V)
    {
        return Scalar(NPRHairMaterial::Parameter(Name), V);
    }

    FExpressionInput Vector(FName Name, FLinearColor V, bool bUseAlpha = false)
    {
        auto* N = Add<UMaterialExpressionVectorParameter>();
        N->Group = TEXT("Hair");
        N->ParameterName = Name;
        N->DefaultValue = V;
        return Out(N, bUseAlpha ? 5 : 0);
    }

    UMaterialExpressionTextureSampleParameter2D* Sample(FName Name, const FExpressionInput& UV, bool bWhite = true)
    {
        auto* N = Add<UMaterialExpressionTextureSampleParameter2D>();
        N->Group = TEXT("Hair");
        N->ParameterName = Name;
        N->Texture = NPRHairMaterial::DefaultTexture(bWhite);
        N->SamplerType = SAMPLERTYPE_Color;
        N->Coordinates = UV;
        return N;
    }

    UMaterialExpressionTextureSampleParameter2D* Sample(const TCHAR* Name, const FExpressionInput& UV)
    {
        return Sample(NPRHairMaterial::Parameter(Name), UV);
    }

    template<class T>
    FExpressionInput Binary(const FExpressionInput& A, const FExpressionInput& B)
    {
        auto* N = Add<T>();
        N->A = A;
        N->B = B;
        return Out(N);
    }

    FExpressionInput Interpolate(const FExpressionInput& A, const FExpressionInput& B, const FExpressionInput& Alpha)
    {
        auto* N = Add<UMaterialExpressionLinearInterpolate>();
        N->A = A;
        N->B = B;
        N->Alpha = Alpha;
        return Out(N);
    }

    FExpressionInput Math(const TCHAR* Description, ECustomMaterialOutputType Type, const TCHAR* Code,
        std::initializer_list<TPair<const TCHAR*, FExpressionInput>> Inputs)
    {
        auto* N = Add<UMaterialExpressionCustom>(Description);
        N->Description = Description;
        N->OutputType = Type;
        N->Code = Code;
        for (const auto& Input : Inputs)
        {
            auto& Field = N->Inputs.AddDefaulted_GetRef();
            Field.InputName = Input.Key;
            Field.Input = Input.Value;
        }
        return Out(N);
    }

    FExpressionInput ToTangent(const FExpressionInput& World)
    {
        auto* Transform = Add<UMaterialExpressionTransform>();
        Transform->Input = World;
        Transform->TransformSourceType = TRANSFORMSOURCE_World;
        Transform->TransformType = TRANSFORM_Tangent;
        return Out(Transform);
    }

    FExpressionInput KeyLightTangent()
    {
        using namespace NPRHairMaterial;
        auto* Sun = Add<UMaterialExpressionSkyAtmosphereLightDirection>(TEXT("Atmosphere Sun Light 0"));
        Sun->LightIndex = 0;
        const auto PreviewLight = Vector(Parameter(TEXT("PreviewLight")), FLinearColor::Black);
        const auto Key = Math(TEXT("World key light with optional preview direction"), CMOT_Float3,
            TEXT("return dot(Preview, Preview) > 1e-4 ? Preview : Sun;"),
            {{TEXT("Preview"), PreviewLight}, {TEXT("Sun"), Out(Sun)}});
        return ToTangent(Key);
    }

    FExpressionInput AddDirectionalHighlights(const FExpressionInput& UV, const FExpressionInput& Axis,
        const FExpressionInput& View, const FExpressionInput& Mask)
    {
        using namespace NPRHairMaterial;
        const auto Half = Math(TEXT("Kajiya–Kay local half vector and confidence"), CMOT_Float4,
            TEXT(R"(
                float3 OffsetView = View + float3(Axis * ViewOffset, 0);
                float3 V = dot(OffsetView, OffsetView) > 1e-4 ? normalize(OffsetView) : View;
                float l2 = dot(Light, Light);
                float3 L = l2 > 1e-4 ? Light * rsqrt(l2) : V;
                float3 S = V + lerp(V, L, LightWeight);
                float m = length(S);
                return float4(S / max(m, 1e-4), smoothstep(.01, .08, m));
            )"),
            {{TEXT("View"), View}, {TEXT("Axis"), Axis}, {TEXT("Light"), KeyLightTangent()},
             {TEXT("ViewOffset"), Scalar(TEXT("ViewOffset"), 0)}, {TEXT("LightWeight"), Scalar(TEXT("KeyInfluence"), 1)}});

        auto Result = Color(FLinearColor::Black);
        for (int32 Index = 0; Index < FNPRHairKajiyaKay::MaxLayers; ++Index)
        {
            const auto Param = [Index](const TCHAR* Field) { return SpecularParameter(Index, Field); };
            auto* Noise = Sample(Param(TEXT("Noise")), UV);
            auto* LocalMask = Sample(Param(TEXT("Mask")), UV);
            Noise->SamplerSource = LocalMask->SamplerSource = SSM_Wrap_WorldGroupSettings;
            const auto Band = Math(TEXT("Kajiya–Kay shifted angular lobe"), CMOT_Float2,
                TEXT(R"(
                    float shift = clamp(Angles.x + (2 * Noise - 1) * Angles.w, -1.04719755, 1.04719755);
                    float3 T = float3(Axis * cos(shift), sin(shift));
                    float c = clamp(dot(T, Half.xyz), -1, 1);
                    float a = abs(asin(c));
                    float z = a / max(Angles.y, .00872665);
                    float edge = clamp(max(Softness, .75 * fwidth(z)), .001, 1);
                    float smoothBand = 1 - smoothstep(1 - edge, 1 + edge, z);
                    float cosine = pow(sqrt(max(0, 1 - c * c)), Angles.z);
                    return float2(lerp(smoothBand, cosine, Profile) * Half.w, saturate(z));
                )"),
                {{TEXT("Axis"), Axis}, {TEXT("Half"), Half}, {TEXT("Noise"), Out(Noise, 1)},
                 {TEXT("Angles"), Vector(Param(TEXT("Angles")), FLinearColor(0, .122173f, 92.64f, 0), true)},
                 {TEXT("Softness"), Scalar(Param(TEXT("Softness")), .24f)}, {TEXT("Profile"), Scalar(Param(TEXT("Profile")), 0)}});
            const auto RampUV = Math(TEXT("Kajiya–Kay angular ramp"), CMOT_Float2,
                TEXT("return float2(Band.y,.5);"), {{TEXT("Band"), Band}});
            auto* Ramp = Sample(Param(TEXT("Ramp")), RampUV);
            Ramp->SamplerSource = SSM_Clamp_WorldGroupSettings;
            const auto Weight = Math(TEXT("Kajiya–Kay layer strength"), CMOT_Float1,
                TEXT("return Band.x * Gain * Mask;"),
                {{TEXT("Band"), Band}, {TEXT("Gain"), Scalar(Param(TEXT("Gain")), 0)}, {TEXT("Mask"), Out(LocalMask, 1)}});
            const auto Hue = Binary<UMaterialExpressionMultiply>(Vector(Param(TEXT("Color")), FLinearColor::White), Out(Ramp));
            Result = Binary<UMaterialExpressionAdd>(Result, Binary<UMaterialExpressionMultiply>(Hue, Weight));
        }
        return Binary<UMaterialExpressionMultiply>(Result, Mask);
    }

    FExpressionInput AddFiberScattering(const FExpressionInput& Axis, const FExpressionInput& View,
        const FExpressionInput& SurfaceColor, const FExpressionInput& Melanin, const FExpressionInput& MelaninActive, bool bFur)
    {
        using namespace NPRHairMaterial;
        auto Output = Math(bFur ? TEXT("Yan Fur R / TT / TRT / TTs / TRTs") : TEXT("Marschner-inspired R / TT / TRT"),
            CMOT_Float3,
            TEXT(R"(
                // Angular factorization in the shared tangent frame, followed by one cross-section sample.
                float3 T = float3(Axis, 0);
                float3 V = normalize(View);
                float lightSq = dot(Light, Light);
                float3 L = Light * rsqrt(max(lightSq, 1e-6));
                float sinI = clamp(dot(L, T), -1, 1);
                float sinO = clamp(dot(V, T), -1, 1);
                float3 transverseL = L - sinI * T;
                float3 transverseV = V - sinO * T;
                float azimuthSq = dot(transverseL, transverseL) * dot(transverseV, transverseV);
                float validity = smoothstep(1e-5, .002, azimuthSq) * step(1e-5, lightSq);
                float phi = acos(clamp(dot(transverseL, transverseV) * rsqrt(max(azimuthSq, 1e-6)), -1, 1));
                float thetaI = asin(sinI);
                float thetaO = asin(sinO);
                float thetaH = .5 * (thetaI + thetaO);
                float thetaD = .5 * (thetaI - thetaO);
                float cosD = max(cos(thetaD), .15);

                const float FiberPi = 3.14159265;
                const float H = .5;
                float eta = Angles.w;
                float sinD = sin(thetaD);
                float etaTransverse = sqrt(max(eta * eta - sinD * sinD, 1e-5)) / cosD;
                float gammaI = asin(H);
                float gammaT = asin(saturate(H / etaTransverse));
                float phiTT = acos(clamp(cos(2 * gammaT - 2 * gammaI + FiberPi), -1, 1));
                float phiTRT = acos(clamp(cos(4 * gammaT - 2 * gammaI), -1, 1));
                float3 azimuth = (phi - float3(0, phiTT, phiTRT)) / (Angles.y * float3(1, .6, 1.35));
                float3 longitudinal = (thetaH - Angles.z * float3(-2, 1, 4)) / (Angles.x * float3(1, .5, 2));
                // exp2(-1) = .5, so each configured width is a half-maximum angle.
                float3 profile = exp2(-azimuth * azimuth - longitudinal * longitudinal);
                float f0 = (eta - 1) / (eta + 1);
                f0 *= f0;
                float fresnel = f0 + (1 - f0) * pow(1 - cosD * sqrt(1 - H * H), 5);
                float through = (1 - fresnel) * (1 - fresnel);
                float chord = 2 * cos(gammaT) / cosD;
                float3 sigma = lerp(-.5 * log(clamp(Surface, .001, 1)), Coefficient, AbsorptionMode);
                // In melanin mode the pigment supplies extinction directly. The tinted base is not decoded again.
                sigma = lerp(sigma, Melanin, MelaninActive);
                float3 transmittance = exp(-sigma * chord);
                float3 R = Gains.x * profile.x * fresnel;
                float3 TT = Gains.y * profile.y * through * transmittance;
                float3 TRT = Gains.z * profile.z * through * fresnel * transmittance * transmittance;

            )"),
            {{TEXT("Axis"), Axis}, {TEXT("View"), View}, {TEXT("Light"), KeyLightTangent()},
             {TEXT("Surface"), SurfaceColor},
             {TEXT("Melanin"), Melanin}, {TEXT("MelaninActive"), MelaninActive},
             {TEXT("Angles"), Vector(Parameter(TEXT("FiberAngles")), FLinearColor(.174533f, .436332f, .034907f, 1.55f), true)},
             {TEXT("Coefficient"), Vector(Parameter(TEXT("FiberAbsorption")), FLinearColor(.18f, .48f, 1.05f))},
             {TEXT("AbsorptionMode"), Scalar(TEXT("FiberAbsorptionMode"), 0)},
             {TEXT("Gains"), Vector(Parameter(TEXT("FiberLobes")), FLinearColor(1.f, .75f, .65f))}});
        auto* Fiber = CastChecked<UMaterialExpressionCustom>(Output.Expression);
        if (!bFur)
        {
            Fiber->Code += TEXT("return validity * (R + TT + TRT);");
            return Output;
        }
        const auto BindMedulla = [&](const TCHAR* Field, FLinearColor Default)
        {
            auto& Input = Fiber->Inputs.AddDefaulted_GetRef();
            Input.InputName = Field;
            Input.Input = Vector(Parameter(Field), Default);
        };
        BindMedulla(TEXT("MedullaOptics"), FLinearColor(.45f, 1.f, .25f));
        BindMedulla(TEXT("MedullaAbsorption"), FLinearColor(.12f, .25f, .45f));
        BindMedulla(TEXT("MedullaLobes"), FLinearColor(.75f, .65f, 0.f));
        Fiber->Code += TEXT(R"(
            float radius = MedullaOptics.x;
            if (radius <= 0)
            {
                return validity * (R + TT + TRT);
            }

            // Uniform projected offsets hit the inner cylinder with probability radius.
            // Conditional on a hit, integrate its transverse chord and apply the longitudinal stretch.
            float inner = min(chord, .5 * FiberPi * radius / cosD);
            float outer = chord - inner;
            float3 extinction = MedullaAbsorption + MedullaOptics.y;
            float3 attenuation = exp(-extinction * inner);
            float3 cortex = exp(-sigma * outer);
            float3 ballistic = cortex * attenuation;
            float3 straightTT = lerp(transmittance, ballistic, radius);
            float3 straightTRT = lerp(transmittance * transmittance, ballistic * ballistic, radius);
            TT = Gains.y * profile.y * through * straightTT;
            TRT = Gains.z * profile.z * through * fresnel * straightTRT;

            // Redistribute the scattering share of intercepted light into two broader lobes.
            float3 albedo = MedullaOptics.y / max(extinction, 1e-6);
            float3 redistribTT = radius * cortex * albedo * (1 - attenuation);
            float3 redistribTRT = radius * cortex * cortex * albedo * (1 - attenuation * attenuation);
            float2 azDelta = phi - float2(phiTT, phiTRT);
            float2 broadAzimuth = azDelta / (Angles.y * float2(1.65, 2.25));
            float2 broadLongitudinal = (thetaH - Angles.z * float2(1, 4)) / (Angles.x * float2(1.4, 2.7));
            float2 spread = exp2(-broadAzimuth * broadAzimuth - broadLongitudinal * broadLongitudinal);
            float g = MedullaOptics.z;
            float peakDenominator = (1 - abs(g)) * (1 - abs(g));
            float2 phase = pow(peakDenominator / max(1 + g * g - 2 * g * cos(azDelta), 1e-4), 1.5);
            float3 TTs = through * MedullaLobes.x * spread.x * phase.x * redistribTT;
            float3 TRTs = through * fresnel * MedullaLobes.y * spread.y * phase.y * redistribTRT;
            return validity * (R + TT + TRT + TTs + TRTs);
        )");
        return Output;
    }

    FExpressionInput StylizedTransmission(const FExpressionInput& View)
    {
        using namespace NPRHairMaterial;
        return Math(TEXT("Analytic hair backlight and Beer–Lambert transmission"), CMOT_Float3,
            TEXT(R"(
                if (Settings.x + Settings.z <= 0) return 0;
                float lightSq = dot(Light, Light);
                if (lightSq < 1e-5) return 0;
                float3 L = Light * rsqrt(lightSq);
                float back = smoothstep(0, lerp(.05, 1, Settings.y), -L.z);
                float facing = saturate(-dot(normalize(View), L));
                float3 transmittance = exp(-Sigma * Settings.w);
                return Tint * back * (Settings.x * facing + Settings.z * facing * facing * transmittance);
            )"),
            {{TEXT("Light"), KeyLightTangent()}, {TEXT("View"), View},
             {TEXT("Settings"), Vector(Parameter(TEXT("BacklightSettings")), FLinearColor(0, .5f, 0, 1), true)},
             {TEXT("Tint"), Vector(Parameter(TEXT("BacklightTint")), FLinearColor::White)},
             {TEXT("Sigma"), Vector(Parameter(TEXT("BacklightAbsorption")), FLinearColor(.45f, 1.2f, 2.2f))}});
    }

    FExpressionInput BangsMask(const FExpressionInput& Original, UMaterialFunctionInterface& Function)
    {
        const auto Opacity = Math(TEXT("Preserve original cutouts and dither eligible bangs"), CMOT_Float1,
            TEXT("return 1 - Mask * Coverage * (1 - Opacity) * Enabled;"),
            {{TEXT("Mask"), Out(Sample(TEXT("BangsMask"), UV()), 1)}, {TEXT("Coverage"), Scalar(TEXT("BangsCoverage"), 0)},
             {TEXT("Opacity"), Scalar(TEXT("BangsOpacity"), 1)}, {TEXT("Enabled"), Scalar(TEXT("Enabled"), 0)}});
        auto* Dither = Add<UMaterialExpressionMaterialFunctionCall>();
        Dither->SetMaterialFunction(&Function);
        for (auto& Input : Dither->FunctionInputs)
        {
            if (Input.Input.InputName == TEXT("Alpha Threshold")) Input.Input.Connect(Opacity.OutputIndex, Opacity.Expression);
        }
        // Requesting exact 0 or 1 keeps the original opacity threshold stable at either endpoint.
        return Math(TEXT("Retain the source opacity mask"), CMOT_Float1,
            TEXT("return Amount >= 1 ? Source : Amount <= 0 ? -1 : lerp(-1, Source, Dither);"),
            {{TEXT("Source"), Original}, {TEXT("Amount"), Opacity}, {TEXT("Dither"), Out(Dither)}});
    }

    void BuildFaceShadow(FExpressionInput& Emission, FExpressionInput& Opacity)
    {
        using namespace NPRHairMaterial;
        const auto Enabled = Scalar(TEXT("Enabled"), 0);
        Emission = Interpolate(Emission, Binary<UMaterialExpressionMultiply>(Emission,
            Vector(Parameter(TEXT("FaceShadowColor")), FLinearColor::White)), Enabled);
        const auto Weight = Math(TEXT("Face shadow coverage in the overlay mesh UV0"), CMOT_Float1,
            TEXT("return lerp(step(.5, Mask), Mask, Softness) * Visible * Strength;"),
            {{TEXT("Mask"), Out(Sample(TEXT("FaceShadowMask"), UV()), 1)},
             {TEXT("Visible"), Scalar(TEXT("FaceShadowEnabled"), 1)}, {TEXT("Strength"), Scalar(TEXT("FaceShadowStrength"), 1)},
             {TEXT("Softness"), Scalar(TEXT("FaceShadowSoftness"), 1)}});
        Opacity = Binary<UMaterialExpressionMultiply>(Opacity, Interpolate(Value(1), Weight, Enabled));
    }

    void PreviewChannel(FExpressionInput& Base, FExpressionInput& Emission, const FExpressionInput& Axis,
        const FExpressionInput& RootBlend, bool bUnlit)
    {
        const auto Channel = Scalar(TEXT("PreviewChannel"), 0);
        Emission = Math(TEXT("Editor-only choice of direction or root-to-tip display"), CMOT_Float3,
            TEXT("return Channel > 1.5 ? Root : Channel > .5 ? float3(.5 + .5 * Axis, 0) : Shaded;"),
            {{TEXT("Channel"), Channel}, {TEXT("Root"), RootBlend}, {TEXT("Axis"), Axis}, {TEXT("Shaded"), Emission}});
        if (!bUnlit)
        {
            Base = Math(TEXT("Isolate debug colors from diffuse lighting"), CMOT_Float3,
                TEXT("return Channel > .5 ? 0 : Shaded;"), {{TEXT("Channel"), Channel}, {TEXT("Shaded"), Base}});
        }
    }

    FExpressionInput Direction(const FExpressionInput& BaseUV)
    {
        const auto FlowUV = Math(TEXT("Direction map UV channel"), CMOT_Float2,
            TEXT("return Channel < .5 ? UV0 : Channel < 1.5 ? UV1 : Channel < 2.5 ? UV2 : UV3;"),
            {{TEXT("Channel"), Scalar(TEXT("DirectionUV"), 0)}, {TEXT("UV0"), BaseUV}, {TEXT("UV1"), UV(1)},
             {TEXT("UV2"), UV(2)}, {TEXT("UV3"), UV(3)}});
        // Embed the function in the derived material so a baked graph can cook without the editor builder.
        auto* Function = NewObject<UMaterialFunction>(&Material, TEXT("MF_NPRHairDirection"), RF_Transactional);
        Function->Description = TEXT("Unit Hair direction in the mesh tangent frame");
        auto* Decode = NewObject<UMaterialExpressionCustom>(Function);
        Decode->Function = Function;
        Decode->Description = TEXT("Decode Hair flow and apply angular correction");
        Decode->OutputType = CMOT_Float2;
        Decode->Code = TEXT(R"(
            float angle = 0;
            if (Source > 1.5) {
                float2 direction = 2 * Flow.rg - 1;
                direction.y *= Mirror;
                float lenSq = dot(direction, direction);
                if (lenSq > 1e-4) {
                    if (Rotation == 0 && Strength == 1) return direction * rsqrt(lenSq);
                    angle = atan2(direction.y, direction.x);
                }
            } else if (Source > .5) angle = 1.57079633;
            angle = (angle + Rotation) * Strength;
            return float2(cos(angle), sin(angle));
        )");
        const TCHAR* Pins[] = {TEXT("Flow"), TEXT("Source"), TEXT("Mirror"), TEXT("Rotation"), TEXT("Strength")};
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Pins); ++Index)
        {
            auto* Input = NewObject<UMaterialExpressionFunctionInput>(Function);
            Input->Function = Function;
            Input->InputName = Pins[Index];
            Input->InputType = Index == 0 ? FunctionInput_Vector3 : FunctionInput_Scalar;
            Input->Id = FGuid::NewGuid();
            Input->SortPriority = Index;
            Input->MaterialExpressionEditorY = 120 * Index;
            Function->GetExpressionCollection().AddExpression(Input);
            auto& CustomInput = Decode->Inputs.AddDefaulted_GetRef();
            CustomInput.InputName = Input->InputName;
            CustomInput.Input = Out(Input);
        }
        Function->GetExpressionCollection().AddExpression(Decode);
        auto* Output = NewObject<UMaterialExpressionFunctionOutput>(Function);
        Output->Function = Function;
        Output->OutputName = TEXT("Axis");
        Output->Id = FGuid::NewGuid();
        Output->A = Out(Decode);
        Function->GetExpressionCollection().AddExpression(Output);
        auto* Call = Add<UMaterialExpressionMaterialFunctionCall>(TEXT("Hair direction shared by all models"));
        Call->SetMaterialFunction(Function);
        const FExpressionInput Values[] = {Out(Sample(TEXT("DirectionMap"), FlowUV)), Scalar(TEXT("Direction"), 0),
            Scalar(TEXT("MirrorFlow"), 1), Scalar(TEXT("DirectionRotation"), 0), Scalar(TEXT("DirectionStrength"), 1)};
        for (auto& Binding : Call->FunctionInputs)
        {
            Binding.Input = Values[Binding.ExpressionInput->SortPriority];
        }
        return Out(Call);
    }

    void BuildColor(FExpressionInput& Base, FExpressionInput& Emission, bool bUnlit, ENPRHairModel Model)
    {
        using namespace NPRHairMaterial;
        const auto BaseUV = UV();
        const auto View = ToTangent(Out(Add<UMaterialExpressionCameraVectorWS>()));
        const auto Axis = Direction(BaseUV);
        const auto RootBlend = Math(TEXT("Hair root-to-tip coordinate"), CMOT_Float1,
            TEXT("float U=lerp(UV.y,UV.x,AlongU); U=lerp(U,1-U,Reverse); return smoothstep(Start,End,U);"),
            {{TEXT("UV"), BaseUV}, {TEXT("AlongU"), Scalar(TEXT("RootAlongU"), 0)}, {TEXT("Reverse"), Scalar(TEXT("ReverseRoot"), 0)},
             {TEXT("Start"), Scalar(TEXT("GradientStart"), 0)}, {TEXT("End"), Scalar(TEXT("GradientEnd"), 1)}});
        const auto Tint = Interpolate(Vector(Parameter(TEXT("RootTint")), FLinearColor::White),
            Vector(Parameter(TEXT("TipTint")), FLinearColor::White), RootBlend);
        const auto Occlusion = Interpolate(Value(1), Out(Sample(TEXT("Occlusion"), BaseUV), 1), Scalar(TEXT("OcclusionStrength"), 0));
        const auto ColorTexture = Out(Sample(TEXT("BaseTexture"), BaseUV));
        const auto TintAndTexture = Binary<UMaterialExpressionMultiply>(
            Vector(Parameter(TEXT("Tint")), FLinearColor::White), ColorTexture);
        const FExpressionInput OriginalBase = bUnlit ? Emission : Base;
        const auto PrePigmentBase = Binary<UMaterialExpressionMultiply>(OriginalBase,
            Binary<UMaterialExpressionMultiply>(TintAndTexture, Binary<UMaterialExpressionMultiply>(Tint, Occlusion)));
        const auto Melanin = Vector(Parameter(TEXT("MelaninSigma")), FLinearColor::Black);
        const auto MelaninActive = Scalar(TEXT("MelaninActive"), 0);
        const auto ColoredBase = Math(TEXT("Pigment and strand variation in linear RGB"), CMOT_Float3,
            TEXT("return Base * lerp(1, exp(-2 * Sigma), Melanin) * (1 + (2 * Strand - 1) * Variation);"),
            {{TEXT("Base"), PrePigmentBase}, {TEXT("Sigma"), Melanin}, {TEXT("Melanin"), MelaninActive},
             {TEXT("Strand"), Out(Add<UMaterialExpressionVertexColor>(), 1)}, {TEXT("Variation"), Scalar(TEXT("ColorVariation"), 0)}});
        const auto Mask = Out(Sample(TEXT("HighlightMask"), BaseUV), 1);
        if (Model != ENPRHairModel::Texture)
        {
            const auto Enabled = Binary<UMaterialExpressionMultiply>(
                Scalar(ModelMarker(Model), 1), Scalar(TEXT("Enabled"), 0));
            const bool bFur = Model == ENPRHairModel::YanFur;
            const auto LobeColor = Model == ENPRHairModel::Marschner || bFur
                ? Binary<UMaterialExpressionMultiply>(AddFiberScattering(Axis, View, ColoredBase, Melanin, MelaninActive, bFur), Mask)
                : Binary<UMaterialExpressionAdd>(AddDirectionalHighlights(BaseUV, Axis, View, Mask), StylizedTransmission(View));
            const auto Highlights = Binary<UMaterialExpressionMultiply>(LobeColor, Enabled);
            if (bUnlit)
            {
                Emission = Binary<UMaterialExpressionAdd>(Interpolate(OriginalBase, ColoredBase, Enabled), Highlights);
            }
            else
            {
                Base = Interpolate(OriginalBase, ColoredBase, Enabled);
                Emission = Binary<UMaterialExpressionAdd>(Emission, Highlights);
            }
            PreviewChannel(Base, Emission, Axis, RootBlend, bUnlit);
            return;
        }

        const auto ViewInfluence = Scalar(TEXT("ViewInfluence"), 0);
        const auto Frame = Math(TEXT("Hair artwork view projection"), CMOT_Float3,
            TEXT("return float3(Axis * dot(V.xy, Axis) * .25 * ViewAmount, saturate(abs(V.z)));"),
            {{TEXT("Axis"), Axis}, {TEXT("V"), View}, {TEXT("ViewAmount"), ViewInfluence}});
        const auto RampUV = Math(TEXT("Hair view ramp coordinates"), CMOT_Float2,
            TEXT("return float2(Frame.z,.5);"), {{TEXT("Frame"), Frame}});
        const auto Ramp = Interpolate(Value(1), Out(Sample(TEXT("HighlightRamp"), RampUV)),
            Binary<UMaterialExpressionMultiply>(ViewInfluence, Scalar(TEXT("HasRamp"), 0)));
        auto FinalColor = ColoredBase;
        for (int32 Layer = 0; Layer < 2; ++Layer)
        {
            const auto Param = [Layer](const TCHAR* Field) { return NPRHairMaterial::LayerParameter(Layer, Field); };
            const auto LayerUV = Math(TEXT("Hair highlight UV scale, rotation and offset"), CMOT_Float2,
                TEXT("float2 P = (UV-.5)*Settings.xy; return float2(Rot.x*P.x-Rot.y*P.y,Rot.y*P.x+Rot.x*P.y)+.5+Settings.zw+Frame.xy;"),
                {{TEXT("UV"), BaseUV}, {TEXT("Settings"), Vector(Param(TEXT("UV")), FLinearColor(1,1,0,0), true)},
                 {TEXT("Rot"), Vector(Param(TEXT("Rotation")), FLinearColor(1,0,0))}, {TEXT("Frame"), Frame}});
            auto* SampleNode = Sample(Param(TEXT("Texture")), LayerUV, false);
            const auto Opacity = Binary<UMaterialExpressionMultiply>(Mask,
                Binary<UMaterialExpressionMultiply>(Out(SampleNode, 4), Scalar(Param(TEXT("Strength")), 0)));
            const auto Highlight = Binary<UMaterialExpressionMultiply>(Ramp,
                Binary<UMaterialExpressionMultiply>(Out(SampleNode), Vector(Param(TEXT("Color")), FLinearColor::White)));
            FinalColor = Math(TEXT("Hair artwork compositing"), CMOT_Float3,
                TEXT("float3 target = Mode>1.5 ? Under+(1-saturate(Under))*saturate(Art) : Mode>.5 ? Art : Under+Art; return lerp(Under,target,saturate(Alpha));"),
                {{TEXT("Under"), FinalColor}, {TEXT("Art"), Highlight}, {TEXT("Alpha"), Opacity}, {TEXT("Mode"), Scalar(Param(TEXT("Blend")), 0)}});
        }

        const auto Enabled = Binary<UMaterialExpressionMultiply>(Scalar(TEXT("TextureV1"), 1), Scalar(TEXT("Enabled"), 0));
        const auto Backlight = Binary<UMaterialExpressionMultiply>(StylizedTransmission(View), Enabled);
        if (bUnlit)
        {
            Emission = Binary<UMaterialExpressionAdd>(Interpolate(OriginalBase, FinalColor, Enabled), Backlight);
            PreviewChannel(Base, Emission, Axis, RootBlend, bUnlit);
            return;
        }
        const auto Lighting = Scalar(TEXT("LightInfluence"), 1);
        Base = Interpolate(OriginalBase, Interpolate(ColoredBase, FinalColor, Lighting), Enabled);
        const auto UnlitDelta = Math(TEXT("Hair highlight add to emissive"), CMOT_Float3,
            TEXT("return max(Final-Colored,0)*(1-Lighting)*Enabled;"),
            {{TEXT("Final"), FinalColor}, {TEXT("Colored"), ColoredBase}, {TEXT("Lighting"), Lighting}, {TEXT("Enabled"), Enabled}});
        Emission = Binary<UMaterialExpressionAdd>(Emission, Binary<UMaterialExpressionAdd>(UnlitDelta, Backlight));
        PreviewChannel(Base, Emission, Axis, RootBlend, bUnlit);
    }

private:
    UMaterial& Material;
    int32 NodeIndex = 0;
};

bool AddFaceShadow(UMaterial& Material, FString& Error)
{
    FHairGraph Graph(Material);
    auto* Data = Material.GetEditorOnlyData();
    if (Data->FrontMaterial.Expression || !Material.GetShadingModels().IsUnlit())
    {
        Error = TEXT("面部发影需要单独的传统 Unlit 半透明覆盖槽。请保留下面的 Face 材质槽。");
        return false;
    }
    if (Material.bUseMaterialAttributes && Data->MaterialAttributes.Expression)
    {
        auto* Get = Graph.Add<UMaterialExpressionGetMaterialAttributes>();
        Get->MaterialAttributes = Data->MaterialAttributes;
        auto Emission = FHairGraph::Out(Get, Get->CreateOrGetOutputAttribute(MP_EmissiveColor));
        auto Opacity = FHairGraph::Out(Get, Get->CreateOrGetOutputAttribute(MP_Opacity));
        Graph.BuildFaceShadow(Emission, Opacity);
        auto* Set = Graph.Add<UMaterialExpressionSetMaterialAttributes>();
        *Set->GetInput(0) = Data->MaterialAttributes;
        Set->ConnectInputAttribute(MP_EmissiveColor, Emission.Expression, Emission.OutputIndex);
        Set->ConnectInputAttribute(MP_Opacity, Opacity.Expression, Opacity.OutputIndex);
        Data->MaterialAttributes.Connect(0, Set);
        return true;
    }
    auto Emission = Data->EmissiveColor.Expression ? FExpressionInput(Data->EmissiveColor)
        : Graph.Color(FLinearColor(Data->EmissiveColor.Constant));
    auto Opacity = Data->Opacity.Expression ? FExpressionInput(Data->Opacity) : Graph.Value(Data->Opacity.Constant);
    Graph.BuildFaceShadow(Emission, Opacity);
    Data->EmissiveColor.UseConstant = false;
    static_cast<FExpressionInput&>(Data->EmissiveColor) = Emission;
    Data->Opacity.UseConstant = false;
    static_cast<FExpressionInput&>(Data->Opacity) = Opacity;
    return true;
}

bool AddHair(UMaterial& Material, FString& Error, ENPRHairModel Model, UMaterialFunctionInterface* Dither)
{
    FHairGraph Graph(Material);
    auto* Data = Material.GetEditorOnlyData();
    auto* Root = Data->FrontMaterial.Expression;
    bool bUnlit = Material.GetShadingModels().IsUnlit();
    FExpressionInput* Base = nullptr;
    FExpressionInput* Emission = nullptr;
    if (auto* Toon = Cast<UMaterialExpressionSubstrateToonBSDF>(Root))
    {
        Base = &Toon->BaseColor;
        Emission = &Toon->EmissiveColor;
    }
    else if (auto* Models = Cast<UMaterialExpressionSubstrateShadingModels>(Root))
    {
        Base = &Models->BaseColor;
        Emission = &Models->EmissiveColor;
        bUnlit = Models->ShadingModelOverride == MSM_Unlit;
    }
    else if (auto* Slab = Cast<UMaterialExpressionSubstrateSlabBSDF>(Root))
    {
        Base = &Slab->DiffuseAlbedo;
        Emission = &Slab->EmissiveColor;
    }
    else if (auto* Unlit = Cast<UMaterialExpressionSubstrateUnlitBSDF>(Root))
    {
        Emission = &Unlit->EmissiveColor;
        bUnlit = true;
    }
    else if (Root)
    {
        Error = TEXT("Hair 当前支持传统表面和直接连接的单层 Toon、Slab 或 Unlit。");
        return false;
    }
    if (Root)
    {
        auto OriginalBase = Base && Base->Expression ? *Base : Graph.Color(FLinearColor(.18f, .18f, .18f));
        auto OriginalEmission = Emission->Expression ? *Emission : Graph.Color(FLinearColor::Black);
        Graph.BuildColor(OriginalBase, OriginalEmission, bUnlit, Model);
        *Emission = OriginalEmission;
        if (!bUnlit) *Base = OriginalBase;
    }
    else if (Material.bUseMaterialAttributes && Data->MaterialAttributes.Expression)
    {
        auto* Get = Graph.Add<UMaterialExpressionGetMaterialAttributes>();
        Get->MaterialAttributes = Data->MaterialAttributes;
        auto BaseColor = FHairGraph::Out(Get, Get->CreateOrGetOutputAttribute(MP_BaseColor));
        auto Emissive = FHairGraph::Out(Get, Get->CreateOrGetOutputAttribute(MP_EmissiveColor));
        Graph.BuildColor(BaseColor, Emissive, bUnlit, Model);
        auto* Set = Graph.Add<UMaterialExpressionSetMaterialAttributes>();
        *Set->GetInput(0) = Data->MaterialAttributes;
        Set->ConnectInputAttribute(MP_EmissiveColor, Emissive.Expression, Emissive.OutputIndex);
        if (!bUnlit) Set->ConnectInputAttribute(MP_BaseColor, BaseColor.Expression, BaseColor.OutputIndex);
        if (Dither)
        {
            const auto Mask = Graph.BangsMask(FHairGraph::Out(Get, Get->CreateOrGetOutputAttribute(MP_OpacityMask)), *Dither);
            Set->ConnectInputAttribute(MP_OpacityMask, Mask.Expression, Mask.OutputIndex);
        }
        Data->MaterialAttributes.Connect(0, Set);
        return true;
    }
    else
    {
        auto BaseColor = Data->BaseColor.Expression ? FExpressionInput(Data->BaseColor) : Graph.Color(FLinearColor(Data->BaseColor.Constant));
        auto Emissive = Data->EmissiveColor.Expression ? FExpressionInput(Data->EmissiveColor) : Graph.Color(FLinearColor(Data->EmissiveColor.Constant));
        Graph.BuildColor(BaseColor, Emissive, bUnlit, Model);
        Data->EmissiveColor.UseConstant = false;
        static_cast<FExpressionInput&>(Data->EmissiveColor) = Emissive;
        if (!bUnlit)
        {
            Data->BaseColor.UseConstant = false;
            static_cast<FExpressionInput&>(Data->BaseColor) = BaseColor;
        }
    }
    if (Dither)
    {
        const auto OriginalMask = Data->OpacityMask.Expression ? FExpressionInput(Data->OpacityMask)
            : Graph.Value(Data->OpacityMask.Constant);
        Data->OpacityMask.UseConstant = false;
        static_cast<FExpressionInput&>(Data->OpacityMask) = Graph.BangsMask(OriginalMask, *Dither);
    }
    return true;
}
}

UMaterialInstanceConstant* NPRHairMaterialBuilder::Build(UMaterialInterface* Source, FString& Error,
    ENPRHairModel Model, bool bFaceShadowOverlay, bool bRequireBangs)
{
    Error.Reset();
    if (!IsValid(Source) || !IsValid(Source->GetMaterial()) || Source->GetMaterial()->MaterialDomain != MD_Surface ||
        !NPRHairMaterial::DefaultTexture(true) || !NPRHairMaterial::DefaultTexture(false))
    {
        Error = TEXT("Hair 需要不透明或 Masked 的表面材质以及引擎默认贴图。");
        return nullptr;
    }
    const EBlendMode Blend = Source->GetBlendMode();
    if (bFaceShadowOverlay ? Blend != BLEND_Translucent : (Blend != BLEND_Opaque && Blend != BLEND_Masked))
    {
        Error = bFaceShadowOverlay ? TEXT("面部发影需要预先制作的半透明覆盖槽。")
            : TEXT("Hair 需要不透明或 Masked 的表面材质。");
        return nullptr;
    }
    if (!bFaceShadowOverlay && !NPRHairMaterial::ModelMarker(Model))
    {
        Error = TEXT("Hair 模型无效。");
        return nullptr;
    }
    if (!bFaceShadowOverlay && (Model == ENPRHairModel::Marschner || Model == ENPRHairModel::YanFur) &&
        (Source->GetShadingModels().HasShadingModel(MSM_Hair) ||
            Cast<UMaterialExpressionSubstrateHairBSDF>(Source->GetMaterial()->GetEditorOnlyData()->FrontMaterial.Expression)))
    {
        Error = TEXT("该源图已使用 UE Hair 散射。请选择普通不透明或 Masked 发束材质，避免重复纤维散射。");
        return nullptr;
    }
    if (FNPRHairParameters::Supports(Source))
    {
        Error = TEXT("请使用 Hair 派生前的源材质，避免叠加两份 Hair 图。");
        return nullptr;
    }
    auto* Material = DuplicateObject<UMaterial>(Source->GetMaterial(), GetTransientPackage());
    Material->ClearFlags(RF_Public | RF_Standalone);
    Material->SetFlags(RF_Transient);
    if (bFaceShadowOverlay)
    {
        if (!AddFaceShadow(*Material, Error)) return nullptr;
    }
    else
    {
        if (bRequireBangs && Blend != BLEND_Masked)
        {
            Error = TEXT("启用刘海透显需要 Masked 材质。");
            return nullptr;
        }
        auto* Dither = Blend == BLEND_Masked ? LoadObject<UMaterialFunctionInterface>(nullptr,
            TEXT("/Engine/Functions/Engine_MaterialFunctions02/Utility/DitherTemporalAA.DitherTemporalAA")) : nullptr;
        if (Blend == BLEND_Masked && !Dither)
        {
            Error = TEXT("缺少引擎 DitherTemporalAA 材质函数。");
            return nullptr;
        }
        if (!AddHair(*Material, Error, Model, Dither)) return nullptr;
    }

    Material->PostEditChange();
    auto* Preview = NewObject<UMaterialInstanceConstant>(GetTransientPackage(), NAME_None, RF_Transient);
    Preview->SetParentEditorOnly(Material);
    CopyNPRSurfaceParameters(*Source, *Preview, true);
    Preview->PostEditChange();
    Preview->EnsureIsComplete();
    const auto* Resource = Preview->GetMaterialResource(GMaxRHIShaderPlatform);
    if (!Resource || !Resource->GetCompileErrors().IsEmpty())
    {
        Error = TEXT("Hair 预览材质编译失败。") + (Resource ?
            FString::Join(Resource->GetCompileErrors(), LINE_TERMINATOR) : FString(TEXT("没有材质资源")));
        return nullptr;
    }
    return Preview;
}
