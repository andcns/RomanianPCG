#include "BoardNavigationController.h"
#include "BoardParchmentStyle.h"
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
    // World-space identity wins over screen-space collision avoidance. Future labels never relocate.
    const float CardScale=FMath::Clamp(BaseScale*1.10f,.90f,1.25f),FontScale=1.10f*CardScale;
    const float Pad=12*CardScale,Gap=10*CardScale;
    for(const auto& F:Navigation.GetUpcomingNodeFloaters())
    {
        FVector2D Anchor;
        if(!Navigation.ProjectWorldLocationToScreen(F.WorldPosition+FVector(0,0,GetDefault<UBoardNavigationSettings>()->ArrowHeight),Anchor)) continue;
        // Off-screen future stops stay attached to the board, rather than being pinned to a viewport edge.
        if(Anchor.X<12 || Anchor.Y<12 || Anchor.X>Canvas->SizeX-12 || Anchor.Y>Canvas->SizeY-55) continue;
        float TextW,TextH; GetTextSize(F.TypeLabel,TextW,TextH,BoardParchmentStyle::CanvasFont(),FontScale);
        const FVector2D Size(176.f*CardScale,44.f*CardScale);
        const FVector2D Top(Anchor.X-Size.X*.5f,Anchor.Y-Size.Y-Gap);
        const float Alpha=.88f;
        const FVector2D LineStart(Top.X+Size.X*.5,Top.Y+Size.Y);
        FBox2D ConnectorBounds(ForceInit); ConnectorBounds+=LineStart; ConnectorBounds+=Anchor;
        // Future pins/lines must not paint over the immediate destination's own details.
        if(!DetailedCards.ContainsByPredicate([&](const auto& B){return B.Intersect(ConnectorBounds);}))
            DrawLine(LineStart.X,LineStart.Y,Anchor.X,Anchor.Y,FLinearColor(.65f,.82f,.85f,Alpha*.7f),1.f);
        // Three-part label artwork: end caps retain their pixel shape, middle expands.
        static UTexture2D* LabelAtlas=LoadObject<UTexture2D>(nullptr,TEXT("/Game/RomanianPCG/UI/labels.labels"));
        if(LabelAtlas && !LabelAtlas->IsRooted()) LabelAtlas->AddToRoot();
        if(LabelAtlas)
        {
            const float Cap=FMath::Min(13.f*CardScale,Size.X*.2f);
            const float Widths[]={Cap,Size.X-2.f*Cap,Cap};
            const float Us[]={0.f,10.f/64.f,54.f/64.f};
            const float UWidths[]={10.f/64.f,44.f/64.f,10.f/64.f};
            float X=Top.X;
            for(int32 Part=0;Part<3;++Part)
            {
                Canvas->K2_DrawTexture(LabelAtlas,FVector2D(X,Top.Y),FVector2D(Widths[Part],Size.Y),
                    FVector2D(Us[Part],0.f),FVector2D(UWidths[Part],.5f),
                    FLinearColor(1.f,1.f,1.f,Alpha),BLEND_Translucent,0.f,FVector2D(.5f,.5f));
                X+=Widths[Part];
            }
        }
        else DrawParchment(Top,Size,12.f*CardScale);
        const FLinearColor Edge(.45f,.28f,.12f,Alpha);
        if(!DetailedCards.ContainsByPredicate([&](const auto& B){return B.IsInside(Anchor);}))
        {
            DrawRect(Edge,Anchor.X-3,Anchor.Y-3,6,6);
            DrawRect(FLinearColor(.98f,.79f,.34f,Alpha),Anchor.X-1,Anchor.Y-1,2,2);
        }
        DrawText(F.TypeLabel,FLinearColor(.94f,.82f,.58f,Alpha),
            Top.X+(Size.X-TextW)*.5f,Top.Y+(Size.Y-TextH)*.5f,BoardParchmentStyle::CanvasFont(),FontScale);
    }
}
