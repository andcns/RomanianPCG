#include "BoardVisualTransition.h"
#include "BoardRunSubsystem.h"
#include "BoardNavigationController.h"
#include "BoardNavigationSettings.h"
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
#include "Components/LightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/PostProcessVolume.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"

namespace
{
constexpr float StopBeforeBlend = .18f;
constexpr float LightingBlendDuration = 2.f;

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
    if (bCaptionOnly)
    {
        return SAssignNew(Iris, SOverlay).Visibility(EVisibility::HitTestInvisible)
            + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
            [SNew(STextBlock).Text_Lambda([this]() { return DestinationTime; })
                .Font(FCoreStyle::GetDefaultFontStyle("Regular", 36))
                .ShadowOffset(FVector2D(2,2))
                .ShadowColorAndOpacity_Lambda([this]() { return FLinearColor(0,0,0,.8f*CaptionOpacity); })
                .ColorAndOpacity_Lambda([this]() { return FSlateColor(FLinearColor(1,1,1,CaptionOpacity)); })];
    }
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
void UBoardIrisWidget::SetDestinationDay(int32 Day)
{
    DestinationTime=FText::Format(NSLOCTEXT("TimeTransition","DayPhase","Day {0} - {1}"),FText::AsNumber(Day),DestinationTime);
}
void UBoardIrisWidget::SetCaptionOpacity(float Value)
{
    CaptionOpacity = Value;
    if (Iris) Iris->Invalidate(EInvalidateWidgetReason::Paint);
}
void UBoardIrisWidget::ReleaseSlateResources(bool bReleaseChildren)
{
    Super::ReleaseSlateResources(bReleaseChildren);
    Iris.Reset();
}

namespace
{
AActor* ReferencedActor(AActor& Owner, FName Name)
{
    const auto* Property = FindFProperty<FObjectPropertyBase>(Owner.GetClass(), Name);
    return Property ? Cast<AActor>(Property->GetObjectPropertyValue_InContainer(&Owner)) : nullptr;
}

struct FLightingFrame
{
    TWeakObjectPtr<ULightComponent> Sun;
    TWeakObjectPtr<USkyLightComponent> Sky;
    TWeakObjectPtr<UExponentialHeightFogComponent> Fog;
    TWeakObjectPtr<APostProcessVolume> Post;
    TWeakObjectPtr<UStaticMeshComponent> SkyMesh;
    TWeakObjectPtr<UMaterialInterface> SkyMaterial;
    TStrongObjectPtr<UMaterialInstanceDynamic> SkyParameters;
    float SunIntensity=0, SkyIntensity=0, FogDensity=0;
    FLinearColor SunColor=FLinearColor::White, SkyColor=FLinearColor::White, FogColor=FLinearColor::Black;
    FQuat SunRotation=FQuat::Identity;
    FPostProcessSettings PostSettings;

    static FLightingFrame Capture(AActor& Owner)
    {
        FLightingFrame Frame;
        if (auto* Actor=ReferencedActor(Owner,TEXT("SunLightRef")))
            if (auto* C=Actor->FindComponentByClass<ULightComponent>())
            { Frame.Sun=C; Frame.SunIntensity=C->Intensity; Frame.SunColor=C->GetLightColor(); Frame.SunRotation=C->GetComponentQuat(); }
        if (auto* Actor=ReferencedActor(Owner,TEXT("SkyLightRef")))
            if (auto* C=Actor->FindComponentByClass<USkyLightComponent>())
            { Frame.Sky=C; Frame.SkyIntensity=C->Intensity; Frame.SkyColor=C->GetLightColor(); }
        if (auto* Actor=ReferencedActor(Owner,TEXT("FogRef")))
            if (auto* C=Actor->FindComponentByClass<UExponentialHeightFogComponent>())
            { Frame.Fog=C; Frame.FogDensity=C->FogDensity; Frame.FogColor=C->FogInscatteringLuminance; }
        if (auto* Actor=Cast<APostProcessVolume>(ReferencedActor(Owner,TEXT("PostProcessRef"))))
        { Frame.Post=Actor; Frame.PostSettings=Actor->Settings; }
        if (auto* Actor=ReferencedActor(Owner,TEXT("SkySphereRef")))
            if (auto* C=Actor->FindComponentByClass<UStaticMeshComponent>())
            {
                Frame.SkyMesh=C; Frame.SkyMaterial=C->GetMaterial(0);
                if (auto* Material=Frame.SkyMaterial.Get())
                {
                    // A MID cannot parent another MID. Use its authored parent,
                    // then copy the displayed uniforms into an independent snapshot.
                    auto* Parent=Material;
                    while (auto* Dynamic=Cast<UMaterialInstanceDynamic>(Parent)) Parent=Dynamic->Parent;
                    Frame.SkyParameters.Reset(UMaterialInstanceDynamic::Create(Parent,GetTransientPackage()));
                    Frame.SkyParameters->CopyMaterialUniformParameters(Material);
                }
            }
        return Frame;
    }
};
}

// Endpoints come from the existing Blueprint visual API, including its weather
// multipliers. Only the displayed properties are interpolated; authored data is untouched.
struct FBoardLightingBlend
{
    struct FEntry
    {
        TWeakObjectPtr<AActor> Owner;
        FLightingFrame From, To;
        TStrongObjectPtr<UMaterialInstanceDynamic> WorkingSky;
    };
    TArray<FEntry> Entries;

    void CaptureStart(UWorld& World)
    {
        for (TActorIterator<AActor> It(&World); It; ++It)
        {
            if (!It->FindFunction(TEXT("ApplyEnvironmentVisuals"))) continue;
            auto& Entry=Entries.AddDefaulted_GetRef(); Entry.Owner=*It;
            Entry.From=FLightingFrame::Capture(**It);
        }
    }
    void CaptureTarget()
    {
        for (auto& Entry:Entries)
        {
            if (!Entry.Owner.IsValid()) continue;
            Entry.To=FLightingFrame::Capture(*Entry.Owner);
            auto* A=Entry.From.SkyParameters.Get(); auto* B=Entry.To.SkyParameters.Get();
            if (A && B && A->GetBaseMaterial()==B->GetBaseMaterial())
            {
                auto* Existing=Cast<UMaterialInstanceDynamic>(Entry.To.SkyMaterial.Get());
                Entry.WorkingSky.Reset(Existing ? Existing : UMaterialInstanceDynamic::Create(Entry.To.SkyMaterial.Get(),Entry.Owner.Get()));
            }
        }
    }
    void Apply(float Alpha)
    {
        for (auto& Entry:Entries)
        {
            const auto& A=Entry.From; const auto& B=Entry.To;
            if (auto* C=B.Sun.Get())
            {
                C->SetIntensity(FMath::Lerp(A.SunIntensity,B.SunIntensity,Alpha));
                C->SetLightColor(FMath::Lerp(A.SunColor,B.SunColor,Alpha));
                C->SetWorldRotation(FQuat::Slerp(A.SunRotation,B.SunRotation,Alpha));
            }
            if (auto* C=B.Sky.Get())
            {
                C->SetIntensity(FMath::Lerp(A.SkyIntensity,B.SkyIntensity,Alpha));
                C->SetLightColor(FMath::Lerp(A.SkyColor,B.SkyColor,Alpha));
            }
            if (auto* C=B.Fog.Get())
            {
                C->SetFogDensity(FMath::Lerp(A.FogDensity,B.FogDensity,Alpha));
                C->SetFogInscatteringColor(FMath::Lerp(A.FogColor,B.FogColor,Alpha));
            }
            if (auto* C=B.Post.Get())
            {
                auto P=B.PostSettings;
                P.AutoExposureBias=FMath::Lerp(A.PostSettings.AutoExposureBias,B.PostSettings.AutoExposureBias,Alpha);
                P.AutoExposureMinBrightness=FMath::Lerp(A.PostSettings.AutoExposureMinBrightness,B.PostSettings.AutoExposureMinBrightness,Alpha);
                P.AutoExposureMaxBrightness=FMath::Lerp(A.PostSettings.AutoExposureMaxBrightness,B.PostSettings.AutoExposureMaxBrightness,Alpha);
                P.BloomIntensity=FMath::Lerp(A.PostSettings.BloomIntensity,B.PostSettings.BloomIntensity,Alpha);
                P.ColorSaturation=FMath::Lerp(A.PostSettings.ColorSaturation,B.PostSettings.ColorSaturation,Alpha);
                P.ColorContrast=FMath::Lerp(A.PostSettings.ColorContrast,B.PostSettings.ColorContrast,Alpha);
                P.ColorGainShadows=FMath::Lerp(A.PostSettings.ColorGainShadows,B.PostSettings.ColorGainShadows,Alpha);
                P.ColorOffsetShadows=FMath::Lerp(A.PostSettings.ColorOffsetShadows,B.PostSettings.ColorOffsetShadows,Alpha);
                P.FilmGrainIntensity=FMath::Lerp(A.PostSettings.FilmGrainIntensity,B.PostSettings.FilmGrainIntensity,Alpha);
                P.FilmGrainScale=FMath::Lerp(A.PostSettings.FilmGrainScale,B.PostSettings.FilmGrainScale,Alpha);
                P.VignetteIntensity=FMath::Lerp(A.PostSettings.VignetteIntensity,B.PostSettings.VignetteIntensity,Alpha);
                C->Settings=P;
            }
            if (auto* C=B.SkyMesh.Get())
            {
                if (Entry.WorkingSky.IsValid())
                {
                    Entry.WorkingSky->K2_InterpolateMaterialInstanceParams(A.SkyParameters.Get(),B.SkyParameters.Get(),Alpha);
                    C->SetMaterial(0,Entry.WorkingSky.Get());
                }
                else C->SetMaterial(0,Alpha<1.f ? A.SkyMaterial.Get() : B.SkyMaterial.Get());
                if (Alpha==1.f) C->SetMaterial(0,B.SkyMaterial.Get());
            }
        }
    }
};

namespace
{
void ConfigureBoardExposure(UWorld& World,EBoardTimePhase Phase)
{
    // Equal EV limits disable eye adaptation. Interpolate that fixed EV together
    // with the authored lighting, rather than running a second adaptation clock.
    const auto& Values=GetDefault<UBoardNavigationSettings>()->BoardExposureEV100;
    const int32 Index=static_cast<int32>(Phase);
    const float EV=Values.IsValidIndex(Index) && FMath::IsFinite(Values[Index]) ? FMath::Clamp(Values[Index],-10.f,20.f) : 0.f;
    for (TActorIterator<AActor> It(&World); It; ++It)
        if (It->FindFunction(TEXT("ApplyBoardLighting")))
            if (auto* Post=Cast<APostProcessVolume>(ReferencedActor(**It,TEXT("PostProcessRef"))))
            {
                Post->Settings.bOverride_AutoExposureMinBrightness=true;
                Post->Settings.bOverride_AutoExposureMaxBrightness=true;
                Post->Settings.AutoExposureMinBrightness=EV;
                Post->Settings.AutoExposureMaxBrightness=EV;
            }
}
}

UBoardVisualTransition::UBoardVisualTransition()=default;
UBoardVisualTransition::~UBoardVisualTransition()=default;

void UBoardVisualTransition::ApplyPending()
{
    UBoardRunSubsystem::ApplyVisualSnapshot(*GetWorld(),bPendingBoard,Pending);
    if (bPendingBoard) ConfigureBoardExposure(*GetWorld(),Pending.Phase);
    AppliedKey=PendingKey;
    bHasApplied=true;
}

void UBoardVisualTransition::PausePlayer()
{
    if (PausedPlayer.IsValid()) return;
    APlayerController* Player=GetWorld()->GetFirstPlayerController();
    if (!Player) return;
    PausedPlayer=Player; Player->SetIgnoreMoveInput(true);
    if (APawn* Pawn=Player->GetPawn())
    {
        Pawn->ConsumeMovementInputVector();
        if (auto* Movement=Pawn->GetMovementComponent()) Movement->StopMovementImmediately();
    }
    if (auto* BoardPlayer=Cast<ABoardNavigationController>(Player)) BoardPlayer->SetTimeTransitionPaused(true);
}

void UBoardVisualTransition::ResumePlayer()
{
    if (APlayerController* Player=PausedPlayer.Get())
    {
        Player->SetIgnoreMoveInput(false);
        if (auto* BoardPlayer=Cast<ABoardNavigationController>(Player)) BoardPlayer->SetTimeTransitionPaused(false);
    }
    PausedPlayer.Reset();
}

void UBoardVisualTransition::Request(const FBoardTravelTurn& Conditions,bool bBoard)
{
    const FString Key=UBoardRunSubsystem::VisualTimeKey(*GetWorld(),bBoard,Conditions);
    const auto* Travel=GetWorld()->GetGameInstance()->GetSubsystem<UBoardBiomeTravel>();
    if (IsTransitionActive() && Key==PendingKey && Conditions.Weather==Pending.Weather && bBoard==bPendingBoard && !Travel->IsTravelTransitionActive()) return;
    const bool bWasActive=IsTransitionActive();
    Pending=Conditions; bPendingBoard=bBoard; PendingKey=Key;
    if (!bHasApplied || Travel->IsTravelTransitionActive() || (!bCoordinated && !bWasActive && Key==AppliedKey))
    {
        CancelForTravel(); ApplyPending(); return;
    }

    auto Next=MakeShared<FBoardLightingBlend>();
    Next->CaptureStart(*GetWorld());
    UBoardRunSubsystem::ApplyVisualSnapshot(*GetWorld(),bBoard,Conditions);
    if (bBoard) ConfigureBoardExposure(*GetWorld(),Conditions.Phase);
    Next->CaptureTarget();
    Next->Apply(0.f); // Restore the visible start before this frame is rendered.
    Blend=MoveTemp(Next);
    BlendProgress=0.f; CaptionOpacity=0.f;
    PausePlayer();
    BlendAfter=FPlatformTime::Seconds()+(bWasActive ? 0.0 : StopBeforeBlend);
    Stage=EStage::Settling;
    if (!Widget)
    {
        if (auto* Player=GetWorld()->GetFirstPlayerController(); Player && Player->IsLocalController() && GetWorld()->GetGameViewport())
        {
            Widget=CreateWidget<UBoardIrisWidget>(Player);
            if (Widget)
            {
                Widget->SetCaptionOnly();
                Widget->SetVisibility(ESlateVisibility::HitTestInvisible);
                Widget->AddToViewport(10000);
            }
        }
    }
    if (Widget)
    {
        Widget->SetDestinationPhase(Conditions.Phase);
        if (bCoordinated) Widget->SetDestinationDay(Conditions.TravelDay);
        Widget->SetCaptionOpacity(0.f);
    }
}

void UBoardVisualTransition::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    if (bCoordinated) return;
    const double Now=FPlatformTime::Seconds();
    if (Stage==EStage::Settling)
    {
        if (Now<BlendAfter) return;
        BlendStarted=Now; Stage=EStage::Blending;
    }
    if (Stage!=EStage::Blending || !Blend) return;
    BlendProgress=FMath::Clamp(static_cast<float>((Now-BlendStarted)/LightingBlendDuration),0.f,1.f);
    const float Smooth=FMath::SmoothStep(0.f,1.f,BlendProgress);
    Blend->Apply(Smooth);
    CaptionOpacity=BlendProgress<.25f ? FMath::SmoothStep(0.f,.25f,BlendProgress) : 1.f-FMath::SmoothStep(.6f,1.f,BlendProgress);
    if (Widget) Widget->SetCaptionOpacity(CaptionOpacity);
    if (BlendProgress==1.f)
    {
        AppliedKey=PendingKey;
        CancelForTravel();
    }
}

void UBoardVisualTransition::CancelForTravel()
{
    bCoordinated=false;
    Blend.Reset();
    if (Widget) Widget->RemoveFromParent();
    Widget=nullptr; CaptionOpacity=0.f; Stage=EStage::Idle;
    ResumePlayer();
}

void UBoardVisualTransition::BeginCoordinatedTurn(const FBoardTravelTurn& Conditions)
{
    bCoordinated=true;
    Request(Conditions,true);
}

void UBoardVisualTransition::SetCoordinatedProgress(float Progress)
{
    if (!bCoordinated || !Blend) return;
    BlendProgress=FMath::Clamp(Progress,0.f,1.f);
    Blend->Apply(FMath::SmoothStep(0.f,1.f,BlendProgress));
    CaptionOpacity=FMath::SmoothStep(0.f,.15f,BlendProgress)*(1.f-FMath::SmoothStep(.84f,1.f,BlendProgress));
    if (Widget) Widget->SetCaptionOpacity(CaptionOpacity);
    if (BlendProgress>=1.f) { AppliedKey=PendingKey; CancelForTravel(); }
}

void UBoardVisualTransition::Deinitialize()
{
    CancelForTravel(); Super::Deinitialize();
}
