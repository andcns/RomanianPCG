#pragma once

#include "BoardNavigationTypes.h"
#include "Blueprint/UserWidget.h"
#include "BoardTurnResolutionWidget.generated.h"

// Andrei: presentation only. Abi/Robert's committed arrival owns every result.
UCLASS()
class UBoardTurnResolutionWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    void InitializeResult(const FBoardRunState& Before, const FBoardRunState& After, int32 FoodSpent);
    void SetProgress(float Value);
    static float Emphasis(float Progress);
    static float RowProgress(float Progress, int32 Row);
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void ReleaseSlateResources(bool bReleaseChildren) override;
private:
    FText RowText(int32 Row) const;
    float Progress=0.f;
    FBoardRunState From, To;
    int32 SpentFood=0;
    TSharedPtr<SWidget> Content;
};
