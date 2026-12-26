#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "CloudMotion.h"
#include "SchoolClimate.generated.h"

class USkyLightComponent;
class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UMaterialInstanceDynamic;
class UAudioComponent;
class ULightComponent;
class UDecalComponent;
class UProceduralMeshComponent;
class USoundBase;
class SCampusTime;
class UMaterialInterface;
class APlayerController;

struct FSchoolLamp
{
    TWeakObjectPtr<ULightComponent> Light;
    float Base = 0.f;
    bool bStreet = false;
    float Threshold = .4f;
};

struct FSunAtCampus
{
    FVector Direction = FVector(.76,-.27,.62);
    float Day = 1.f;
    float Dusk = 0.f;
    float Night = 0.f;
    float Elevation = 0.f;
    float Power = 1.f;
};

struct FCampusWeather
{
    FString Name;
    FString Label;
    float Cloud, Rain, Water, Mist;
    FLinearColor Colour() const { return FLinearColor(Cloud,Rain,Water,Mist); }
};

UCLASS()
class USchoolClimate final : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void Deinitialize() override;
    virtual void Tick(float Dt) override;
    virtual TStatId GetStatId() const override;
    virtual bool IsTickable() const override { return bLive && Super::IsTickable(); }

    static const TArray<FCampusWeather>& Modes();
    static const TArray<float>& Rates();
    static FSunAtCampus SunAt(double ClockSeconds);
    static bool ReadTime(const FString& S, double& Seconds);
    static FString ClockText(double Seconds);
    void SetTime(double Value, bool bSnap=false);
    void SetMode(int32 Value, bool bSnap=false);
    void SetRate(double Value);
    void SetAutomatic(bool bEnable, bool bSnap=false);
    bool IsAutomatic() const { return bAutomatic; }
    FString NextWeather() const;
    void PlayPause();
    void TogglePanel();
    void ClosePanel(bool bCancel=false);
    void Step(float Minutes);
    void ResetDay();
    void Announce(float Duration=2.4f);
    void Report() const;
    bool PanelUp() const { return bOpen; }
    bool HintActive() const { return Hint>0.f; }
    float HintAlpha() const { return FMath::Clamp(Hint*2.4f,0.f,1.f); }
    bool IsRunning() const { return bLive; }
    double TimeOfDay() const { return Clock; }
    double Rate() const { return Speed; }
    int32 Mode() const { return Choice; }
    float Wetness() const { return Current.B; }
    void Command(const TArray<FString>& Args);
private:
    void Gather(UWorld& W,const FString& Level);
    void AimWeather(int32 Value,bool bSnap);
    void FollowClock(bool bSnap=false);
    void UpdateSun();
    void UpdateLighting(bool bNow);
    void UpdateWater();
    void SetSky();
    void MoveClouds();
    void UpdateClocks();
    void Ventilate(float Delta);
    void MountUI();
    void ProbePanel(const FString& StepName);
    void Input(APlayerController* PC);
    void MakeRain();
    void DrawRain(const FVector& Position, const FVector& EyeDirection,float Dt);
    float Cover(double X,double Y) const;
    void Sounds(const FVector& Eye, float Dt);
    void MakeLights();
    void MakeLawn();
    void SettleMaterials(UWorld& W);

    bool bLive=false, bOpen=false, bHintOff=false, bReady=false, bDirty=true;
    bool bDryDecals=true, bReduced=false;
    bool bAutomatic=false, bStartAutomatic=false, bOldAutomatic=false;
    int32 Choice=0, StartChoice=0, PreviousChoice=0;
    double Clock=35100., Speed=30., ResumeSpeed=30., OldClock=0., OldSpeed=0., OldResume=30.;
    double StartTime=35100., StartSpeed=30., Elapsed=0.;
    // Integrate only the term common to every drop; no per-drop lifetime array.
    double RainTravelCm=0.;
    FCampusCloudMotion CloudMotion;
    double RainSpeedCm() const { return 455.+273.*double(Current.G); }
    float Hint=0.f, LightWait=0.f, SunWait=0.f, AudioWait=0.f, LastLamp=-10.f, Shelter=0.f;
    float WeatherT=1.f;
    int32 VisibleRain=0, Splashes=0;
    FLinearColor Current=FLinearColor::Black, From=FLinearColor::Black, Target=FLinearColor::Black;
    FSunAtCampus Solar;
    TArray<int16> Roof;
    TSharedPtr<SCampusTime> Panel;
    TArray<FSchoolLamp> Lights;
    TArray<FSchoolLamp> WindowLights;
    float LastWindowPower=-10.f;
    float AppliedRain=-1.f, AppliedWetness=-1.f;
    TArray<TWeakObjectPtr<UDecalComponent>> Decals;
    TArray<TWeakObjectPtr<UAudioComponent>> LocalSound;
    TArray<float> SoundLevel;
    TArray<TWeakObjectPtr<UMaterialInstanceDynamic>> Wet;
    TArray<TWeakObjectPtr<UMaterialInstanceDynamic>> Lamps;
    TWeakObjectPtr<UMaterialInstanceDynamic> Rotors[3],Drape;
    TWeakObjectPtr<UMaterialInstanceDynamic> GateRoad,GateWater;
    double RotorPhase[3][4]={};
    float FanSpeed=0.f;
    TWeakObjectPtr<UDirectionalLightComponent> Sun,Fill;
    TWeakObjectPtr<USkyLightComponent> Air;
    TWeakObjectPtr<UExponentialHeightFogComponent> Haze;
    TWeakObjectPtr<UMaterialInstanceDynamic> Sky,Valley,HighCloud,ClockFace,ClearGlass,ClosedWindow,LensGlow;
    int32 DialTime=-1;
    uint32 PreviousKeys=0;
    TWeakObjectPtr<UAudioComponent> RainLoop, FanLoop;
    TArray<FTransform> FanRooms;
    float FanGain=0.f;
    TWeakObjectPtr<AActor> Effects;
    TWeakObjectPtr<UProceduralMeshComponent> Drops,Impacts,Emitters;
};
