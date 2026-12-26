#include "SchoolClimate.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "EngineUtils.h"
#include "Components/StaticMeshComponent.h"
#include "Components/AudioComponent.h"
#include "Components/DecalComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "Kismet/GameplayStatics.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
FString Data(const FString& Key)
{
    return FPaths::ProjectContentDir()/TEXT("Climate/Data")/Key;
}
TMap<FString,FString> Pairs(const FString& Name)
{
    TMap<FString,FString> Result;
    FString S;
    if(!FFileHelper::LoadFileToString(S,*Data(Name+TEXT(".json")))) return Result;
    TSharedPtr<FJsonObject> Object;
    auto Reader=TJsonReaderFactory<>::Create(S);
    if(FJsonSerializer::Deserialize(Reader,Object)&&Object.IsValid())
        for (const auto& P:Object->Values) Result.Add(FString(P.Key),P.Value->AsString());
    return Result;
}
UMaterialInstanceDynamic* MakeMaterial(UObject* Outer,const TCHAR* Name)
{
    UMaterialInterface* M=LoadObject<UMaterialInterface>(nullptr,Name);
    return M?UMaterialInstanceDynamic::Create(M,Outer):nullptr;
}
}

TStatId USchoolClimate::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(USchoolClimate,STATGROUP_Tickables);
}

bool USchoolClimate::DoesSupportWorldType(EWorldType::Type Type) const
{
    return Type==EWorldType::Game||Type==EWorldType::PIE||Type==EWorldType::GamePreview;
}

void USchoolClimate::OnWorldBeginPlay(UWorld& W)
{
    Super::OnWorldBeginPlay(W);
    const auto* Cmd=FCommandLine::Get();
    if (IsRunningCommandlet()||FParse::Param(Cmd,TEXT("LSFixed"))) return;
    FString Level=UGameplayStatics::GetCurrentLevelName(&W,true);
    if(Level!=TEXT("Island")&&Level!=TEXT("IslandCloud")&&Level!=TEXT("IslandRain")) return;
    bHintOff=FParse::Param(Cmd,TEXT("LSHideWeather"))||FParse::Param(Cmd,TEXT("RenderOffscreen"));
    bReduced=FParse::Param(Cmd,TEXT("LSLightRainFX"));
    Choice=Level==TEXT("IslandCloud")?1:Level==TEXT("IslandRain")?5:0;
    FString String;
    if(FParse::Value(Cmd,TEXT("LSWeather="),String))
        for(int i=0;i<Modes().Num();i++) if(Modes()[i].Name.Equals(String,ESearchCase::IgnoreCase)) Choice=i;
    if(FParse::Value(Cmd,TEXT("LSClock="),String)) ReadTime(String,Clock);
    float Pace;
    if (FParse::Value(Cmd,TEXT("LSRate="),Pace)) SetRate(Pace);
    SetMode(Choice,true);
    SetAutomatic(FParse::Param(Cmd,TEXT("LSAutoWeather")),true);
    StartTime=Clock; StartSpeed=Speed; StartChoice=Choice; bStartAutomatic=bAutomatic;
    TArray<uint8> Bytes;
    if(FFileHelper::LoadFileToArray(Bytes,*Data(TEXT("Roofs.bin"))) && Bytes.Num()==2048*2048*2)
    {
        Roof.SetNumUninitialized(2048*2048);
        FMemory::Memcpy(Roof.GetData(),Bytes.GetData(),Bytes.Num());
    }
    Gather(W,Level);
    if(!Sun.IsValid()||!Air.IsValid()||!Haze.IsValid()||!Sky.IsValid()||!Valley.IsValid())
    {
        UE_LOG(LogTemp,Warning,TEXT("CAMPUS Missing one or more climate bindings"));
        return;
    }
    SettleMaterials(W);
    bLive=true;
    bReady=true;
    MakeLights();
    MakeLawn();
    if (!FParse::Param(Cmd,TEXT("LSNoCloudShade")) && Sun.IsValid())
    {
        HighCloud=MakeMaterial(this,TEXT("/Game/Climate/M_HighCloud.M_HighCloud"));
        if (HighCloud.IsValid())
        {
            Sun->SetLightFunctionMaterial(HighCloud.Get());
            Sun->SetLightFunctionFadeDistance(93200.f);
            Sun->SetLightFunctionDisabledBrightness(1.f);
        }
        else UE_LOG(LogTemp,Warning,TEXT("CAMPUS missing high cloud material"));
    }
    UE_LOG(LogTemp,Display,TEXT("CAMPUS HIGH CLOUD projected %d"),HighCloud.IsValid()?1:0);
    MoveClouds();
    UpdateSun();
    UpdateLighting(true);
    UE_LOG(LogTemp,Display,TEXT("CAMPUS CLIMATE READY %s lamps %d weather materials %d roofs %d field %d"),
        *Level,Lights.Num(),Wet.Num(),Roof.Num(),LocalSound.Num());
    UE_LOG(LogTemp,Display,TEXT("CAMPUS WINDOWS daylight panels %d"),WindowLights.Num());
    Report();
}

void USchoolClimate::Gather(UWorld& W,const FString& Level)
{
    const auto Ids=Pairs(Level);
    Sky=MakeMaterial(this,TEXT("/Game/Climate/M_Sky.M_Sky"));
    Valley=MakeMaterial(this,TEXT("/Game/Climate/M_Valley.M_Valley"));
    bool SkyFound=false;
    int Hills=0;
    for(TActorIterator<AActor> It(&W);It;++It)
    {
        AActor* Actor=*It;
        const FString* Label=Ids.Find(Actor->GetName());
        if(Label)
        {
            if(*Label==TEXT("Afternoon sun")) Sun=Actor->FindComponentByClass<UDirectionalLightComponent>();
            else if(*Label==TEXT("Diffuse return")) Fill=Actor->FindComponentByClass<UDirectionalLightComponent>();
            else if(*Label==TEXT("Distance haze")) Haze=Actor->FindComponentByClass<UExponentialHeightFogComponent>();
            else if(*Label==TEXT("Sky capture")) Air=Actor->FindComponentByClass<USkyLightComponent>();
            else if(*Label==TEXT("Sichuan cloud deck"))
            {
                auto* Mesh=Actor->FindComponentByClass<UStaticMeshComponent>();
                if(Mesh&&Sky.IsValid()){ Mesh->SetMaterial(0,Sky.Get()); SkyFound=true; }
            }
            else if(Label->StartsWith(TEXT("RainDetail_")) && FCString::Atoi(*Label->Right(2))<12)
            {
                if (auto* Decal=Actor->FindComponentByClass<UDecalComponent>()) Decals.Add(Decal);
            }
            else if(Label->StartsWith(TEXT("Acad_")))
            {
                if(auto* Lamp=Actor->FindComponentByClass<ULightComponent>())
                {
                    const FVector Pos=Lamp->GetComponentLocation();
                    const double Fraction=FMath::Frac(FMath::Abs(FMath::Sin(FMath::FloorToDouble(Pos.X/860.)*11.22+
                        FMath::FloorToDouble(Pos.Y/610.)*5.17+FMath::FloorToDouble(Pos.Z/380.)*2.4)*713.31));
                    if(Label->StartsWith(TEXT("Acad_SoftLight_Window_")))
                        WindowLights.Add(FSchoolLamp{Lamp,Lamp->Intensity,false,0.f});
                    else Lights.Add(FSchoolLamp{Lamp,Lamp->Intensity,false,(float)Fraction});
                }
            }
            else if(Label->StartsWith(TEXT("Campus_")))
            {
                if (auto* Audio=Actor->FindComponentByClass<UAudioComponent>())
                {
                    LocalSound.Add(Audio); SoundLevel.Add(Audio->VolumeMultiplier);
                }
            }
        }
        if (auto* MC=Actor->FindComponentByClass<UStaticMeshComponent>())
            if(MC->GetStaticMesh() && MC->GetStaticMesh()->GetName().StartsWith(TEXT("LS_Hills_")) && Valley.IsValid())
            { MC->SetMaterial(0,Valley.Get()); ++Hills; }
    }
    if(Decals.Num()>0 && !FParse::Param(FCommandLine::Get(),TEXT("LSBaseFinish")))
    {
        GateWater=MakeMaterial(this,TEXT("/Game/Climate/M_GateWater.M_GateWater"));
        if(auto* Water=GateWater.Get())
        {
            for(auto D:Decals) if(auto* C=D.Get()) C->SetDecalMaterial(Water);
            Wet.Add(Water);
        }
        else UE_LOG(LogTemp,Warning,TEXT("CAMPUS wet approach material missing"));
    }
    if(Air.IsValid()) Air->SetMobility(EComponentMobility::Movable);
    if(Haze.IsValid()) Haze->SetMobility(EComponentMobility::Movable);
    UE_LOG(LogTemp,Display,TEXT("CAMPUS BIND sky %d ridges %d sun %d fill %d air %d haze %d decals %d"),
        SkyFound,Hills,Sun.IsValid(),Fill.IsValid(),Air.IsValid(),Haze.IsValid(),Decals.Num());
}

void USchoolClimate::SettleMaterials(UWorld& W)
{
    const auto Library=Pairs(TEXT("Patina"));
    TMap<FString,UMaterialInterface*> Replacement;
    TMap<UMaterialInterface*,UMaterialInstanceDynamic*> Cast;
    int32 Replaced=0,PaneSlots=0,OpaqueSlots=0,Dials=0,Outcrops=0,Ventilated=0,Drapes=0;
    UMaterialInstanceDynamic* Retaining=nullptr;
    UMaterialInstanceDynamic* Meadow=nullptr;
    int32 StoneSlots=0,GrassSlots=0;
    UMaterialInstanceDynamic* Athletic[3]={};
    int FieldSlots[3]={};
    static const TSet<FString> Masonry={
        TEXT("M_Acad_Lime"), TEXT("M_Acad_Tile"), TEXT("M_Acad_ShortBrick"),
        TEXT("M_Acad_SmallTile"), TEXT("M_Acad_Slab"), TEXT("M_Acad_FlatRoof"), TEXT("M_Acad_Evergreen")};
    // Use climate overrides only on the retained exterior copies. Academy
    // stone and the OldTown originals have independent shading contracts.
    static const TSet<FString> Historic={
        TEXT("M_Fine"),TEXT("M_Granite"),TEXT("M_HD_Court"),TEXT("M_HD_Cladding"),
        TEXT("M_HD_Stairs"),TEXT("M_HD_Skirting")};
    TSet<FString> Synced;
    int32 HistoricSlots=0;
    const bool bEnhance=!FParse::Param(FCommandLine::Get(),TEXT("LSBaseFinish"));
    if(bEnhance)
    {
        ClearGlass=MakeMaterial(this,TEXT("/Game/Climate/M_Casement.M_Casement"));
        ClosedWindow=MakeMaterial(this,TEXT("/Game/Climate/M_Window.M_Window"));
    }
    for(TActorIterator<AActor> It(&W);It;++It)
    {
        TInlineComponentArray<UStaticMeshComponent*> Parts;
        It->GetComponents(Parts);
        for(UStaticMeshComponent* Mesh:Parts)
        {
            UStaticMesh* Asset=Mesh->GetStaticMesh();
            if(!Asset) continue;
            bool bAcademy=Asset->GetPackage()->GetName().StartsWith(TEXT("/Game/Campus/Academy/"));
            int32 Count=Mesh->GetNumMaterials();
            for(int32 Slot=0;Slot<Count;Slot++)
            {
                auto* M=Mesh->GetMaterial(Slot);
                if(!M) continue;
                FString Name=M->GetName();
                if (bEnhance && bAcademy && Name==TEXT("M_Leaf") && Asset->GetName().StartsWith(TEXT("LS_SWG_Grass")))
                {
                    if (!Meadow)
                    {
                        Meadow=MakeMaterial(this,TEXT("/Game/Climate/M_Sward.M_Sward"));
                        if(Meadow) Wet.Add(Meadow);
                    }
                    if(Meadow)
                    {
                        Mesh->SetMaterial(Slot,Meadow);
                        ++GrassSlots; continue;
                    }
                }
                if (bEnhance && !bAcademy)
                {
                    if (Name==TEXT("M_Roof") && Asset->GetName()==TEXT("LS_Island"))
                    {
                        if(!Retaining)
                        {
                            Retaining=MakeMaterial(this,TEXT("/Game/Climate/M_SiteWall.M_SiteWall"));
                            if(Retaining) Wet.Add(Retaining);
                        }
                        if(Retaining)
                        {
                            Mesh->SetMaterial(Slot,Retaining);
                            ++StoneSlots; continue;
                        }
                    }
                    const bool OnCourts=Asset->GetName()==TEXT("LS_04_Courts");
                    const int Pitch=Name==TEXT("M_Stand_Rubber")?0:Name==TEXT("M_Pitch")?1:
                        (OnCourts&&(Name==TEXT("M_Campus_Grain")||Name==TEXT("MI_AfterRain_Grain")))?2:-1;
                    if(Pitch>=0)
                    {
                        static const TCHAR* const Paths[]={
                          TEXT("/Game/Climate/M_PlayTrack.M_PlayTrack"),
                          TEXT("/Game/Climate/M_PlayPitch.M_PlayPitch"),
                          TEXT("/Game/Climate/M_PlayCourts.M_PlayCourts")};
                        if(!Athletic[Pitch])
                        {
                            Athletic[Pitch]=MakeMaterial(this,Paths[Pitch]);
                            if(Athletic[Pitch]) Wet.Add(Athletic[Pitch]);
                        }
                        if(Athletic[Pitch])
                        {
                            Mesh->SetMaterial(Slot,Athletic[Pitch]);
                            ++FieldSlots[Pitch]; continue;
                        }
                    }
                }
                const bool bPlant=Name==TEXT("M_Turf")||Name==TEXT("M_Leaf")||Name==TEXT("M_Bark");
                bool bHistoric=false;
                if (bEnhance && (!bAcademy || bPlant))
                    if (const auto* NewName=Library.Find(M->GetPathName()))
                    {
                        if (!Replacement.Contains(*NewName))
                            Replacement.Add(*NewName,LoadObject<UMaterialInterface>(nullptr,**NewName));
                        if (auto* Improved=Replacement.FindRef(*NewName))
                        {
                            M=Improved; Mesh->SetMaterial(Slot,M); Replaced++;
                            bHistoric=Historic.Contains(Name);
                            if(bHistoric)
                            {
                                Synced.Add(Name);
                                ++HistoricSlots;
                            }
                        }
                    }
                if(bEnhance&&bAcademy&&Name==TEXT("M_Granite")&&Asset->GetName()==TEXT("LS_Cliff_Escarps"))
                    if(auto* Stone=MakeMaterial(this,TEXT("/Game/Climate/M_Escarpment.M_Escarpment")))
                    {
                        Mesh->SetMaterial(Slot,Stone); Wet.Add(Stone);
                        ++Outcrops; continue;
                    }
                if(Name==TEXT("M_Pane")&&ClearGlass.IsValid())
                {
                    Mesh->SetMaterial(Slot,ClearGlass.Get()); PaneSlots++; continue;
                }
                if(!bAcademy&&Name==TEXT("M_Glass")&&ClosedWindow.IsValid())
                {
                    Mesh->SetMaterial(Slot,ClosedWindow.Get()); OpaqueSlots++; continue;
                }
                if(bAcademy&&Name==TEXT("M_Acad_Rotor"))
                {
                    const FVector P=Mesh->GetComponentLocation();
                    const int Zone=FMath::Abs(FMath::RoundToInt(P.X/753.+P.Y/377.+P.Z/385.))%3;
                    if(!Rotors[Zone].IsValid()) Rotors[Zone]=UMaterialInstanceDynamic::Create(M,this);
                    Mesh->SetMaterial(Slot,Rotors[Zone].Get());
                    FanRooms.Add(Mesh->GetComponentTransform());
                    Ventilated++; continue;
                }
                if(bAcademy&&Name==TEXT("M_Acad_Drape"))
                {
                    if(!Drape.IsValid()) Drape=UMaterialInstanceDynamic::Create(M,this);
                    Mesh->SetMaterial(Slot,Drape.Get());
                    Drapes++; continue;
                }
                if(bAcademy&&Name==TEXT("M_Acad_ModelClock0"))
                {
                    if (!ClockFace.IsValid()) ClockFace=UMaterialInstanceDynamic::Create(M,this);
                    Mesh->SetMaterial(Slot,ClockFace.Get());
                    Dials++; continue;
                }
                bool bRain=bHistoric||Name.StartsWith(TEXT("M_Campus_"))||Name.StartsWith(TEXT("MI_AfterRain_"))||Masonry.Contains(Name)
                    ||(bAcademy && Name.StartsWith(TEXT("M_Acad_North")))
                    ||(bEnhance && Name==TEXT("M_Turf"));
                bool bLight=Name==TEXT("M_Acad_Light");
                if (!(bRain||bLight)) continue;
                auto*& MID=Cast.FindOrAdd(M);
                if(!MID)
                {
                    MID=UMaterialInstanceDynamic::Create(M,this);
                    if(bRain) Wet.Add(MID);
                    if(bLight) Lamps.Add(MID);
                }
                Mesh->SetMaterial(Slot,MID);
                if(bHistoric && Name==TEXT("M_Fine")) GateRoad=MID;
            }
        }
    }
    UE_LOG(LogTemp,Display,TEXT("CAMPUS APPROACH families %d slots %d road %d margins %d"),
        Synced.Num(),HistoricSlots,GateRoad.IsValid(),GateWater.IsValid()?Decals.Num():0);
    UE_LOG(LogTemp,Display,TEXT("CAMPUS GROUND ledge %d meadow %d"),StoneSlots,GrassSlots);
    UE_LOG(LogTemp,Display,TEXT("CAMPUS SPORTS track %d pitch %d courts %d"),FieldSlots[0],FieldSlots[1],FieldSlots[2]);
    UE_LOG(LogTemp,Display,TEXT("CAMPUS MOTION %d fan sets %d loose curtain slots"),Ventilated,Drapes);
    UE_LOG(LogTemp,Display,TEXT("CAMPUS DETAIL panes %d opaque %d clock slots %d escarpments %d"),PaneSlots,OpaqueSlots,Dials,Outcrops);
    UpdateClocks();
    UE_LOG(LogTemp,Display,TEXT("CAMPUS FINISH %d replacement slots %d surfaces %d lamps"),Replaced,Replacement.Num(),Lamps.Num());
}

void USchoolClimate::Tick(float Dt)
{
    if (!bLive||!GetWorld()||Dt<=0.f) return;
    if (GetWorld()->IsPaused()) return;
    APlayerController* PC=GetWorld()->GetFirstPlayerController();
    if(!PC||!PC->IsLocalController()) return;
    if(!Panel.IsValid()) MountUI();
    if(!Drops.IsValid() && Effects.IsValid()) MakeRain();
    double Before=Elapsed;
    Elapsed+=Dt;
    if(!bHintOff && Before<7.22 && Elapsed>=7.22) Announce(6.f);
    Hint=FMath::Max(0.f,Hint-Dt);
    Input(PC);
    if (Speed>0.)
    {
        Clock=FMath::Fmod(Clock+Dt*Speed,86400.);
        FollowClock();
    }
    UpdateClocks();
    if (WeatherT<1.f)
    {
        WeatherT=FMath::Min(1.f,WeatherT+Dt/3.9f);
        const float U=FMath::SmoothStep(0.f,1.f,WeatherT);
        const float PrevWet=Current.B;
        Current=FMath::Lerp(From,Target,U);
        Current.B=PrevWet;
        if (WeatherT==1.f) bDirty=true;
    }
    if (Current.B!=Target.B)
    {
        float RateOfChange=Current.B<Target.B?.19f:.046f;
        Current.B=FMath::FInterpConstantTo(Current.B,Target.B,Dt,RateOfChange);
        if(Current.B==Target.B) bDirty=true;
    }
    // Elapsed * current speed would reverse rain while a long-lived scene
    // lightens after a storm. Use real seconds, including when the clock pauses.
    RainTravelCm+=double(Dt)*RainSpeedCm();
    CloudMotion.Advance(Dt,Current.G);
    MoveClouds();
    SunWait-=Dt;LightWait-=Dt; AudioWait-=Dt;
    if (bDirty||SunWait<=0.f)
    {
        UpdateSun();
        SunWait=WeatherT<1.f||Speed>60.? .06f : Speed>0.?.25f:.18f;
    }
    if(bDirty||LightWait<=0.f)
    {
        UpdateLighting(bDirty);
        LightWait=.196f;
    }
    UpdateWater();
    bDirty=false;
    FVector Eye;
    FRotator Look;
    PC->GetPlayerViewPoint(Eye,Look);
    const float RoofHeight=Cover(Eye.X,Eye.Y);
    const float CoverAmount=RoofHeight>Eye.Z+21.?1.f:0.f;
    Shelter=FMath::FInterpTo(Shelter,CoverAmount,Dt,4.78f);
    Ventilate(Dt);
    DrawRain(Eye,Look.Vector(),Dt);
    if(AudioWait<=0.f)
    {
        Sounds(Eye,.142f-AudioWait);
        AudioWait=.142f;
    }
}

void USchoolClimate::Ventilate(float Dt)
{
    // Fan motors are tied to real seconds, independent of the celestial clock.
    // Integrate angular velocity rather than multiplying the clock by speed:
    // a weather change or a time jump may spin down, never snap an angle.
    const float H=float(Clock/3600.);
    const float Open=FMath::SmoothStep(6.21f,7.29f,H)*(1.f-FMath::SmoothStep(21.08f,22.31f,H));
    const float TargetSpeed=Open*(.63f+.37f*Solar.Day)*(.997f-.372f*Current.G);
    FanSpeed=FMath::FInterpConstantTo(FanSpeed,TargetSpeed,Dt,.495f);
    if(FanSpeed<=0.f)return;
    constexpr double Speeds[3][4]={{5.38,4.69,5.23,4.96},{4.93,0.,4.71,5.53},{5.64,5.27,4.58,4.97}};
    for(int Zone=0;Zone<3;++Zone)
        if(auto* Motor=Rotors[Zone].Get())
        {
            double* A=RotorPhase[Zone];
            for(int I=0;I<4;++I)
                A[I]=FMath::Fmod(A[I]+double(Dt)*FanSpeed*Speeds[Zone][I],2.*UE_DOUBLE_PI);
            Motor->SetVectorParameterValue(TEXT("Angles"),FLinearColor(A[0],A[1],A[2],1.f));
            Motor->SetScalarParameterValue(TEXT("LastAngle"),float(A[3]));
        }
}

void USchoolClimate::UpdateClocks()
{
    int32 Second=FMath::FloorToInt(Clock);
    if(!ClockFace.IsValid()||Second==DialTime) return;
    DialTime=Second;
    // One shared instance for all the classrooms. The hour and minute hands
    // have continuous angular positions, the red second hand ticks.
    auto Hand=[&](int32 Cycle){return float(2.*UE_DOUBLE_PI*(Second%Cycle)/Cycle);};
    ClockFace->SetVectorParameterValue(TEXT("ClockHands"),FLinearColor(Hand(43200),Hand(3600),Hand(60),1.f));
}

void USchoolClimate::Sounds(const FVector& Eye, float Dt)
{
    // One quiet stereo bed. Room-local bounds keep a motor upstairs from
    // being audible through the floor. Adjacent rooms never stack in gain.
    if(auto* Fan=FanLoop.Get())
    {
        float Nearest=0.f;
        if(FanSpeed>.001f && Shelter>.005f)
            for (const FTransform& Room:FanRooms)
            {
                const double Below=Room.GetLocation().Z-Eye.Z;
                if(Below<=0. || Below>=368. || FVector::DistSquared2D(Room.GetLocation(),Eye)>590000.) continue;
                const FVector P=Room.InverseTransformPositionNoScale(Eye);
                const float RoomX=1.f-FMath::SmoothStep(269.f,533.f,float(FMath::Abs(P.X)));
                const float RoomY=1.f-FMath::SmoothStep(196.f,439.f,float(FMath::Abs(P.Y)));
                const float Floor=1.f-FMath::SmoothStep(270.f,368.f,float(Below));
                Nearest=FMath::Max(Nearest,RoomX*RoomY*Floor*FMath::SmoothStep(0.f,38.f,float(Below)));
            }
        FanGain=FMath::Lerp(FanGain,.209f*Nearest*Shelter*FanSpeed,1.f-FMath::Exp(-5.6f*Dt));
        Fan->SetVolumeMultiplier(FanGain<.0001f?0.f:FanGain);
        Fan->SetPitchMultiplier(.78f+.22f*FanSpeed);
    }
    float DayPresence=FMath::Lerp(1.f,.09f,Solar.Night)*(1.f-.96f*Current.G);
    for (int32 K=0;K<LocalSound.Num();K++) if(auto* Comp=LocalSound[K].Get())
        Comp->SetVolumeMultiplier(SoundLevel[K]*DayPresence*(1.f-.61f*Shelter));
    if (auto* Loop=RainLoop.Get())
    {
        const float R=Current.G;
        Loop->SetVolumeMultiplier((.46f*R+1.86f*R*R)*(1.f-.56f*Shelter));
        Loop->SetPitchMultiplier(.839f+.288f*R);
        // These UE setters update the live audio thread only. Keep the
        // component in sync in case it is virtualized or restarted.
        Loop->bEnableLowPassFilter=true;
        Loop->LowPassFilterFrequency=FMath::Lerp(17400.f,1780.f,Shelter);
        Loop->SetLowPassFilterEnabled(true);
        Loop->SetLowPassFilterFrequency(Loop->LowPassFilterFrequency);
    }
}
