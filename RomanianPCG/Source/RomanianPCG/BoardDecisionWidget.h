#pragma once
#include "Blueprint/UserWidget.h"
#include "BoardDecisionWidget.generated.h"

// One native presentation surface for the traveller choice and scrollable terminal report.
UCLASS()
class UBoardDecisionWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    void SetJourneyMode(bool bValue) { bJourney=bValue; bMinimized=bValue; }
    void SetJourneyText(const FString& Text) { JourneyText=FText::FromString(Text); }
    UFUNCTION(BlueprintPure, Category="Board UI")
    FText GetMessage() const;
    UFUNCTION(BlueprintPure, Category="Board UI")
    bool CanAccept() const;
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
private:
    bool bJourney=false;
    bool bMinimized=false;
    FText JourneyText;
};
