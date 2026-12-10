#include "NPRStyleProfile.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNPRFaceStyleTest, "NPR.Face.StyleParameters",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNPRFaceStyleTest::RunTest(const FString&)
{
    auto* Style = NewObject<UNPRStyleProfile>();
    FNPRFaceParameters Resolved;
    FNPRFaceOverride Local;
    FString Error;

    TestTrue(TEXT("Legacy profile resolves"), Style->ResolveFaceParameters(Local, Resolved, Error));
    TestFalse(TEXT("Texture defaults off"), Resolved.bEnableTexture);
    TestFalse(TEXT("Normal defaults off"), Resolved.bEnableNormal);
    TestFalse(TEXT("Single defaults off"), Resolved.bEnableSingle);
    TestFalse(TEXT("Multi defaults off"), Resolved.bEnableMulti);
    TestFalse(TEXT("Skin defaults off"), Resolved.bEnableSkin);

    Style->Face.ApplyPreset(ENPRFacePreset::Hybrid);
    TestTrue(TEXT("Hybrid has both fields"), Style->Face.bEnableSingle && Style->Face.bEnableMulti);
    TestEqual(TEXT("Hybrid can blend fields"), Style->Face.MultiWeight, 0.55f);
    Local.Fields.Add(GET_MEMBER_NAME_CHECKED(FNPRFaceParameters, MultiWeight));
    Local.Values.MultiWeight = 0.f;
    TestTrue(TEXT("Explicit zero resolves"), Style->ResolveFaceParameters(Local, Resolved, Error));
    TestEqual(TEXT("Zero overrides positive inherited weight"), Resolved.MultiWeight, 0.f);

    Local.Fields.Reset();
    TestTrue(TEXT("Reset resolves"), Style->ResolveFaceParameters(Local, Resolved, Error));
    TestEqual(TEXT("Reset inherits original weight"), Resolved.MultiWeight, 0.55f);
    Local.Fields.Add(TEXT("ShaderPinDoesNotExist"));
    TestFalse(TEXT("Reject unknown fields"), Style->ResolveFaceParameters(Local, Resolved, Error));

    Style->Face.Roughness = 0.04f;
    TestTrue(TEXT("Lower roughness endpoint is legal"), Style->Face.Validate(Error));
    Style->Face.Roughness = 0.02f;
    TestFalse(TEXT("Reject roughness below endpoint"), Style->Face.Validate(Error));
    return true;
}

#endif
