#include "NPRStyleProfile.h"

bool UNPRStyleProfile::ResolveMatCapParameters(ENPRMaterialKind Kind, FNPRMatCapParameters& OutParameters, FString& OutError) const
{
    if (SchemaVersion != 1)
    {
        OutError = TEXT("不支持此 MatCap 风格版本。");
        return false;
    }

    FNPRMatCapParameters Resolved = MatCap;
    const FName Id(NPRMatCapContract::WeightId);
    const auto* KindPatch = MaterialOverrides.Find(Kind);
    const FNPRFloatOverride* Weight = KindPatch ? KindPatch->Values.Find(Id) : nullptr;
    if (!Weight || !Weight->bIsSet) Weight = Defaults.Values.Find(Id);
    if (Weight && Weight->bIsSet)
    {
        if (!FMath::IsFinite(Weight->Value) || Weight->Value < 0 || Weight->Value > 1)
        {
            OutError = TEXT("风格中的 MatCap 混合权重必须为 0–1 的有限值。");
            return false;
        }
        Resolved.Weight = static_cast<float>(Weight->Value);
    }
    if (!Resolved.Validate(OutError)) return false;
    OutParameters = MoveTemp(Resolved);
    return true;
}

bool UNPRStyleProfile::ResolveToonParameters(ENPRMaterialKind Kind,FNPRToonParameters& OutParameters,FString& OutError) const
{
    OutError.Reset();
    if(SchemaVersion!=1||ResponseModelVersion!=1)
    {OutError=TEXT("Unsupported Toon semantic schema/response version; no values resolved.");return false;}
    FNPRToonParameters Resolved;
    const FNPRParameterPatch* KindPatch=MaterialOverrides.Find(Kind);
    const auto Read=[&](const FName Id,double& Value)
    {
        const FNPRFloatOverride* Entry=KindPatch?KindPatch->Values.Find(Id):nullptr;
        if(!Entry||!Entry->bIsSet) Entry=Defaults.Values.Find(Id);
        if(Entry&&Entry->bIsSet) Value=Entry->Value;
    };
    Read(NPRToonContract::CenterId,Resolved.TerminatorDotCenter);
    Read(NPRToonContract::HalfWidthId,Resolved.TerminatorDotHalfWidth);
    Read(NPRToonContract::SpecAngleId,Resolved.SpecHalfAngleRad);
    Read(NPRToonContract::SpecSoftnessId,Resolved.SpecEdgeSoftness);
    Read(NPRToonContract::SpecPeakId,Resolved.SpecPeakScale);
    if(!Resolved.Validate(OutError)) return false;
    OutParameters=Resolved;
    return true;
}

bool UNPRStyleProfile::ResolveRimParameters(ENPRMaterialKind Kind, FNPRRimParameters& OutParameters, FString& OutError) const
{
    OutError.Reset();
    FNPRRimParameters Resolved;
    const FNPRParameterPatch* KindPatch = MaterialOverrides.Find(Kind);

    auto ReadScalar = [&](const FName Id, double& OutValue)
    {
        const FNPRFloatOverride* Entry = KindPatch ? KindPatch->Values.Find(Id) : nullptr;
        if (!Entry || !Entry->bIsSet)
        {
            Entry = Defaults.Values.Find(Id);
        }
        if (Entry && Entry->bIsSet)
        {
            OutValue = Entry->Value;
        }
    };

    ReadScalar(NPRRimContract::WidthId, Resolved.RimGrazingAngleRad);
    ReadScalar(NPRRimContract::SoftnessId, Resolved.RimEdgeHalfWidthRad);
    double Intensity = Resolved.RimPeakScale;
    ReadScalar(NPRRimContract::IntensityId, Intensity);
    Resolved.RimPeakScale = static_cast<float>(Intensity);

    const FName ColorId(NPRRimContract::ColorId);
    const FNPRColorOverride* Color = KindPatch ? KindPatch->Colors.Find(ColorId) : nullptr;
    if (!Color || !Color->bIsSet)
    {
        Color = Defaults.Colors.Find(ColorId);
    }
    if (Color && Color->bIsSet)
    {
        Resolved.RimColor = FLinearColor(Color->Value.R, Color->Value.G, Color->Value.B, 1.f);
    }

    if (!Resolved.Validate(OutError))
    {
        OutError = FString::Printf(TEXT("Style Profile '%s' has invalid Rim values: %s"), *GetName(), *OutError);
        return false;
    }
    OutParameters = Resolved;
    return true;
}

bool UNPRStyleProfile::ResolveEyeParameters(const FNPREyeOverride& Local, FNPREyeParameters& OutParameters,
    FString& OutError) const
{
    if (SchemaVersion != 1)
    {
        OutError = TEXT("不支持此 Eye 风格版本。");
        return false;
    }
    return Local.Resolve(Eye, OutParameters, OutError);
}

bool UNPRStyleProfile::ResolveFaceParameters(const FNPRFaceOverride& Local, FNPRFaceParameters& OutParameters,
    FString& OutError) const
{
    if (SchemaVersion != 1)
    {
        OutError = TEXT("不支持此 Face 风格版本。");
        return false;
    }
    return Local.Resolve(Face, OutParameters, OutError);
}
