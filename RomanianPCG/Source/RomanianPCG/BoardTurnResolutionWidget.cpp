#include "BoardTurnResolutionWidget.h"
#include "BoardParchmentStyle.h"
#include "BoardRunRules.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBackgroundBlur.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"

void UBoardTurnResolutionWidget::InitializeResult(const FBoardRunState& Before,const FBoardRunState& After,int32 FoodSpent)
{ From=Before; To=After; SpentFood=FoodSpent; }

float UBoardTurnResolutionWidget::Emphasis(float P)
{ return FMath::SmoothStep(0.f,.12f,P)*(1.f-FMath::SmoothStep(.86f,1.f,P)); }
float UBoardTurnResolutionWidget::RowProgress(float P,int32 Row)
{
    const float Starts[]={.12f,.40f,.66f},Ends[]={.36f,.64f,.84f};
    return FMath::SmoothStep(Starts[FMath::Clamp(Row,0,2)],Ends[FMath::Clamp(Row,0,2)],P);
}
void UBoardTurnResolutionWidget::SetProgress(float Value)
{
    Progress=FMath::Clamp(Value,0.f,1.f);
    if (Content) Content->Invalidate(EInvalidateWidgetReason::Layout);
}
FText UBoardTurnResolutionWidget::RowText(int32 Row) const
{
    const float A=RowProgress(Progress,Row);
    const int32 HoursPerUnit=24/FBoardRunRules::TimeUnitsPerDay;
    if (Row==0)
    {
        const int32 Before=FMath::Max(0,From.CurrentDeadline-From.ElapsedTimeUnits)*HoursPerUnit;
        const int32 After=FMath::Max(0,To.CurrentDeadline-To.ElapsedTimeUnits)*HoursPerUnit;
        if (A==0.f) return FText::FromString(FString::Printf(TEXT("Time   %d hours left"),Before));
        if(To.CurrentDeadline>From.CurrentDeadline)
            return FText::FromString(FString::Printf(TEXT("Time   %d - %d + %d %s %d hours left"),Before,
                (To.ElapsedTimeUnits-From.ElapsedTimeUnits)*HoursPerUnit,(To.CurrentDeadline-From.CurrentDeadline)*HoursPerUnit,
                A<1.f ? TEXT("->") : TEXT("="),FMath::RoundToInt(FMath::Lerp(float(Before),float(After),A))));
        return FText::FromString(FString::Printf(TEXT("Time   %d - %d %s %d hours left"),Before,Before-After,A<1.f ? TEXT("->") : TEXT("="),FMath::RoundToInt(FMath::Lerp(float(Before),float(After),A))));
    }
    if (Row==1)
    {
        if (A==0.f) return FText::FromString(FString::Printf(TEXT("Food   %d"),From.Resources.Food));
        const int32 Reward=To.Resources.Food-(From.Resources.Food-SpentFood);
        const int32 Display=FMath::RoundToInt(FMath::Lerp(float(From.Resources.Food),float(To.Resources.Food),A));
        return FText::FromString(Reward!=0
            ? FString::Printf(TEXT("Food   %d - %d %s %d %s %d"),From.Resources.Food,SpentFood,Reward>0 ? TEXT("+") : TEXT("-"),FMath::Abs(Reward),A<1.f ? TEXT("->") : TEXT("="),Display)
            : FString::Printf(TEXT("Food   %d - %d %s %d"),From.Resources.Food,SpentFood,A<1.f ? TEXT("->") : TEXT("="),Display));
    }
    if (A==0.f) return FText::FromString(FString::Printf(TEXT("Bani   %d"),From.Resources.Bani));
    const int32 Delta=To.Resources.Bani-From.Resources.Bani;
    return FText::FromString(FString::Printf(TEXT("Bani   %d %s %d %s %d"),From.Resources.Bani,Delta<0 ? TEXT("-") : TEXT("+"),FMath::Abs(Delta),A<1.f ? TEXT("->") : TEXT("="),
        FMath::RoundToInt(FMath::Lerp(float(From.Resources.Bani),float(To.Resources.Bani),A))));
}
TSharedRef<SWidget> UBoardTurnResolutionWidget::RebuildWidget()
{
    auto Rows=SNew(SVerticalBox);
    for (int32 Row=0;Row<3;++Row)
        Rows->AddSlot().AutoHeight().Padding(0,5)
        [SNew(STextBlock).Text_Lambda([this,Row](){return RowText(Row);})
            .Justification(ETextJustify::Center).AutoWrapText(true)
            .Font_Lambda([this](){return BoardParchmentStyle::Font(FMath::RoundToInt(25.f+3.f*Emphasis(Progress)));})
            .ColorAndOpacity_Lambda([this,Row](){const float A=RowProgress(Progress,Row);return FSlateColor(A>0.f && A<1.f ? FLinearColor(.48f,.23f,.06f) : BoardParchmentStyle::Ink());})];
    Rows->AddSlot().AutoHeight().Padding(0,9,0,0)
        [SNew(STextBlock).Text(NSLOCTEXT("TurnResolution","Skip","Space or click to fast-forward"))
            .Justification(ETextJustify::Center)
            .Font(BoardParchmentStyle::Font(16)).ColorAndOpacity(BoardParchmentStyle::MutedInk())];
    Content=SNew(SOverlay).Visibility(EVisibility::HitTestInvisible)
        +SOverlay::Slot()[SNew(SBackgroundBlur).BlurStrength_Lambda([this](){return 2.f*Emphasis(Progress);})]
        +SOverlay::Slot()[SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
            .BorderBackgroundColor_Lambda([this](){return FLinearColor(0,0,0,.07f*Emphasis(Progress));})]
        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(24,96,24,0)
        [SNew(SBox).WidthOverride(840.f)
            [SNew(SBoardPixelPanel).BorderImage(&BoardParchmentStyle::PixelPanelFill())
                .BorderBackgroundColor(FLinearColor::White)
                .Padding_Lambda([this](){return FMargin(38,26+8*Emphasis(Progress));})
                [Rows]]];
    return Content.ToSharedRef();
}
void UBoardTurnResolutionWidget::ReleaseSlateResources(bool bReleaseChildren)
{ Super::ReleaseSlateResources(bReleaseChildren); Content.Reset(); }
