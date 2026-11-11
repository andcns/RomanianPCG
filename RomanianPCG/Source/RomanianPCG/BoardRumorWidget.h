#pragma once

#include "Blueprint/UserWidget.h"
#include "BoardNavigationTypes.h"
#include "BoardRumorWidget.generated.h"

UCLASS(Blueprintable)
class UBoardRumorWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    void SetRumorNode(const FBoardNavigationNode& Node) { RumorNode = Node; }
    void SetRumorResult(const FBoardRumorResult& Result) { RumorResult = Result; }

    UFUNCTION(BlueprintPure, Category="Rumor")
    bool WasInformationGained() const { return RumorResult.bInformationGained; }
    UFUNCTION(BlueprintPure, Category="Rumor")
    FText GetRumorMessage() const;

protected:
    UPROPERTY(BlueprintReadOnly, Category="Rumor")
    FBoardNavigationNode RumorNode;
    UPROPERTY(BlueprintReadOnly, Category="Rumor")
    FBoardRumorResult RumorResult;

    UFUNCTION(BlueprintCallable, Category="Rumor")
    void CloseRumor();

    virtual TSharedRef<SWidget> RebuildWidget() override;
};
