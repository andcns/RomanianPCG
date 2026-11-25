#include "GraveyardVisualTuning.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "UObject/ConstructorHelpers.h"

AGraveyardVisualTuning::AGraveyardVisualTuning()
{
    PrimaryActorTick.bCanEverTick=false;
    PreviewRoot=CreateDefaultSubobject<USceneComponent>(TEXT("VisualTuningRoot"));
    RootComponent=PreviewRoot;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> PostAsset(TEXT("/Game/RomanianPCG/Art/ThirdParty/KayKit/graveyard/fbx/post_lantern.post_lantern"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> LanternAsset(TEXT("/Game/RomanianPCG/Art/ThirdParty/KayKit/graveyard/fbx/post_lantern_lantern.post_lantern_lantern"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> CryptAsset(TEXT("/Game/RomanianPCG/Art/ThirdParty/KayKit/graveyard/fbx/crypt.crypt"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> LeftAsset(TEXT("/Game/RomanianPCG/Art/ThirdParty/KayKit/graveyard/fbx/arch_gate_right.arch_gate_right"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> RightAsset(TEXT("/Game/RomanianPCG/Art/ThirdParty/KayKit/graveyard/fbx/arch_gate_left.arch_gate_left"));
    static const TCHAR* Names[]={TEXT("Entrance"),TEXT("Exit"),TEXT("Crypt"),TEXT("BellTower"),TEXT("Church")};
    for(int32 I=0;I<5;++I)
    {
        const FString Prefix=Names[I];
        USceneComponent* Anchor=CreateDefaultSubobject<USceneComponent>(*FString::Printf(TEXT("%s_PreviewAnchor"),*Prefix));
        Anchor->SetupAttachment(PreviewRoot);
        Anchor->SetRelativeLocation(FVector(I*750.f,0,0));
        LampPreviewAnchors.Add(Anchor);
        UStaticMeshComponent* Post=CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("%s_Post"),*Prefix));
        Post->SetupAttachment(Anchor);
        if(PostAsset.Succeeded()) Post->SetStaticMesh(PostAsset.Object);
        Post->SetRelativeScale3D(FVector(1.4f));
        Post->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        LampPosts.Add(Post);
        UStaticMeshComponent* Lantern=CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("%s_HangingLantern"),*Prefix));
        Lantern->SetupAttachment(Post);
        if(LanternAsset.Succeeded()) Lantern->SetStaticMesh(LanternAsset.Object);
        // Keep the separate KayKit lantern tucked beneath the wooden arm.
        Lantern->SetRelativeLocation(FVector(0,70.f,170.f));
        Lantern->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        LampLanterns.Add(Lantern);
        UPointLightComponent* Light=CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("%s_Light"),*Prefix));
        Light->SetupAttachment(Lantern);
        Light->SetRelativeLocation(FVector(0,0,-10));
        Light->SetIntensity(4200.f);
        Light->SetAttenuationRadius(900.f);
        Light->SetLightColor(FLinearColor(1.f,.68f,.34f));
        Light->SetCastShadows(false);
        LampLights.Add(Light);
    }
    CryptPreviewAnchor=CreateDefaultSubobject<USceneComponent>(TEXT("CryptMesh_PreviewAnchor"));
    CryptPreviewAnchor->SetupAttachment(PreviewRoot);
    CryptPreviewAnchor->SetRelativeLocation(FVector(0,1400,0));
    CryptPreview=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Crypt_Visual"));
    CryptPreview->SetupAttachment(CryptPreviewAnchor);
    if(CryptAsset.Succeeded()) CryptPreview->SetStaticMesh(CryptAsset.Object);
    CryptPreview->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GatesPreviewAnchor=CreateDefaultSubobject<USceneComponent>(TEXT("Gates_PreviewAnchor"));
    GatesPreviewAnchor->SetupAttachment(PreviewRoot);
    GatesPreviewAnchor->SetRelativeLocation(FVector(1000,1400,0));
    for(int32 I=0;I<2;++I)
    {
        UStaticMeshComponent* Leaf=CreateDefaultSubobject<UStaticMeshComponent>(I==0 ? TEXT("Gate_LeftLeaf") : TEXT("Gate_RightLeaf"));
        Leaf->SetupAttachment(GatesPreviewAnchor);
        if(I==0 && LeftAsset.Succeeded()) Leaf->SetStaticMesh(LeftAsset.Object);
        if(I==1 && RightAsset.Succeeded()) Leaf->SetStaticMesh(RightAsset.Object);
        Leaf->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        GateLeaves.Add(Leaf);
    }
}
UStaticMeshComponent* AGraveyardVisualTuning::GetPost(int32 I) const { return LampPosts.IsValidIndex(I) ? LampPosts[I].Get() : nullptr; }
UStaticMeshComponent* AGraveyardVisualTuning::GetLantern(int32 I) const { return LampLanterns.IsValidIndex(I) ? LampLanterns[I].Get() : nullptr; }
UPointLightComponent* AGraveyardVisualTuning::GetLight(int32 I) const { return LampLights.IsValidIndex(I) ? LampLights[I].Get() : nullptr; }
UStaticMeshComponent* AGraveyardVisualTuning::GetGateLeaf(int32 I) const { return GateLeaves.IsValidIndex(I) ? GateLeaves[I].Get() : nullptr; }
