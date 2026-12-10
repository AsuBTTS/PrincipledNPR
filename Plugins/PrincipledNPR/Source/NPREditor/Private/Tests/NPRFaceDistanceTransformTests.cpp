#include "NPRFaceDistanceTransform.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNPRFaceDistanceTransformTest, "NPR.Face.DistanceTransform",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNPRFaceDistanceTransformTest::RunTest(const FString&)
{
    TArray<float> Field;
    FString Error;
    const uint8 Mask[] = {0, 2, 1, 1, 2, 2, 2, 1};
    if (!TestTrue(TEXT("Rectangular mask bakes"), NPRFaceDistanceTransform::Bake(
        FIntPoint(4, 2), MakeArrayView(Mask), 0.6f, Field, Error)))
    {
        AddError(Error);
        return false;
    }

    TestEqual(TEXT("Padding inherits nearest receiver"), Field[0], 0.25f);
    TestEqual(TEXT("Lit is positive"), Field[1], 0.25f);
    TestEqual(TEXT("Shadow is negative"), Field[2], -0.25f);
    TestEqual(TEXT("V uses height"), Field[6], 0.25f);
    TestEqual(TEXT("Nearest horizontal shadow"), Field[5], 0.5f);
    TestEqual(TEXT("Distance is capped"), Field[4], 0.6f);

    const uint8 Diagonal[] = {2, 2, 1, 2, 2, 2, 2, 2};
    TestTrue(TEXT("Diagonal mask bakes"), NPRFaceDistanceTransform::Bake(
        FIntPoint(4, 2), MakeArrayView(Diagonal), 0.6f, Field, Error));
    TestEqual(TEXT("Diagonal uses separate UV steps"), Field[5], FMath::Sqrt(0.3125f));

    const uint8 Vertical[] = {2, 2, 1, 1};
    TestTrue(TEXT("Second mask bakes"), NPRFaceDistanceTransform::Bake(
        FIntPoint(2, 2), MakeArrayView(Vertical), 0.6f, Field, Error));
    TestEqual(TEXT("Vertical border distance"), Field[0], 0.5f);

    const uint8 Lit[] = {2, 0};
    TestTrue(TEXT("Uniform lit mask bakes"), NPRFaceDistanceTransform::Bake(
        FIntPoint(2, 1), MakeArrayView(Lit), 0.1f, Field, Error));
    TestEqual(TEXT("Uniform lit extends into padding"), Field[1], 0.1f);

    const uint8 Shadow[] = {1, 0};
    TestTrue(TEXT("Uniform shadow mask bakes"), NPRFaceDistanceTransform::Bake(
        FIntPoint(2, 1), MakeArrayView(Shadow), 0.1f, Field, Error));
    TestEqual(TEXT("Uniform shadow extends into padding"), Field[1], -0.1f);

    const uint8 Empty[] = {0, 0};
    TestFalse(TEXT("Empty receiver fails"), NPRFaceDistanceTransform::Bake(
        FIntPoint(2, 1), MakeArrayView(Empty), 0.1f, Field, Error));
    TestEqual(TEXT("Failed bake preserves previous output"), Field[1], -0.1f);
    constexpr int32 Edge = 41;
    TArray<uint8> Corner;
    Corner.SetNumUninitialized(Edge * Edge);
    for (int32 Y = 0; Y < Edge; ++Y)
        for (int32 X = 0; X < Edge; ++X)
            Corner[Y * Edge + X] = X >= 20 && Y >= 20 ? 1 : 2;

    TArray<float> Sharp, Rounded, Unchanged;
    const FIntPoint Square(Edge, Edge);
    TestTrue(TEXT("Sharp corner bakes"), NPRFaceDistanceTransform::Bake(Square, Corner, 0.11f, Sharp, Error));
    TestTrue(TEXT("Zero rounding bakes"), NPRFaceDistanceTransform::BakeRounded(Square, Corner, 0.11f, 0.f, Unchanged, Error));
    TestTrue(TEXT("Zero rounding preserves the exact field"), Unchanged == Sharp);
    TestTrue(TEXT("Rounded corner bakes"), NPRFaceDistanceTransform::BakeRounded(Square, Corner, 0.11f, 0.07f, Rounded, Error));
    if (Rounded.Num() == Sharp.Num() && !Rounded.IsEmpty())
    {
        TestTrue(TEXT("Convex dark corner is rounded"), Sharp[20 * Edge + 20] < 0.f && Rounded[20 * Edge + 20] > 0.f);
        TestTrue(TEXT("Broad dark region remains dark"), Rounded[35 * Edge + 35] < 0.f);
        TestTrue(TEXT("Broad lit region remains lit"), Rounded[6 * Edge + 6] > 0.f);
    }
    return true;
}

#endif
