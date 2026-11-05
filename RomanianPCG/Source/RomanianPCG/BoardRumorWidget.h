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

protected:
    UPROPERTY(BlueprintReadOnly, Category="Rumor")
    FBoardNavigationNode RumorNode;

    UFUNCTION(BlueprintCallable, Category="Rumor")
    void CloseRumor();

    virtual TSharedRef<SWidget> RebuildWidget() override;
};
