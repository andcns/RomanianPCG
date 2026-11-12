#include "BoardVisualTransition.h"
#include "BoardRunSubsystem.h"
#include "BoardNavigationController.h"
#include "BoardBiomeTravel.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PawnMovementComponent.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElementTypes.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
constexpr float StopBeforeClose = .2f; // Allow the board walk montage to blend back to idle.
constexpr float CloseDuration = .7f;
constexpr float BlackHoldDuration = 1.8f;
constexpr float OpenDuration = .8f;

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
    Iris = MakeOverlay(TAttribute<float>::CreateLambda([this]() { return OpenFraction; }),
        TAttribute<FText>::CreateLambda([this]() { return DestinationTime; }));
    return Iris.ToSharedRef();
}

TSharedRef<SWidget> UBoardIrisWidget::MakeOverlay(TAttribute<float> Open, TAttribute<FText> Message)
{
    return SNew(SOverlay).Visibility(EVisibility::HitTestInvisible).Clipping(EWidgetClipping::ClipToBoundsAlways)
        + SOverlay::Slot()
        [SNew(SBoardIris).OpenFraction(Open)]
        + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
        [SNew(STextBlock).Text(Message)
            .Font(FCoreStyle::GetDefaultFontStyle("Regular", 36))
            .ColorAndOpacity_Lambda([Open]() { return FSlateColor(FLinearColor(1, 1, 1,
                FMath::Clamp((.2f - Open.Get(1.f)) / .2f, 0.f, 1.f))); })];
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

void UBoardVisualTransition::PausePlayer()
{
    if (PausedPlayer.IsValid()) return;
    APlayerController* Player = GetWorld()->GetFirstPlayerController();
    if (!Player) return;
    PausedPlayer = Player;
    Player->SetIgnoreMoveInput(true); // Balanced with our own false call; preserve other input locks.
    if (APawn* Pawn = Player->GetPawn())
    {
        Pawn->ConsumeMovementInputVector();
        if (UPawnMovementComponent* Movement = Pawn->GetMovementComponent()) Movement->StopMovementImmediately();
    }
    if (auto* BoardPlayer = Cast<ABoardNavigationController>(Player)) BoardPlayer->SetTimeTransitionPaused(true);
}

void UBoardVisualTransition::ResumePlayer()
{
    if (APlayerController* Player = PausedPlayer.Get())
    {
        Player->SetIgnoreMoveInput(false);
        if (auto* BoardPlayer = Cast<ABoardNavigationController>(Player)) BoardPlayer->SetTimeTransitionPaused(false);
    }
    PausedPlayer.Reset();
}

void UBoardVisualTransition::Request(const FBoardTravelTurn& Conditions, bool bBoard)
{
    Pending = Conditions;
    bPendingBoard = bBoard;
    PendingKey = UBoardRunSubsystem::VisualTimeKey(*GetWorld(), bBoard, Conditions);
    if (const auto* Travel = GetWorld()->GetGameInstance()->GetSubsystem<UBoardBiomeTravel>(); Travel->IsTravelTransitionActive())
    {
        ApplyPending(); // The map-travel overlay already covers this visual update.
        return;
    }
    if (Widget) Widget->SetDestinationPhase(Conditions.Phase);
    if (!bHasApplied || (Stage == EStage::Idle && PendingKey == AppliedKey))
    {
        ApplyPending(); // Initial map setup and weather-only updates need no time transition.
        return;
    }
    if (Stage == EStage::Settling || Stage == EStage::Closing || Stage == EStage::Covered) return; // Latest snapshot wins.
    if (Stage == EStage::Holding)
    {
        ApplyPending(); // Already black; keep the minimum hold after the latest change.
        HoldUntil = FPlatformTime::Seconds() + BlackHoldDuration;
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
    PausePlayer();
    CloseAfter = LastTickTime + StopBeforeClose;
    Stage = EStage::Settling;
}

void UBoardVisualTransition::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    const double Now = FPlatformTime::Seconds();
    const float RealDelta = static_cast<float>(Now - LastTickTime);
    LastTickTime = Now;
    switch (Stage)
    {
    case EStage::Settling:
        if (Now >= CloseAfter) Stage = EStage::Closing;
        break;
    case EStage::Closing:
        OpenFraction = FMath::Max(0.f, OpenFraction - RealDelta / CloseDuration);
        if (OpenFraction == 0.f) Stage = EStage::Covered;
        break;
    case EStage::Covered:
        ApplyPending(); // A completely black frame has been presented before changing lighting.
        HoldUntil = Now + BlackHoldDuration;
        Stage = EStage::Holding;
        break;
    case EStage::Holding:
        if (Now >= HoldUntil) Stage = EStage::Opening;
        break;
    case EStage::Opening:
        OpenFraction = FMath::Min(1.f, OpenFraction + RealDelta / OpenDuration);
        if (OpenFraction == 1.f)
        {
            Stage = EStage::Idle;
            Widget->RemoveFromParent();
            Widget = nullptr;
            ResumePlayer();
        }
        break;
    default: break;
    }
    if (Widget) Widget->SetOpenFraction(OpenFraction);
}

void UBoardVisualTransition::Deinitialize()
{
    CancelForTravel();
    Super::Deinitialize();
}

void UBoardVisualTransition::CancelForTravel()
{
    ResumePlayer();
    if (Widget) Widget->RemoveFromParent();
    Widget = nullptr;
    Stage = EStage::Idle;
}
