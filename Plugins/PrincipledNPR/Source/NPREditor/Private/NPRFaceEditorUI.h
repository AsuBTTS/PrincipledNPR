#pragma once

#include "Widgets/SCompoundWidget.h"

class FNPRCharacterPreview;
class UMeshComponent;

class SNPRFaceEditor final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SNPRFaceEditor) {} SLATE_END_ARGS()
    SNPRFaceEditor();
    virtual ~SNPRFaceEditor() override;
    void Construct(const FArguments&);
    void SyncSelection();
    void EditTarget(UMeshComponent* Mesh, int32 Slot);
    TSharedPtr<FNPRCharacterPreview> GetPreview() const;

private:
#if WITH_DEV_AUTOMATION_TESTS
    friend class FNPRFaceDualPoseWorkspaceTest;
#endif
    struct FImpl;
    TUniquePtr<FImpl> Impl;
};
