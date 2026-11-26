#include "GraveyardVisualTuning.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/ArrowComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UnrealType.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"

AGraveyardVisualTuning::AGraveyardVisualTuning()
{
    PrimaryActorTick.bCanEverTick=false;
    // The tuning meshes are viewport guides, never duplicate runtime geometry.
    SetActorHiddenInGame(true);
    SetActorEnableCollision(false);
    PreviewRoot=CreateDefaultSubobject<USceneComponent>(TEXT("VisualTuningRoot"));
    RootComponent=PreviewRoot;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> PostAsset(TEXT("/Game/RomanianPCG/Art/ThirdParty/KayKit/graveyard/fbx/post_lantern.post_lantern"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> LanternAsset(TEXT("/Game/RomanianPCG/Art/ThirdParty/KayKit/graveyard/fbx/post_lantern_lantern.post_lantern_lantern"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> CryptAsset(TEXT("/Game/RomanianPCG/Art/ThirdParty/KayKit/graveyard/fbx/crypt.crypt"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> LeftAsset(TEXT("/Game/RomanianPCG/Art/ThirdParty/KayKit/graveyard/fbx/arch_gate_right.arch_gate_right"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> RightAsset(TEXT("/Game/RomanianPCG/Art/ThirdParty/KayKit/graveyard/fbx/arch_gate_left.arch_gate_left"));
    static const TCHAR* GuideSiteNames[]={TEXT("Entrance"),TEXT("Exit"),TEXT("Crypt"),TEXT("BellTower"),TEXT("Church")};
    for(int32 I=0;I<5;++I)
    {
        const FString Prefix=GuideSiteNames[I];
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
    ChurchPreviewAnchor=CreateDefaultSubobject<USceneComponent>(TEXT("ChurchMesh_PreviewAnchor"));
    ChurchPreviewAnchor->SetupAttachment(PreviewRoot);
    ChurchPreviewAnchor->SetRelativeLocation(FVector(1800,1400,0));
    BellTowerPreviewAnchor=CreateDefaultSubobject<USceneComponent>(TEXT("BellTowerMesh_PreviewAnchor"));
    BellTowerPreviewAnchor->SetupAttachment(PreviewRoot);
    BellTowerPreviewAnchor->SetRelativeLocation(FVector(2600,1400,0));
    // Selectable blockout proxies: these are visual handles, not additional buildings.
    static ConstructorHelpers::FObjectFinder<UStaticMesh> PreviewCube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    ChurchPreviewProxy=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Church_ViewportProxy"));
    ChurchPreviewProxy->SetupAttachment(ChurchPreviewAnchor);
    if(PreviewCube.Succeeded()) ChurchPreviewProxy->SetStaticMesh(PreviewCube.Object);
    ChurchPreviewProxy->SetRelativeLocation(FVector(0,0,230));
    ChurchPreviewProxy->SetRelativeScale3D(FVector(3.8f,3.0f,4.6f));
    ChurchPreviewProxy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    BellTowerPreviewProxy=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BellTower_ViewportProxy"));
    BellTowerPreviewProxy->SetupAttachment(BellTowerPreviewAnchor);
    if(PreviewCube.Succeeded()) BellTowerPreviewProxy->SetStaticMesh(PreviewCube.Object);
    BellTowerPreviewProxy->SetRelativeLocation(FVector(0,0,300));
    BellTowerPreviewProxy->SetRelativeScale3D(FVector(4.5f,4.5f,6.f));
    BellTowerPreviewProxy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    // Arrows sit on the FRONT faces, pointing outwards toward the approach.
    ChurchFrontArrow=CreateDefaultSubobject<UArrowComponent>(TEXT("Church_FRONT_EntranceSide"));
    ChurchFrontArrow->SetupAttachment(ChurchPreviewAnchor);
    ChurchFrontArrow->SetRelativeLocation(FVector(200,0,150));
    ChurchFrontArrow->SetArrowColor(FColor::Green);
    ChurchFrontArrow->SetArrowSize(4.f);
    ChurchFrontArrow->SetArrowLength(150.f);
    ChurchFrontArrow->bIsScreenSizeScaled=false;
    BellTowerLadderArrow=CreateDefaultSubobject<UArrowComponent>(TEXT("BellTower_FRONT_LadderSide"));
    BellTowerLadderArrow->SetupAttachment(BellTowerPreviewAnchor);
    BellTowerLadderArrow->SetRelativeLocation(FVector(-235,0,180));
    BellTowerLadderArrow->SetRelativeRotation(FRotator(0,180,0));
    BellTowerLadderArrow->SetArrowColor(FColor::Yellow);
    BellTowerLadderArrow->SetArrowSize(4.f);
    BellTowerLadderArrow->SetArrowLength(150.f);
    BellTowerLadderArrow->bIsScreenSizeScaled=false;
    for(int32 I=0;I<2;++I)
    {
        UStaticMeshComponent* Leaf=CreateDefaultSubobject<UStaticMeshComponent>(I==0 ? TEXT("Gate_LeftLeaf") : TEXT("Gate_RightLeaf"));
        Leaf->SetupAttachment(GatesPreviewAnchor);
        if(I==0 && LeftAsset.Succeeded()) Leaf->SetStaticMesh(LeftAsset.Object);
        if(I==1 && RightAsset.Succeeded()) Leaf->SetStaticMesh(RightAsset.Object);
        if(UStaticMesh* Mesh=Leaf->GetStaticMesh())
        {
            const FVector Size=Mesh->GetBounds().BoxExtent*2.f;
            const float Scale=290.f/FMath::Max(1.f,Size.Z);
            const bool bWidthX=Size.X>Size.Y;
            const float HalfWidth=(bWidthX ? Size.X : Size.Y)*Scale*.5f;
            const float Sign=I==0 ? -1.f : 1.f;
            Leaf->SetRelativeRotation(FRotator(0,(bWidthX ? 90.f : 0.f)+(I==0 ? 180.f : 0.f),0));
            Leaf->SetRelativeScale3D(FVector(Scale));
            Leaf->SetRelativeLocation(FVector(0,Sign*HalfWidth,Size.Z*Scale*.5f)
                -Leaf->GetRelativeRotation().RotateVector(Mesh->GetBounds().Origin*Scale));
        }
        Leaf->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        GateLeaves.Add(Leaf);
    }
}
UStaticMeshComponent* AGraveyardVisualTuning::GetPost(int32 I) const { return LampPosts.IsValidIndex(I) ? LampPosts[I].Get() : nullptr; }
UStaticMeshComponent* AGraveyardVisualTuning::GetLantern(int32 I) const { return LampLanterns.IsValidIndex(I) ? LampLanterns[I].Get() : nullptr; }
UPointLightComponent* AGraveyardVisualTuning::GetLight(int32 I) const { return LampLights.IsValidIndex(I) ? LampLights[I].Get() : nullptr; }
UStaticMeshComponent* AGraveyardVisualTuning::GetGateLeaf(int32 I) const { return GateLeaves.IsValidIndex(I) ? GateLeaves[I].Get() : nullptr; }

void AGraveyardVisualTuning::CapturePreviewLampPlacements()
{
#if WITH_EDITOR
    AActor* Generator=nullptr;
    for(TActorIterator<AActor> It(GetWorld());It;++It)
    {
        if(It->FindFunction(TEXT("RegenerateTerrain")) && FindFProperty<FIntProperty>(It->GetClass(),TEXT("Seed")))
        { Generator=*It; break; }
    }
    if(!Generator)
    {
        UE_LOG(LogTemp,Error,TEXT("Visual tuning capture: graveyard generator not found."));
        return;
    }
    auto Landmark=[Generator](FName Tag)->const USceneComponent*
    {
        const USceneComponent* Found=nullptr;
        TInlineComponentArray<USceneComponent*> Components;
        Generator->GetComponents(Components);
        for(const USceneComponent* Component:Components)
            if(Component->ComponentHasTag(Tag))
            {
                if(Found) return nullptr;
                Found=Component;
            }
        return Found;
    };
    const FObjectPropertyBase* SpawnProperty=FindFProperty<FObjectPropertyBase>(Generator->GetClass(),TEXT("PreviewPlayerStart"));
    const APlayerStart* Entrance=SpawnProperty
        ? Cast<APlayerStart>(SpawnProperty->GetObjectPropertyValue_InContainer(Generator)) : nullptr;
    const USceneComponent* Exit=Landmark(TEXT("Biome.Landmark.Exit"));
    const USceneComponent* Hint=Landmark(TEXT("Biome.Landmark.Hint"));
    const USceneComponent* Bell=Landmark(TEXT("Biome.Landmark.Bell"));
    const USceneComponent* Church=Landmark(TEXT("Biome.Landmark.Church"));
    if(!Church) Church=Landmark(TEXT("Biome.Landmark.Chapel"));
    if(!Church)
    {
        TInlineComponentArray<USceneComponent*> Parts;
        Generator->GetComponents(Parts);
        for(const USceneComponent* Part:Parts)
            if(Part->GetName().Contains(TEXT("Church")) || Part->GetName().Contains(TEXT("Chapel")))
            { Church=Part; break; }
    }
    if(!Entrance || !Exit || !Hint || !Bell || !Church || LampPreviewAnchors.Num()!=5)
    {
        UE_LOG(LogTemp,Error,TEXT("Visual tuning capture: missing one or more preview landmarks (entrance/exit/hint/bell/church). No offsets saved."));
        return;
    }
    const FTransform Reference[5]={
        Entrance->GetActorTransform(),Exit->GetComponentTransform(),Hint->GetComponentTransform(),
        Bell->GetComponentTransform(),Church->GetComponentTransform()
    };
    Modify();
    CapturedLampOffsets.SetNum(5);
    for(int32 I=0;I<5;++I)
    {
        CapturedLampOffsets[I]=LampPreviewAnchors[I]->GetComponentTransform().GetRelativeTransform(Reference[I]);
        UE_LOG(LogTemp,Display,TEXT("Captured graveyard lamp %d relative offset %s"),I,*CapturedLampOffsets[I].ToHumanReadableString());
    }
    bCapturedLampPlacement=true;
    MarkPackageDirty();
    UE_LOG(LogTemp,Display,TEXT("Captured all five graveyard lamp placements. Save the graveyard level now."));
#endif
}

void AGraveyardVisualTuning::CapturePreviewObjectPlacements()
{
#if WITH_EDITOR
    AActor* Generator=nullptr;
    for(TActorIterator<AActor> It(GetWorld());It;++It)
        if(It->FindFunction(TEXT("RegenerateTerrain")) && FindFProperty<FIntProperty>(It->GetClass(),TEXT("Seed")))
        { Generator=*It; break; }
    if(!Generator || !CryptPreviewAnchor || !GatesPreviewAnchor || !ChurchPreviewAnchor || !BellTowerPreviewAnchor)
    {
        UE_LOG(LogTemp,Error,TEXT("Object capture: missing generator, crypt or gate preview."));
        return;
    }
    auto FindUnique=[Generator](FName Tag)->const USceneComponent*
    {
        const USceneComponent* Match=nullptr;
        TInlineComponentArray<USceneComponent*> Components;
        Generator->GetComponents(Components);
        for(const USceneComponent* Component:Components)
            if(Component->ComponentHasTag(Tag))
            {
                if(Match) return nullptr;
                Match=Component;
            }
        return Match;
    };
    const USceneComponent* Hint=FindUnique(TEXT("Biome.Landmark.Hint"));
    const USceneComponent* Exit=FindUnique(TEXT("Biome.Landmark.Exit"));
    const USceneComponent* Church=FindUnique(TEXT("Biome.Landmark.Church"));
    if(!Church) Church=FindUnique(TEXT("Biome.Landmark.Chapel"));
    const USceneComponent* Bell=FindUnique(TEXT("Biome.Landmark.Bell"));
    if(!Hint || !Exit || !Church || !Bell)
    {
        UE_LOG(LogTemp,Error,TEXT("Object capture: unique hint/exit/church/bell landmarks not found; no changes saved."));
        return;
    }
    Modify();
    CapturedCryptOffset=CryptPreviewAnchor->GetComponentTransform().GetRelativeTransform(Hint->GetComponentTransform());
    CapturedGateOffset=GatesPreviewAnchor->GetComponentTransform().GetRelativeTransform(Exit->GetComponentTransform());
    CapturedChurchOffset=ChurchPreviewAnchor->GetComponentTransform().GetRelativeTransform(Church->GetComponentTransform());
    CapturedBellTowerOffset=BellTowerPreviewAnchor->GetComponentTransform().GetRelativeTransform(Bell->GetComponentTransform());
    bCapturedObjectPlacement=true;
    MarkPackageDirty();
    UE_LOG(LogTemp,Display,TEXT("Captured crypt offset %s and gate offset %s. Save the graveyard level."),
        *CapturedCryptOffset.ToHumanReadableString(),*CapturedGateOffset.ToHumanReadableString());
#endif
}
