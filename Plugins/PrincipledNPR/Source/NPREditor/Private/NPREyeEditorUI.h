#pragma once

#include "Widgets/SCompoundWidget.h"

class FNPRCharacterPreview;
class UMeshComponent;

class SNPREyeEditor final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SNPREyeEditor) {} SLATE_END_ARGS()
    SNPREyeEditor();
    virtual ~SNPREyeEditor() override;
    void Construct(const FArguments&);
    void SyncSelection();
    void EditTarget(UMeshComponent* Mesh, int32 Slot);
    TSharedPtr<FNPRCharacterPreview> GetPreview() const;
    virtual void Tick(const FGeometry& Geometry, double Time, float Delta) override;

private:
    struct FImpl;
    TUniquePtr<FImpl> Impl;
};
