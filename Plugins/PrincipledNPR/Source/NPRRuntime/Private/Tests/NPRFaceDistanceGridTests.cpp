#include "NPRFaceDistanceAtlas.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNPRFaceDirectionTest, "NPR.Face.DistanceGrid",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNPRFaceDirectionTest::RunTest(const FString&)
{
    FNPRFaceDistanceGrid Grid;
    Grid.UVLayout = TEXT("FixtureUV");
    Grid.Poses.Add(TEXT("Jaw"));
    FString Error;
    if (!TestTrue(TEXT("Grid is valid"), Grid.Validate(Error)))
    {
        AddError(Error);
        return false;
    }

    const FVector FrontRight(1.0, 1.0, FMath::Sqrt(2.0));
    const auto Angles = FNPRFaceLightAngles::FromDirection(FrontRight);
    TestEqual(TEXT("Horizontal angle"), Angles.YawDegrees, 45.0);
    TestEqual(TEXT("Elevation angle"), Angles.PitchDegrees, 45.0);
    const auto Samples = Grid.SelectDirection(Angles, 1);
    TestEqual(TEXT("First array slice of the selected expression cell"), Samples.Slices.X, 22);
    TestEqual(TEXT("Last array slice of the selected expression cell"), Samples.Slices.W, 28);
    TestEqual(TEXT("Yaw fraction"), Samples.Blend.X, 0.5);
    TestEqual(TEXT("Pitch fraction"), Samples.Blend.Y, 0.5);

    const auto Pole = FNPRFaceLightAngles::FromDirection(FVector::UpVector);
    TestEqual(TEXT("Pole has no horizontal extent"), Pole.Horizontal, 0.0);
    TestEqual(TEXT("Pole uses endpoint"), Grid.SelectDirection(Pole, 0).Blend.Y, 1.0);
    Grid.YawDegrees[2] = Grid.YawDegrees[1];
    TestFalse(TEXT("Duplicate angle rejected"), Grid.Validate(Error));
    return true;
}

#endif
