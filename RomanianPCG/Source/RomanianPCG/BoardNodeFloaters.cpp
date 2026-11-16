#include "BoardNavigationController.h"
#include "BoardNavigationSettings.h"
#include "BoardRunPresentation.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"

TArray<FBoardNodeFloater> ABoardNavigationController::GetUpcomingNodeFloaters() const
{
    // Exactly the existing idle/destination visibility rules; no new interaction or movement path.
    if(GetAvailableDestinations().IsEmpty()) return {};
    return FBoardRunPresentation::UpcomingNodeFloaters(Graph,CurrentNode);
}

void ABoardNavigationHUD::DrawUpcomingNodeFloaters(const ABoardNavigationController& Navigation,
    float BaseScale,float PanelsBottom,const TArray<FBox2D>& DetailedCards)
{
    if(!Canvas || !GEngine) return;
    TArray<FBox2D> Occupied=DetailedCards;
    // Keep the run panels, backpack and camera help readable.
    Occupied.Add(FBox2D(FVector2D(0,0),FVector2D(420*BaseScale,PanelsBottom+8)));
    Occupied.Add(FBox2D(FVector2D(Canvas->SizeX-220*BaseScale,0),FVector2D(Canvas->SizeX,PanelsBottom+8)));
    Occupied.Add(FBox2D(FVector2D(0,Canvas->SizeY-160*BaseScale),FVector2D(380*BaseScale,Canvas->SizeY)));
    for(const auto& N:Navigation.GetAvailableDestinations())
    {
        FVector2D Arrow;
        if(Navigation.ProjectArrow(N,Arrow))
            Occupied.Add(FBox2D(Arrow-FVector2D(32,35)*BaseScale,Arrow+FVector2D(32,32)*BaseScale));
    }
    const float CardScale=FMath::Clamp(BaseScale,.8f,1.15f),FontScale=1.05f*CardScale;
    const float Pad=9*CardScale,Gap=10*CardScale;
    for(const auto& F:Navigation.GetUpcomingNodeFloaters())
    {
        FVector2D Anchor;
        if(!Navigation.ProjectWorldLocationToScreen(F.WorldPosition+FVector(0,0,GetDefault<UBoardNavigationSettings>()->ArrowHeight),Anchor)) continue;
        // Off-screen future stops stay attached to the board, rather than being pinned to a viewport edge.
        if(Anchor.X<12 || Anchor.Y<12 || Anchor.X>Canvas->SizeX-12 || Anchor.Y>Canvas->SizeY-55) continue;
        float TextW,TextH; GetTextSize(F.TypeLabel,TextW,TextH,GEngine->GetMediumFont(),FontScale);
        const FVector2D Size(TextW+2*Pad,TextH+2*Pad);
        const FVector2D Preferred(Anchor.X-Size.X*.5,Anchor.Y-Size.Y-Gap);
        const TArray<FVector2D> Offsets={FVector2D::ZeroVector,
            {0,-Size.Y-Gap},{-Size.X-Gap,0},{Size.X+Gap,0},{0,Size.Y+2*Gap},
            {-Size.X-Gap,-Size.Y-Gap},{Size.X+Gap,-Size.Y-Gap},
            {-Size.X-Gap,Size.Y+Gap},{Size.X+Gap,Size.Y+Gap},{0,-2*(Size.Y+Gap)},
            {-2*(Size.X+Gap),0},{2*(Size.X+Gap),0}};
        FVector2D Top=Preferred; bool Placed=false;
        for(const auto& Offset:Offsets)
        {
            const FVector2D Candidate=Preferred+Offset;
            if(Candidate.X<12 || Candidate.Y<12 || Candidate.X+Size.X>Canvas->SizeX-12 || Candidate.Y+Size.Y>Canvas->SizeY-55) continue;
            const FBox2D Bounds(Candidate-FVector2D(4,4),Candidate+Size+FVector2D(4,4));
            if(Occupied.ContainsByPredicate([&](const auto& B){return B.Intersect(Bounds);})) continue;
            Top=Candidate; Placed=true; break;
        }
        if(!Placed) continue; // Pan/zoom exposes crowded/off-screen stops without obscuring the immediate card.
        Occupied.Add(FBox2D(Top,Top+Size));
        const float Alpha=F.Opacity;
        const FVector2D LineStart(Top.X+Size.X*.5,Top.Y+Size.Y);
        FBox2D ConnectorBounds(ForceInit); ConnectorBounds+=LineStart; ConnectorBounds+=Anchor;
        // Future pins/lines must not paint over the immediate destination's own details.
        if(!DetailedCards.ContainsByPredicate([&](const auto& B){return B.Intersect(ConnectorBounds);}))
            DrawLine(LineStart.X,LineStart.Y,Anchor.X,Anchor.Y,FLinearColor(.65f,.82f,.85f,Alpha*.7f),1.f);
        DrawRect(FLinearColor(.022f,.030f,.037f,Alpha),Top.X,Top.Y,Size.X,Size.Y);
        const FLinearColor Edge(.36f,.58f,.62f,Alpha);
        // Edges only: an opaque full-size border behind this card would defeat its transparency.
        DrawRect(Edge,Top.X,Top.Y,Size.X,1); DrawRect(Edge,Top.X,Top.Y+Size.Y-1,Size.X,1);
        DrawRect(Edge,Top.X,Top.Y,1,Size.Y); DrawRect(Edge,Top.X+Size.X-1,Top.Y,1,Size.Y);
        if(!DetailedCards.ContainsByPredicate([&](const auto& B){return B.IsInside(Anchor);}))
            DrawRect(Edge,Anchor.X-2,Anchor.Y-2,4,4);
        DrawText(F.TypeLabel,FLinearColor(.93f,.96f,.97f,F.Depth==2 ? .96f : .67f),
            Top.X+Pad,Top.Y+Pad,GEngine->GetMediumFont(),FontScale);
    }
}
