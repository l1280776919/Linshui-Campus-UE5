// Free, deterministic shots from survey coordinates in the running world.
// No changes to the player pawn, spawn points, collisions or map packages.
#include "SchoolClimate.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Char.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "Engine/Engine.h"

namespace
{
void SetCampusView(const TArray<FString>& Input,UWorld* World)
{
    if (!World||!World->IsGameWorld())return;
    auto* PC=World->GetFirstPlayerController();
    if(!PC||!PC->IsLocalController())return;
    ACameraActor* Camera=Cast<ACameraActor>(PC->GetViewTarget());
    if(Camera && !Camera->Tags.Contains(TEXT("LS_SurveyCamera")))Camera=nullptr;
    if(Input.Num()==0 || Input[0].Equals(TEXT("walk"),ESearchCase::IgnoreCase))
    {
        if(Camera && PC->GetPawn())
        {
            if(PC->PlayerCameraManager)
            {
                if(Camera->Tags.Num()>=2)
                    PC->PlayerCameraManager->SetFOV(FCString::Atof(*Camera->Tags.Last().ToString()));
                else PC->PlayerCameraManager->UnlockFOV();
            }
            PC->SetViewTarget(PC->GetPawn());
            PC->SetIgnoreLookInput(false);
            PC->SetIgnoreMoveInput(false);
            Camera->Destroy();
        }
        return;
    }
    if(Input.Num()<6)return;
    double Values[6]={};
    for (int32 i=0;i<6;i++)
        if(!LexTryParseString(Values[i],*Input[i])||!FMath::IsFinite(Values[i]))return;
    FVector Pos(Values[0]*100.,-Values[1]*100.,Values[2]*100.);
    FRotator Angle(Values[3],Values[4],0.);
    if(!Camera)
    {
        FActorSpawnParameters Spawn;
        Spawn.ObjectFlags|=RF_Transient;
        Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Camera=World->SpawnActor<ACameraActor>(Pos,Angle,Spawn);
        if(!Camera)return;
        Camera->Tags.Add(TEXT("LS_SurveyCamera"));
        if(PC->PlayerCameraManager)
            Camera->Tags.Add(FName(*FString::SanitizeFloat(PC->PlayerCameraManager->GetFOVAngle())));
        Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
        Camera->GetCameraComponent()->PostProcessBlendWeight=0.f;
        PC->SetViewTarget(Camera);
        PC->SetIgnoreMoveInput(true);
        PC->SetIgnoreLookInput(true);
    }
    Camera->SetActorLocationAndRotation(Pos,Angle);
    Camera->GetCameraComponent()->SetFieldOfView(float(FMath::Clamp(Values[5],5.,135.)));
    // The regular campus HUD locks the player's FOV when restoring settings.
    if(PC->PlayerCameraManager)PC->PlayerCameraManager->SetFOV(Camera->GetCameraComponent()->FieldOfView);
    const bool bCut=Input.Num()==6||Input[6]!=TEXT("track");
    if(bCut && PC->PlayerCameraManager)PC->PlayerCameraManager->SetGameCameraCutThisFrame();
    if(bCut) UE_LOG(LogTemp,Display,TEXT("CAMPUS LENS %s %s %.2f"),*Pos.ToString(),*Angle.ToString(),Values[5]);
}
FAutoConsoleCommandWithWorldAndArgs LensCmd(TEXT("Campus.View"),
    TEXT("Campus.View x y z pitch yaw hFov [track], in survey metres. Campus.View walk restores the player."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SetCampusView));

#if WITH_EDITOR
// A short, deterministic camera run from a host-generated exposure sheet.
// It is available in offscreen game checks only. No console commands are
// read from disk, and each output path is made locally from numeric indices.
struct FExposureSheet
{
    TWeakObjectPtr<UWorld> Game;
    FString Path;
    FDelegateHandle Listener;
    TArray<FString> Sheet;
    int32 Step=0;
    int32 Shutter=0;
    void Stop()
    {
        if(Listener.IsValid())
        {
            FWorldDelegates::OnWorldPreActorTick.Remove(Listener);
            Listener.Reset();
        }
        Game.Reset(); Sheet.Empty();
    }
    void Frame(UWorld* World,ELevelTick,float)
    {
        if(!Game.IsValid()){Stop();return;}
        if(Game.Get()!=World || FScreenshotRequest::IsScreenshotRequested())return;
        if(Step>=Sheet.Num())
        {
            UE_LOG(LogTemp,Display,TEXT("CAMPUS ROLL finished %d frames %d exposures"),Step,Shutter);
            Stop();
            if(GEngine)GEngine->DeferredCommands.Add(TEXT("quit"));
            return;
        }
        TArray<FString> Tokens;
        Sheet[Step++].ParseIntoArrayWS(Tokens);
        if(Tokens.Num()!=10 && Tokens.Num()!=12)
        {
            UE_LOG(LogTemp,Error,TEXT("CAMPUS ROLL malformed exposure %d"), Step);
            Step=Sheet.Num();return;
        }
        const int32 Cut=FCString::Atoi(*Tokens[6]);
        const int32 Open=FCString::Atoi(*Tokens[7]);
        const double TimeOfDay=FCString::Atod(*Tokens[8]);
        const int32 Weather=FCString::Atoi(*Tokens[9]);
        if(auto* Sys=World->GetSubsystem<USchoolClimate>())
        {
            if(TimeOfDay>=0.) Sys->SetTime(TimeOfDay,false);
            if(Weather>=0) Sys->SetMode(Weather,Cut>0);
            // For an uninterrupted time-lapse, report the state reached by the
            // real clock. The controller supplies neither hourly sky nor cuts.
            if(Sys->IsAutomatic() && ((Step-1)%12==0 || Step==Sheet.Num()))
            {
                UE_LOG(LogTemp,Display,TEXT("CAMPUS WEATHER FRAME %d"),Step-1);
                Sys->Report();
            }
        }
        const float Focus=Tokens.Num()==12?FCString::Atof(*Tokens[10]):0.f;
        const float StopValue=Tokens.Num()==12?FCString::Atof(*Tokens[11]):0.f;
        Tokens.SetNum(6);
        if(!Cut) Tokens.Add(TEXT("track"));
        SetCampusView(Tokens,World);
        // Only the offscreen reel opts into a short shutter and pull focus.
        // Stills, the live walk and every UI test keep the original camera.
        if(auto* PC=World->GetFirstPlayerController())
            if(auto* Camera=Cast<ACameraActor>(PC->GetViewTarget()))
                if(Camera->Tags.Contains(TEXT("LS_SurveyCamera")))
                {
                    auto* Lens=Camera->GetCameraComponent();
                    auto& Look=Lens->PostProcessSettings;
                    Lens->PostProcessBlendWeight=(StopValue>0.f)?1.f:0.f;
                    Look.bOverride_DepthOfFieldFocalDistance=true;
                    Look.bOverride_DepthOfFieldFstop=true;
                    Look.bOverride_DepthOfFieldSensorWidth=true;
                    Look.DepthOfFieldFocalDistance=FMath::Clamp(Focus,0.f,50000.f);
                    Look.DepthOfFieldFstop=FMath::Clamp(StopValue,1.4f,27.f);
                    Look.DepthOfFieldSensorWidth=35.8f;
                    Look.bOverride_MotionBlurAmount=true;
                    Look.bOverride_MotionBlurMax=true;
                    Look.MotionBlurAmount=.207f;
                    Look.MotionBlurMax=1.7f;
                }
        if(Open)
        {
            const FString File=Path/FString::Printf(TEXT("Frame_%05d.png"),Shutter++);
            FScreenshotRequest::RequestScreenshot(File,false,false);
        }
    }
    void Begin(const TArray<FString>& Input,UWorld* World)
    {
        if(!World||!World->IsGameWorld()||Listener.IsValid()||Input.Num()!=1||
           !FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen"))||
           !FParse::Param(FCommandLine::Get(),TEXT("LSFilm")))return;
        if(Input[0].IsEmpty() || Input[0].Len()>50)return;
        for(TCHAR C:Input[0])if(!FChar::IsAlnum(C)&&C!='_')return;
        Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("../build/climate/film")/Input[0]);
        FPaths::CollapseRelativeDirectories(Path);
        if(!FFileHelper::LoadFileToStringArray(Sheet,*(Path/TEXT("cues.txt")))||Sheet.Num()<1||Sheet.Num()>36000)
        {
            UE_LOG(LogTemp,Error,TEXT("CAMPUS ROLL missing exposure sheet in %s"),*Path);
            if(GEngine)GEngine->DeferredCommands.Add(TEXT("quit"));
            return;
        }
        Game=World;Step=0;Shutter=0;
        Listener=FWorldDelegates::OnWorldPreActorTick.AddRaw(this,&FExposureSheet::Frame);
        UE_LOG(LogTemp,Display,TEXT("CAMPUS ROLL starts with %d frames"),Sheet.Num());
    }
};
FExposureSheet Recording;
FAutoConsoleCommandWithWorldAndArgs Playback(TEXT("Campus.Roll"),
    TEXT("Campus.Roll name, for offscreen camera tests"),
    FConsoleCommandWithWorldAndArgsDelegate::CreateRaw(&Recording,&FExposureSheet::Begin));
#endif
}
