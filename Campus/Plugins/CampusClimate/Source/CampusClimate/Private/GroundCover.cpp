#include "SchoolClimate.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

void USchoolClimate::MakeLawn()
{
    AActor* Group=Effects.Get();
    if(!Group||FParse::Param(FCommandLine::Get(),TEXT("LSBaseFinish"))||
       FParse::Param(FCommandLine::Get(),TEXT("LSNoShortGrass"))) return;

    // Survey coordinates are already in UE centimetres. Each small patch
    // follows its own measured tangent plane. No tick or physics per blade.
    TArray<uint8> Data;
    const FString Source=FPaths::ProjectContentDir()/TEXT("Climate/Data/Lawn.bin");
    constexpr int32 Variants=8;
    constexpr int32 Stride=8*sizeof(float);
    if(!FFileHelper::LoadFileToArray(Data,*Source)||Data.Num()<8||FMemory::Memcmp(Data.GetData(),"LSG2",4)!=0)
    {
        UE_LOG(LogTemp,Warning,TEXT("CAMPUS grass placement data missing or unreadable"));
        return;
    }
    int32 Sets=0;
    FMemory::Memcpy(&Sets,Data.GetData()+4,4);
    int32 Offset=8;
    int32 Counts[Variants]={};
    int32 Starts[Variants]={};
    if(Sets!=Variants) return;
    for(int32 I=0;I<Sets;++I)
    {
        if(Offset>Data.Num()-4) return;
        FMemory::Memcpy(&Counts[I],Data.GetData()+Offset,4);
        Offset+=4;
        Starts[I]=Offset;
        if(Counts[I]<=0||Counts[I]>(Data.Num()-Offset)/Stride) return;
        Offset+=Counts[I]*Stride;
    }
    if(Offset!=Data.Num()) return;
    auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Academy/Finish/M_Acad_Bermuda.M_Acad_Bermuda"));
    if(!Base)
    {
        UE_LOG(LogTemp,Warning,TEXT("CAMPUS Bermuda material missing"));
        return;
    }
    const int32 Range=bReduced?625:1030;
    auto* Growth=UMaterialInstanceDynamic::Create(Base,this);
    Growth->SetScalarParameterValue(TEXT("SwardRange"),float(Range));
    Wet.Add(Growth);
    int32 Total=0;
    for(int32 I=0;I<Sets;++I)
    {
        const FString Key=FString::Printf(TEXT("LS_Bermuda%02d"),I);
        const FString Path=TEXT("/Game/Campus/Lawn/StaticMeshes/")+Key+TEXT(".")+Key;
        auto* Mesh=LoadObject<UStaticMesh>(nullptr,*Path);
        if(!Mesh)
        {
            UE_LOG(LogTemp,Warning,TEXT("CAMPUS Missing short grass %s"),*Key);
            continue;
        }
        auto* Patches=NewObject<UInstancedStaticMeshComponent>(Group);
        Patches->SetMobility(EComponentMobility::Movable);
        Patches->SetupAttachment(Group->GetRootComponent());
        Patches->SetStaticMesh(Mesh);
        Patches->SetMaterial(0,Growth);
        Patches->SetCanEverAffectNavigation(false);
        Patches->SetGenerateOverlapEvents(false);
        Patches->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Patches->SetCastShadow(false);
        Patches->SetVisibleInRayTracing(false);
        Patches->SetReceivesDecals(false);
        Patches->SetCullDistances(Range-90,Range);
        // A reproducible subset for the fast preset. Instances are shuffled
        // offline, so thinning does not produce obvious bands at the kerbs.
        TArray<FTransform> Transforms;
        const int32 Interval=bReduced?3:1;
        Transforms.Reserve(Counts[I]/Interval+1);
        for(int32 J=0;J<Counts[I];J+=Interval)
        {
            float Q[8];
            FMemory::Memcpy(Q,Data.GetData()+Starts[I]+J*Stride,Stride);
            FQuat R(Q[3],Q[4],Q[5],Q[6]);
            if(!R.IsNormalized()||!FMath::IsFinite(Q[7])||Q[7]<.5f||Q[7]>1.5f) continue;
            R.Normalize();
            Transforms.Emplace(R,FVector(Q[0],Q[1],Q[2]),FVector(Q[7]));
        }
        Patches->AddInstances(Transforms,false,false,false);
        Patches->RegisterComponent();
        Total+=Patches->GetInstanceCount();
    }
    UE_LOG(LogTemp,Display,TEXT("CAMPUS GRASS patches %d range %d cm"),Total,Range);
}
