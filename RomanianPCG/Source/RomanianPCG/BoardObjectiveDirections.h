#pragma once

#include "CoreMinimal.h"

// Objective-relative directions. Each origin defines its own North: the straight
// line towards the finish (board) or exit (biome). Both HUD and advice use this.
namespace BoardObjectiveDirections
{
inline FVector NorthVector(const FVector& Origin,const FVector& Objective)
{
    return FVector(Objective.X-Origin.X,Objective.Y-Origin.Y,0.f).GetSafeNormal();
}

inline FString Bearing(const FVector& Origin,const FVector& Destination,const FVector& Objective)
{
    const FVector North=NorthVector(Origin,Objective);
    const FVector Road=NorthVector(Origin,Destination);
    if(North.IsNearlyZero() || Road.IsNearlyZero()) return TEXT("Route");
    // Positive clockwise: East of the objective points 90 degrees clockwise.
    const float Dot=North.X*Road.X+North.Y*Road.Y;
    const float ClockwiseCross=North.Y*Road.X-North.X*Road.Y;
    const float Degrees=FMath::RadiansToDegrees(FMath::Atan2(ClockwiseCross,Dot));
    const int32 Sector=(FMath::RoundToInt(Degrees/45.f)%8+8)%8;
    static const TCHAR* BearingNames[]={TEXT("North"),TEXT("North-east"),TEXT("East"),TEXT("South-east"),TEXT("South"),TEXT("South-west"),TEXT("West"),TEXT("North-west")};
    return BearingNames[Sector];
}
}
