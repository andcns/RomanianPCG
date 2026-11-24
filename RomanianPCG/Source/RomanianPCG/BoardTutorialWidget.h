#pragma once
#include "Blueprint/UserWidget.h"
#include "BoardTutorialWidget.generated.h"

UCLASS()
class UBoardTutorialWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    void Present(const FString& Heading, const FString& Body, TFunction<void()> Next, int32 Page = -1);
    int32 GetFocusPage() const { return FocusPage; }
    virtual void ReleaseSlateResources(bool bReleaseChildren) override;
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
private:
    int32 FocusPage=-1;
    FString TitleText;
    FString BodyText;
    TFunction<void()> OnContinue;
    TSharedPtr<class STextBlock> TitleLabel;
    TSharedPtr<class STextBlock> BodyLabel;
};
