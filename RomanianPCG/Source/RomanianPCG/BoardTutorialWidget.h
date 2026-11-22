#pragma once
#include "Blueprint/UserWidget.h"
#include "BoardTutorialWidget.generated.h"

UCLASS()
class UBoardTutorialWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    void Present(const FString& Heading, const FString& Body, TFunction<void()> Next);
    virtual void ReleaseSlateResources(bool bReleaseChildren) override;
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
private:
    FString TitleText;
    FString BodyText;
    TFunction<void()> OnContinue;
    TSharedPtr<class STextBlock> TitleLabel;
    TSharedPtr<class STextBlock> BodyLabel;
};
