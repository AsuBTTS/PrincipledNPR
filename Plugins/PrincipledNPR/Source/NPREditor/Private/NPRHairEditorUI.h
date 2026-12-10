#pragma once

#include "Widgets/SCompoundWidget.h"

class FNPRCharacterPreview;
class UMeshComponent;

class SNPRHairEditor final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SNPRHairEditor) {} SLATE_END_ARGS()

    SNPRHairEditor();
    ~SNPRHairEditor() override;
    void Construct(const FArguments&);
    void SyncSelection();
    void EditTarget(UMeshComponent* Mesh, int32 Slot);
    TSharedPtr<FNPRCharacterPreview> GetPreview() const;
    void Tick(const FGeometry& Geometry, double Time, float Delta) override;

private:
    struct FImpl;
    TUniquePtr<FImpl> Impl;
    friend class FNPRHairEditorTextureTest;
};
