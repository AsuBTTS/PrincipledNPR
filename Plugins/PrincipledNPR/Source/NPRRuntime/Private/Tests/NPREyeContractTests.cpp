#include "NPREyeParameters.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Texture2D.h"
#include "Misc/AutomationTest.h"
#include "NPRStyleProfile.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNPREyeContractTest, "NPR.Eye.Contract",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNPREyeContractTest::RunTest(const FString& Parameters)
{
    FString Error;
    FNPREyeParameters Eye;
    TestFalse(TEXT("Old style defaults to the source material"), Eye.IsActive());
    Eye.bEnabled = true;
    Eye.DepthMode = ENPREyeDepthMode::Parallax;
    TestTrue(TEXT("Default analytic parallax ranges are valid"), Eye.Validate(Error));

    Eye.IrisDepth = -1.f;
    TestFalse(TEXT("Reject negative depth"), Eye.Validate(Error));
    Eye.IrisDepth = 0.f;
    Eye.CorneaIOR = 1.f;
    TestTrue(TEXT("Zero depth and IOR one are valid controls"), Eye.Validate(Error));
    Eye.CorneaIOR = 1.6f;
    TestTrue(TEXT("Upper authored IOR endpoint is valid"), Eye.Validate(Error));
    Eye.CorneaIOR = 1.61f;
    TestFalse(TEXT("IOR above supported optical domain is rejected"), Eye.Validate(Error));
    Eye.CorneaIOR = 1.376f;

    Eye.DepthMode = ENPREyeDepthMode::ParallaxOcclusion;
    TestFalse(TEXT("POM must explicitly receive a height map"), Eye.Validate(Error));
    Eye.DepthMap = NewObject<UTexture2D>();
    Eye.DepthMap->SRGB = false;
    Eye.POMMinSteps = 25;
    Eye.POMMaxSteps = 8;
    TestFalse(TEXT("POM min/max ordering is checked"), Eye.Validate(Error));
    Eye.POMMaxSteps = 48;
    TestTrue(TEXT("Valid linear height map and step limits pass"), Eye.Validate(Error));
    Eye.DepthMap->SRGB = true;
    TestFalse(TEXT("Height map must be linear"), Eye.Validate(Error));

    FNPREyeFrame Frame;
    TestTrue(TEXT("Component-space frame is valid without a bone"), Frame.Validate(nullptr, Error));
    Frame.Up = Frame.Forward;
    TestFalse(TEXT("Parallel frame axes are rejected"), Frame.Validate(nullptr, Error));
    Frame.Up = FVector::UpVector;
    Frame.RegionExtent = FVector2D(0.6, 0.5);
    TestFalse(TEXT("A region crossing atlas bounds is rejected"), Frame.Validate(nullptr, Error));
    Frame.RegionExtent = FVector2D(0.5, 0.5);
    Frame.Bone = TEXT("MissingEyeBone");
    TestFalse(TEXT("Missing bone is rejected"), Frame.Validate(nullptr, Error));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNPREyeSparseProfileTest, "NPR.Eye.ProfileOverrides",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNPREyeSparseProfileTest::RunTest(const FString& Parameters)
{
    UNPRStyleProfile* Profile = NewObject<UNPRStyleProfile>();
    Profile->Eye.bEnabled = true;
    Profile->Eye.DepthMode = ENPREyeDepthMode::Parallax;
    Profile->Eye.IrisDepth = 0.42f;
    Profile->Eye.IrisTint = FLinearColor::White;

    const FName Depth = GET_MEMBER_NAME_CHECKED(FNPREyeParameters, IrisDepth);
    const FName Tint = GET_MEMBER_NAME_CHECKED(FNPREyeParameters, IrisTint);
    FNPREyeOverride Local;
    Local.Fields = {Depth, Tint};
    Local.Values.IrisDepth = 0.f;
    Local.Values.IrisTint = FLinearColor::Black;
    FNPREyeParameters Result;
    FString Error;
    TestTrue(TEXT("Valid Eye override resolves"), Profile->ResolveEyeParameters(Local, Result, Error));
    TestEqual(TEXT("Explicit zero overrides a nonzero profile"), Result.IrisDepth, 0.f);
    TestEqual(TEXT("Explicit black overrides white"), Result.IrisTint, FLinearColor::Black);
    TestEqual(TEXT("The depth mode still inherits"), Result.DepthMode, ENPREyeDepthMode::Parallax);

    Local.Fields.Remove(Depth);
    TestTrue(TEXT("Removing depth override restores inheritance"), Profile->ResolveEyeParameters(Local, Result, Error));
    TestEqual(TEXT("Depth restored from profile"), Result.IrisDepth, 0.42f);
    Local.Fields.Add(TEXT("NonexistentField"));
    TestFalse(TEXT("Unknown override field is diagnosed"), Profile->ResolveEyeParameters(Local, Result, Error));
    TestEqual(TEXT("Failed resolution leaves the previous output intact"), Result.IrisDepth, 0.42f);
    return true;
}

#endif
