#include "BoardVisualTransition.h"
#include "BoardRunSubsystem.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElementTypes.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
class SBoardIris : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SBoardIris) {} SLATE_ATTRIBUTE(float, OpenFraction) SLATE_END_ARGS()
    void Construct(const FArguments& Args) { OpenFraction = Args._OpenFraction; }
    virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1, 1); }
    virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
        FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle&, bool) const override
    {
        const float Open = OpenFraction.Get(1.f);
        if (Open >= 1.f) return Layer;
        const auto* Brush = FCoreStyle::Get().GetBrush("WhiteBrush");
        if (Open <= 0.f)
        {
            FSlateDrawElement::MakeBox(Elements, Layer, Geometry.ToPaintGeometry(), Brush,
                ESlateDrawEffect::None, FLinearColor::Black);
            return Layer;
        }
        const FVector2f Center(Geometry.GetLocalSize() * .5);
        const float Diagonal = Center.Size();
        const float Feather = 16.f;
        const float Radius = Open * (Diagonal + Feather);
        TArray<FSlateVertex> Vertices;
        TArray<SlateIndex> Indices;
        constexpr int32 Segments = 128;
        for (int32 I = 0; I <= Segments; ++I)
        {
            const float Angle = I * 2.f * PI / Segments;
            const FVector2f Direction(FMath::Cos(Angle), FMath::Sin(Angle));
            for (int32 Ring = 0; Ring < 3; ++Ring)
            {
                const float R = Ring == 0 ? FMath::Max(0.f, Radius - Feather) : Ring == 1 ? Radius : Diagonal * 2.f;
                Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Geometry.GetAccumulatedRenderTransform(),
                    Center + Direction * R, FVector2f(.5f, .5f), FColor(0, 0, 0, Ring == 0 ? 0 : 255)));
            }
            if (I == Segments) continue;
            for (int32 Ring = 0; Ring < 2; ++Ring)
            {
                const SlateIndex A = I * 3 + Ring, B = A + 3;
                Indices.Append({A, B, static_cast<SlateIndex>(A+1), B, static_cast<SlateIndex>(B+1), static_cast<SlateIndex>(A+1)});
            }
        }
        FSlateDrawElement::MakeCustomVerts(Elements, Layer,
            FSlateApplication::Get().GetRenderer()->GetResourceHandle(*Brush), Vertices, Indices, nullptr, 0, 0);
        return Layer;
    }
private:
    TAttribute<float> OpenFraction;
};
}

TSharedRef<SWidget> UBoardIrisWidget::RebuildWidget()
{
    return SNew(SOverlay)
        + SOverlay::Slot()
        [SAssignNew(Iris, SBoardIris).OpenFraction_Lambda([this]() { return OpenFraction; })]
        + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
        [SNew(STextBlock).Text_Lambda([this]() { return DestinationTime; })
            .Font(FCoreStyle::GetDefaultFontStyle("Regular", 36))
            .ColorAndOpacity_Lambda([this]() { return FSlateColor(FLinearColor(1, 1, 1,
                FMath::Clamp((.2f - OpenFraction) / .2f, 0.f, 1.f))); })];
}
void UBoardIrisWidget::SetDestinationPhase(EBoardTimePhase Phase)
{
    switch (Phase)
    {
    case EBoardTimePhase::Morning: DestinationTime = NSLOCTEXT("TimeTransition", "Morning", "Morning"); break;
    case EBoardTimePhase::Noon: DestinationTime = NSLOCTEXT("TimeTransition", "Noon", "Noon"); break;
    case EBoardTimePhase::Afternoon: DestinationTime = NSLOCTEXT("TimeTransition", "Afternoon", "Afternoon"); break;
    case EBoardTimePhase::Evening: DestinationTime = NSLOCTEXT("TimeTransition", "Evening", "Evening"); break;
    }
}
void UBoardIrisWidget::SetOpenFraction(float Value)
{
    OpenFraction = Value;
    if (Iris) Iris->Invalidate(EInvalidateWidgetReason::Paint);
}
void UBoardIrisWidget::ReleaseSlateResources(bool bReleaseChildren)
{
    Super::ReleaseSlateResources(bReleaseChildren);
    Iris.Reset();
}

void UBoardVisualTransition::ApplyPending()
{
    UBoardRunSubsystem::ApplyVisualSnapshot(*GetWorld(), bPendingBoard, Pending);
    AppliedKey = PendingKey;
    bHasApplied = true;
}

void UBoardVisualTransition::Request(const FBoardTravelTurn& Conditions, bool bBoard)
{
    Pending = Conditions;
    bPendingBoard = bBoard;
    PendingKey = UBoardRunSubsystem::VisualTimeKey(*GetWorld(), bBoard, Conditions);
    if (Widget) Widget->SetDestinationPhase(Conditions.Phase);
    if (!bHasApplied || (Stage == EStage::Idle && PendingKey == AppliedKey))
    {
        ApplyPending(); // Initial map setup and weather-only updates need no time transition.
        return;
    }
    if (Stage == EStage::Closing || Stage == EStage::Covered) return; // Latest snapshot wins.
    if (Stage == EStage::Holding)
    {
        ApplyPending(); // Already black; keep the minimum hold after the latest change.
        HoldUntil = FPlatformTime::Seconds() + .6;
        return;
    }
    if (Stage == EStage::Opening && PendingKey == AppliedKey)
    {
        ApplyPending();
        return;
    }
    APlayerController* Player = GetWorld()->GetFirstPlayerController();
    if (!Player || !Player->IsLocalController() || !GetWorld()->GetGameViewport())
    {
        ApplyPending();
        return;
    }
    if (!Widget)
    {
        Widget = CreateWidget<UBoardIrisWidget>(Player);
        if (!Widget) { ApplyPending(); return; }
        Widget->SetVisibility(ESlateVisibility::HitTestInvisible);
        Widget->SetClipping(EWidgetClipping::ClipToBoundsAlways);
        Widget->SetDestinationPhase(Conditions.Phase);
        Widget->AddToViewport(10000);
    }
    LastTickTime = FPlatformTime::Seconds();
    Stage = EStage::Closing;
}

void UBoardVisualTransition::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    const double Now = FPlatformTime::Seconds();
    const float RealDelta = static_cast<float>(Now - LastTickTime);
    LastTickTime = Now;
    switch (Stage)
    {
    case EStage::Closing:
        OpenFraction = FMath::Max(0.f, OpenFraction - RealDelta / .4f);
        if (OpenFraction == 0.f) Stage = EStage::Covered;
        break;
    case EStage::Covered:
        ApplyPending(); // A completely black frame has been presented before changing lighting.
        HoldUntil = Now + .6;
        Stage = EStage::Holding;
        break;
    case EStage::Holding:
        if (Now >= HoldUntil) Stage = EStage::Opening;
        break;
    case EStage::Opening:
        OpenFraction = FMath::Min(1.f, OpenFraction + RealDelta / .5f);
        if (OpenFraction == 1.f)
        {
            Stage = EStage::Idle;
            Widget->RemoveFromParent();
            Widget = nullptr;
        }
        break;
    default: break;
    }
    if (Widget) Widget->SetOpenFraction(OpenFraction);
}

void UBoardVisualTransition::Deinitialize()
{
    if (Widget) Widget->RemoveFromParent();
    Widget = nullptr;
    Stage = EStage::Idle;
    Super::Deinitialize();
}
