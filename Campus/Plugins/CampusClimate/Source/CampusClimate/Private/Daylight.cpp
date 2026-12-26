#include "SchoolClimate.h"
#include "Misc/Parse.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Components/AudioComponent.h"
#include "Components/DecalComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

const TArray<FCampusWeather>& USchoolClimate::Modes()
{
    static const TArray<FCampusWeather> List = {
        {TEXT("Sun"),TEXT("晴天"),.022f,0.f,0.f,0.f},
        {TEXT("Cloud"),TEXT("阴天"),.958f,0.f,0.f,.39f},
        {TEXT("Drizzle"),TEXT("小雨"),.821f,.247f,.568f,.54f},
        {TEXT("Rain"),TEXT("雨天"),.938f,.609f,.911f,.71f},
        {TEXT("Storm"),TEXT("暴雨"),1.f,1.f,1.f,1.f},
        {TEXT("AfterRain"),TEXT("雨后"),.462f,0.f,1.f,.254f}
    };
    return List;
}

const TArray<float>& USchoolClimate::Rates()
{
    static const TArray<float> Multipliers={0.f,1.f,30.f,120.f,600.f};
    return Multipliers;
}

bool USchoolClimate::ReadTime(const FString& Text, double& Seconds)
{
    FString H,M;
    if (!Text.Split(TEXT(":"),&H,&M)) return false;
    if (H.Len()<1||H.Len()>2||M.Len()!=2) return false;
    for (auto Ch:H+M) if (!FChar::IsDigit(Ch)) return false;
    int32 Hours=FCString::Atoi(*H), Minutes=FCString::Atoi(*M);
    if (Hours>23 || Minutes>59) return false;
    Seconds=Hours*3600.+Minutes*60.;
    return true;
}

FString USchoolClimate::ClockText(double Seconds)
{
    const int32 Total=FMath::FloorToInt(Seconds/60.)%1440;
    return FString::Printf(TEXT("%02d:%02d"),Total/60,Total%60);
}

// Local civil time UTC+8, Linshui. Late May solar declination and equation
// of time, rotated into the survey frame. UE local Y points south.
FSunAtCampus USchoolClimate::SunAt(double Seconds)
{
    constexpr double Lat=30.32877*UE_DOUBLE_PI/180.;
    constexpr double Rot=17.2*UE_DOUBLE_PI/180.;
    constexpr double Decl=20.03*UE_DOUBLE_PI/180.;
    const double HA=(Seconds/240.-180.+(106.92797-120.)+3.35/4.)*UE_DOUBLE_PI/180.;
    const double East=-cos(Decl)*sin(HA);
    const double North=cos(Lat)*sin(Decl)-sin(Lat)*cos(Decl)*cos(HA);
    const double Up=sin(Lat)*sin(Decl)+cos(Lat)*cos(Decl)*cos(HA);
    FSunAtCampus S;
    S.Direction=FVector(cos(Rot)*East+sin(Rot)*North,sin(Rot)*East-cos(Rot)*North,Up).GetSafeNormal();
    S.Elevation=float(asin(FMath::Clamp(Up,-1.,1.))*180./UE_DOUBLE_PI);
    S.Day=FMath::SmoothStep(-6.f,15.f,S.Elevation);
    S.Night=1.f-FMath::SmoothStep(-10.4f,-2.2f,S.Elevation);
    S.Dusk=1.f-FMath::SmoothStep(1.48f,17.6f,S.Elevation);
    S.Power=FMath::SmoothStep(-1.8f,3.9f,S.Elevation)*(.326f+.742f*FMath::SmoothStep(1.f,46.f,S.Elevation));
    return S;
}

void USchoolClimate::SetTime(double Value,bool bSnap)
{
    if (!FMath::IsFinite(Value)) return;
    Clock=FMath::Fmod(Value,86400.);
    if (Clock<0.) Clock+=86400.;
    FollowClock(bSnap);
    bDirty=true;
    if (bSnap && bReady) { UpdateSun(); UpdateLighting(true); }
}

void USchoolClimate::Step(float Minutes)
{
    SetTime(Clock+Minutes*60.);
    Announce();
}

namespace
{
    // One opt-in early-summer day in local civil time. The final clear
    // spell crosses midnight. No additional transition occurs at 00:00.
    struct FCampusFront { int32 Minute; int32 Mode; };
    constexpr FCampusFront Fronts[]={
        {11*60,1}, {13*60,2}, {13*60+45,3}, {14*60+30,4}, {15*60+30,3},
        {16*60+30,5}, {18*60+15,0}
    };
    constexpr int32 FrontCount=UE_ARRAY_COUNT(Fronts);
    int32 FollowingFront(double Seconds)
    {
        int32 I=0;
        while (I<FrontCount && Seconds>=60.*Fronts[I].Minute) ++I;
        return I;
    }
}

void USchoolClimate::FollowClock(bool bSnap)
{
    if(!bAutomatic) return;
    const int32 I=FollowingFront(Clock);
    const int32 Next=Fronts[I>0 ? I-1 : FrontCount-1].Mode;
    if(Choice!=Next || bSnap) AimWeather(Next,bSnap);
}

void USchoolClimate::SetAutomatic(bool bEnable, bool bSnap)
{
    bAutomatic=bEnable;
    FollowClock(bSnap);
}

FString USchoolClimate::NextWeather() const
{
    const int32 I=FollowingFront(Clock);
    const bool Tomorrow=I==FrontCount;
    const FCampusFront& F=Fronts[Tomorrow ? 0 : I];
    return FString::Printf(TEXT("%s %s  %s"), Tomorrow?TEXT("明日"):TEXT("稍后"),
        *ClockText(60.*F.Minute), *Modes()[F.Mode].Label);
}

void USchoolClimate::SetMode(int32 Value,bool bSnap)
{
    // Picking one of the six modes always gives control back to the user.
    bAutomatic=false;
    AimWeather(Value,bSnap);
}

void USchoolClimate::AimWeather(int32 Value,bool bSnap)
{
    Choice=(Value%Modes().Num()+Modes().Num())%Modes().Num();
    From=Current;
    Target=Modes()[Choice].Colour();
    WeatherT=bSnap?1.f:0.f;
    if (bSnap)
    {
        Current=Target;
        // Explicit camera cuts must reproduce the same seeded steady-state image.
        RainTravelCm=Elapsed*RainSpeedCm();
    }
    bDirty=true;
    if (bSnap && bReady){ UpdateSun(); UpdateLighting(true); }
}

void USchoolClimate::SetRate(double Value)
{
    if(!FMath::IsFinite(Value)) return;
    Speed=FMath::Clamp(Value,0.,3600.);
    if(Speed>0.) ResumeSpeed=Speed;
}

void USchoolClimate::PlayPause()
{
    SetRate(Speed>0.?0.:ResumeSpeed);
    Announce();
}

void USchoolClimate::ResetDay()
{
    SetMode(StartChoice); SetTime(StartTime); SetRate(StartSpeed);
    SetAutomatic(bStartAutomatic); Announce();
}

void USchoolClimate::Announce(float Duration)
{
    if (!bHintOff && !bOpen) Hint=Duration;
}

void USchoolClimate::Report() const
{
    UE_LOG(LogTemp,Display,TEXT("CAMPUS CLOCK %s rate %.2f weather %s cloud %.3f rain %.3f wet %.3f altitude %.3f night %.3f shelter %.2f drops %d splashes %d panel %d"),
        *ClockText(Clock),Speed,*Modes()[Choice].Name,Current.R,Current.G,Current.B,Solar.Elevation,
        Solar.Night,Shelter,VisibleRain,Splashes,bOpen?1:0);
    UE_LOG(LogTemp,Display,TEXT("CAMPUS RAIN FLOW elapsed %.6f travel %.6f speed %.4f"),
        Elapsed,RainTravelCm,RainSpeedCm());
    UE_LOG(LogTemp,Display,TEXT("CAMPUS WIND path %.8f angle %.11f"),CloudMotion.Travel,CloudMotion.Bearing);
    if(GateRoad.IsValid() && GateWater.IsValid())
    {
        int32 Visible=0;
        for (auto D:Decals) if(auto* C=D.Get())
            if(C->IsVisible() && C->GetDecalMaterial()==GateWater.Get()) ++Visible;
        UE_LOG(LogTemp,Display,TEXT("CAMPUS GATE road %.6f margin %.6f rain %.6f mapped %d"),
            GateRoad->K2_GetScalarParameterValue(TEXT("RetainedRain")),
            GateWater->K2_GetScalarParameterValue(TEXT("RetainedRain")),
            GateRoad->K2_GetScalarParameterValue(TEXT("RainAmount")),Visible);
    }
    UE_LOG(LogTemp,Display,TEXT("CAMPUS AUTO %d"),bAutomatic?1:0);
    UE_LOG(LogTemp,Display,TEXT("CAMPUS WINDOW RETURN count %d power %.5f rotor %.5f"),WindowLights.Num(),LastWindowPower,FanSpeed);
    if(auto* Fan=FanLoop.Get())UE_LOG(LogTemp,Display,TEXT("CAMPUS FAN AUDIO playing %d gain %.5f speed %.3f rooms %d"),
        Fan->IsPlaying()?1:0,Fan->VolumeMultiplier,FanSpeed,FanRooms.Num());
    if(auto* Loop=RainLoop.Get())UE_LOG(LogTemp,Display,TEXT("CAMPUS AUDIO playing %d rain %.4f pitch %.3f filter %.0f"),
        Loop->IsPlaying()?1:0,Loop->VolumeMultiplier,Loop->PitchMultiplier,Loop->LowPassFilterFrequency);
}

void USchoolClimate::Command(const TArray<FString>& Args)
{
    if (!bLive) return;
    const bool Snap=Args.Contains(TEXT("snap"));
    for(const auto& Arg:Args)
    {
        double When;
        if (ReadTime(Arg,When)) SetTime(When,Snap);
        else if (Arg.StartsWith(TEXT("rate="))) SetRate(FCString::Atod(*Arg.Mid(5)));
        else if (Arg==TEXT("pause")) PlayPause();
        else if (Arg==TEXT("panel")) TogglePanel();
        else if (Arg.StartsWith(TEXT("probe="))) ProbePanel(Arg.Mid(6));
        else if (Arg==TEXT("reset")) ResetDay();
        else if (Arg==TEXT("auto")) SetAutomatic(true,Snap);
        else if (Arg==TEXT("manual")) SetAutomatic(false);
        else if (Arg==TEXT("next")) SetMode(Choice+1,Snap);
        else if (Arg==TEXT("hide")) { Hint=0; bHintOff=true; }
        else if (Arg==TEXT("hint")) { bHintOff=false; Announce(5.f); }
        else for(int i=0;i<Modes().Num();++i)
            if (Arg.Equals(Modes()[i].Name,ESearchCase::IgnoreCase)) SetMode(i,Snap);
    }
    Report();
}

static FAutoConsoleCommandWithWorldAndArgs WeatherControl(
    TEXT("Campus.Sky"), TEXT("Campus.Sky [HH:MM] [Sun|Cloud|Drizzle|Rain|Storm|AfterRain] [auto|manual] [rate=30] [snap] [panel]"),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args,UWorld* World){
        if (World) if (auto* Controller=World->GetSubsystem<USchoolClimate>()) Controller->Command(Args);
    }));
