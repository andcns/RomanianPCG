#pragma once

#include "CoreMinimal.h"
#include "Engine/Texture2D.h"
#include "Engine/Font.h"
#include "Engine/Engine.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "Brushes/SlateColorBrush.h"
#include "Rendering/DrawElements.h"
#include "Widgets/Layout/SBorder.h"

// Shared pixel-parchment presentation; gameplay widgets keep their existing callbacks.
namespace BoardParchmentStyle
{
inline FLinearColor Ink() { return FLinearColor(.18f,.115f,.065f); }
inline FLinearColor MutedInk() { return FLinearColor(.31f,.23f,.14f); }
// Imported fonts are shared between Slate and Canvas; keep resources alive in packaged runs.
inline UFont* CanvasFont()
{
    static UFont* Face=LoadObject<UFont>(nullptr,TEXT("/Game/RomanianPCG/UI/Fonts/Marcellus/Marcellus-Regular_Font.Marcellus-Regular_Font"));
    if(Face && !Face->IsRooted()) Face->AddToRoot();
    return Face ? Face : (GEngine ? GEngine->GetMediumFont() : nullptr);
}
inline FSlateFontInfo TitleFont(float Size)
{
    static UFont* Face=LoadObject<UFont>(nullptr,TEXT("/Game/RomanianPCG/UI/Fonts/Cinzel/static/Cinzel-Regular_Font.Cinzel-Regular_Font"));
    if(Face && !Face->IsRooted()) Face->AddToRoot();
    return Face ? FSlateFontInfo(Face,Size) : FCoreStyle::GetDefaultFontStyle("Bold",Size);
}
// Body is Alegreya; controls and counters are Marcellus.
inline FSlateFontInfo Font(float Size,bool Heading=false)
{
    static UFont* Body=LoadObject<UFont>(nullptr,TEXT("/Game/RomanianPCG/UI/Fonts/Alegreya/static/Alegreya-Regular_Font.Alegreya-Regular_Font"));
    static UFont* Display=LoadObject<UFont>(nullptr,TEXT("/Game/RomanianPCG/UI/Fonts/Marcellus/Marcellus-Regular_Font.Marcellus-Regular_Font"));
    if(Body && !Body->IsRooted()) Body->AddToRoot();
    if(Display && !Display->IsRooted()) Display->AddToRoot();
    UFont* Chosen=Heading ? Display : Body;
    return Chosen ? FSlateFontInfo(Chosen,Size) : FCoreStyle::GetDefaultFontStyle(Heading ? "Bold" : "Regular",Size);
}
inline const FButtonStyle& IconButton()
{
    static const FButtonStyle Style=[]()
    {
        FButtonStyle B=FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("Button");
        FSlateBrush Empty;Empty.DrawAs=ESlateBrushDrawType::NoDrawType;
        B.SetNormal(Empty);B.SetHovered(Empty);B.SetPressed(Empty);
        B.SetNormalPadding(FMargin(0));B.SetPressedPadding(FMargin(0));
        return B;
    }();
    return Style;
}
inline const FSlateBrush& Panel()
{
    static const FSlateBrush Brush=[]()
    {
        // Middle 48x48 panel in the 144x48 parchment spritesheet.
        // Preserve its border corners while only expanding the blank interior.
        FSlateBrush Result;
        UTexture2D* Atlas=LoadObject<UTexture2D>(nullptr,TEXT("/Game/RomanianPCG/UI/panels.panels"));
        if(Atlas) Atlas->AddToRoot();
        Result.SetResourceObject(Atlas);
        Result.DrawAs=ESlateBrushDrawType::Box;
        Result.Margin=FMargin(.20f);
        Result.ImageSize=FVector2D(48.f,48.f);
        Result.SetUVRegion(FBox2f(FVector2f(48.f/144.f,0.f),FVector2f(96.f/144.f,1.f)));
        return Result;
    }();
    return Brush;
}
inline const FSlateBrush& OrnatePanel()
{
    static const FSlateBrush Brush=[]()
    {
        FSlateBrush B=Panel();
        B.SetUVRegion(FBox2f(FVector2f(0.f,0.f),FVector2f(48.f/144.f,1.f)));
        B.Margin=FMargin(.39f);
        return B;
    }();
    return Brush;
}
inline const FButtonStyle& Button()
{
    static const FButtonStyle Style=[]()
    {
        FButtonStyle Result=FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("Button");
        UTexture2D* Atlas=LoadObject<UTexture2D>(nullptr,TEXT("/Game/RomanianPCG/UI/buttons.buttons"));
        if(Atlas) Atlas->AddToRoot();
        auto MakeRow=[Atlas](int32 Row)
        {
            FSlateBrush B;
            B.SetResourceObject(Atlas);
            B.ImageSize=FVector2D(64.f,16.f);
            B.DrawAs=ESlateBrushDrawType::Box;
            B.Margin=FMargin(.14f,.28f);
            B.SetUVRegion(FBox2f(FVector2f(0.f,Row*16.f/48.f),FVector2f(64.f/176.f,(Row+1)*16.f/48.f)));
            return B;
        };
        FSlateBrush Normal=MakeRow(1),Hover=MakeRow(2),Pressed=MakeRow(0);
        Result.SetNormal(Normal);Result.SetHovered(Hover);Result.SetPressed(Pressed);Result.SetDisabled(Normal);
        const FSlateColor LightLabel(FLinearColor(.98f,.92f,.74f));
        Result.SetNormalForeground(LightLabel);Result.SetHoveredForeground(LightLabel);
        Result.SetPressedForeground(LightLabel);Result.SetDisabledForeground(LightLabel);
        return Result;
    }();
    return Style;
}
inline const FTextBlockStyle& ButtonText()
{
    static const FTextBlockStyle Style=[]()
    {
        FTextBlockStyle S=FCoreStyle::Get().GetWidgetStyle<FTextBlockStyle>("ButtonText");
        S.SetFont(Font(18.f,true));
        S.SetColorAndOpacity(FSlateColor(FLinearColor(.98f,.93f,.76f)));
        return S;
    }();
    return Style;
}
inline const FButtonStyle& SlotButton()
{
    static const FButtonStyle Style=[]()
    {
        FButtonStyle B=Button();
        // Keep equipment and inventory tiles as simple yellow wood panels.
        FSlateBrush Slot=Panel();
        Slot.Margin=FMargin(.20f);
        B.SetNormal(Slot); B.SetHovered(Slot); B.SetPressed(Slot);
        return B;
    }();
    return Style;
}
inline const FSlateBrush& PixelPanelFill()
{
    static const FSlateColorBrush Fill(FLinearColor(.91f,.79f,.48f,.97f));
    return Fill;
}
}

// Matches the manually stamped block border of the top-left HUD panel.
// Draws the fill as a normal SBorder, then paints crisp repeating ornaments
// at the actual panel size (never stretching the pixel frame).
class SBoardPixelPanel : public SBorder
{
public:
    virtual int32 OnPaint(const FPaintArgs& Args,const FGeometry& AllottedGeometry,
        const FSlateRect& MyCullingRect,FSlateWindowElementList& OutDrawElements,
        int32 LayerId,const FWidgetStyle& InWidgetStyle,bool bParentEnabled) const override
    {
        const int32 ChildLayer=SBorder::OnPaint(Args,AllottedGeometry,MyCullingRect,
            OutDrawElements,LayerId,InWidgetStyle,bParentEnabled);
        const FVector2D S=AllottedGeometry.GetLocalSize();
        if(S.X<38 || S.Y<38) return ChildLayer;
        const FSlateBrush* White=FCoreStyle::Get().GetBrush("WhiteBrush");
        const FLinearColor Dark(.27f,.19f,.11f,.98f),Light(.98f,.91f,.64f,.97f);
        const int32 BorderLayer=ChildLayer+1;
        auto Rect=[&](float X,float Y,float W,float H,const FLinearColor& Color)
        {
            if(W<=0 || H<=0) return;
            FSlateDrawElement::MakeBox(OutDrawElements,BorderLayer,
                AllottedGeometry.ToPaintGeometry(FVector2D(W,H),
                    FSlateLayoutTransform(FVector2D(X,Y))),
                White,ESlateDrawEffect::None,Color);
        };
        const float Edge=5.f,Tile=16.f;
        Rect(0,0,S.X,Edge,Dark); Rect(0,S.Y-Edge,S.X,Edge,Dark);
        Rect(0,0,Edge,S.Y,Dark); Rect(S.X-Edge,0,Edge,S.Y,Dark);
        for(float X=Tile;X+Tile<S.X-Tile*.25f;X+=Tile)
        {
            Rect(X,Edge,11,6,Dark); Rect(X+3,Edge+6,5,6,Dark);
            Rect(X,S.Y-Edge-6,11,6,Dark); Rect(X+3,S.Y-Edge-12,5,6,Dark);
        }
        for(float Y=Tile;Y+Tile<S.Y-Tile*.25f;Y+=Tile)
        {
            Rect(Edge,Y,6,11,Dark); Rect(Edge+6,Y+3,6,5,Dark);
            Rect(S.X-Edge-6,Y,6,11,Dark); Rect(S.X-Edge-12,Y+3,6,5,Dark);
        }
        for(int32 I=0;I<2;++I) for(int32 J=0;J<2;++J)
        {
            const float X=I ? S.X-12 : 0;
            const float Y=J ? S.Y-12 : 0;
            Rect(X,Y,12,12,Light);
            Rect(X+3,Y+3,6,6,Dark);
        }
        return BorderLayer;
    }
};
