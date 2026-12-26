#include "SchoolClimate.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/DecalComponent.h"
#include "Components/SceneComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/TextureCube.h"
#include "ProceduralMeshComponent.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

void USchoolClimate::MakeLights()
{
    // Separate transient rig, so nothing in the source maps is resaved.
    FActorSpawnParameters Settings;
    Settings.ObjectFlags|=RF_Transient;
    auto* Group=GetWorld()->SpawnActor<AActor>(FVector::ZeroVector,FRotator::ZeroRotator,Settings);
    if (!Group) return;
    Effects=Group;
    auto* Root=NewObject<USceneComponent>(Group);
    Root->SetMobility(EComponentMobility::Movable);
    Group->SetRootComponent(Root);
    Root->RegisterComponent();
    auto Lamp=[&](double X,double Y,double Z,float Value,float Radius,float Kelvin,
                 FVector Aim=FVector::ZeroVector,float HalfCone=0.f)
    {
        USpotLightComponent* Spot=HalfCone>0.f?NewObject<USpotLightComponent>(Group):nullptr;
        UPointLightComponent* Bulb=Spot?Spot:NewObject<UPointLightComponent>(Group);
        Bulb->SetMobility(EComponentMobility::Movable);
        Bulb->SetupAttachment(Root);
        Bulb->SetRelativeLocation(FVector(100.*X,-100.*Y,100.*Z));
        Bulb->SetCastShadows(false);
        Bulb->SetIntensityUnits(ELightUnits::Candelas);
        Bulb->SetIntensity(0.f);
        Bulb->SetAttenuationRadius(Radius*100.f);
        Bulb->SetSourceRadius(Radius>60.f?72.f:17.f);
        if(Spot)
        {
            Spot->SetRelativeRotation(Aim.Rotation());
            Spot->SetOuterConeAngle(HalfCone);
            Spot->SetInnerConeAngle(HalfCone*.435f);
        }
        Bulb->SetUseTemperature(true);
        Bulb->SetTemperature(Kelvin);
        // Keep the entrance, street lamps and pitch in the same night view
        // when the camera pulls away. The light still reaches only Radius.
        Bulb->MaxDrawDistance=FMath::Max(bReduced?32500.f:67600.f,Radius*1000.f);
        Bulb->MaxDistanceFadeRange=bReduced?9500.f:16600.f;
        Bulb->SetVisibility(false);
        Bulb->RegisterComponent();
        Lights.Add({Bulb,Value,true,.5f});
    };
    // Coordinates from streets.py, yards.py, qw_geometry.py and grandstand.py.
    for(double X:{-119.98,-100.11})
        for(double Y:{35.6,56.35,71.72}) if(X<-110.||Y>36.) Lamp(X,Y,7.33,22.2f,9.3f,3630.f);
    for(FVector2D P:{FVector2D(-15.2,93.45),FVector2D(-15.2,104.85),FVector2D(41.,95.25),FVector2D(41.,106.65)})
        for(int S:{-1,1}) Lamp(P.X+S*3.9,P.Y,3.776,12.7f,7.48f,3460.f);
    Lamp(-40.22,141.46,12.77,37.f,11.24f,3990.f);
    Lamp(10.29,141.34,12.63,37.f,11.24f,3990.f);
    Lamp(21.23,142.06,12.77,37.f,11.24f,3990.f);
    // Grandstand fixtures sit on the stand axis, 2 m west of the pitch axis.
    // Aim at the pitch instead of lighting the residence behind the towers.
    for(double Sign:{-1.,1.})
        Lamp(-2.+Sign*43.,-54.12,15.2,2520.f,117.f,5100.f,FVector(-Sign*19.,-58.,-12.1),45.f);
    // Heads at y +/- 1.36 m from the six poles along the entrance grade.
    for(FVector P:{FVector(121.097,16.451,9.294),FVector(140.197,18.042,7.868),FVector(158.947,19.605,6.496),
                   FVector(120.103,25.649,9.331),FVector(139.203,27.241,7.885),FVector(157.953,28.804,6.509)})
        Lamp(P.X,P.Y,P.Z-.128,74.f,15.8f,3610.f,FVector(0.,P.Y<20.?-.42:.42,-1.),72.f);
    // Four recessed luminaires below the red east lintel in east.py.
    for(double Offset:{-5.08,-1.69,1.69,5.08})
        Lamp(169.096-.0830455*Offset,25.091+.996546*Offset,5.56,15.f,8.1f,3120.f,
             FVector(-.37,0.,-1.),69.f);
    for(double X:{-154.,-146.}) Lamp(X,167.8,7.55,31.f,11.2f,3490.f);
    // A single non-colliding skin for the original pole, floodlight and gate
    // diffusers. The source triangle colours are separated in lenses.py.
    TArray<uint8> Bytes;
    if (FFileHelper::LoadFileToArray(Bytes,*(FPaths::ProjectContentDir()/TEXT("Climate/Data/Lenses.bin")))
        && Bytes.Num()>0 && Bytes.Num()%48==0)
    {
        if(auto* Glass=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Climate/M_Lenses.M_Lenses")))
        {
            auto* Heads=NewObject<UProceduralMeshComponent>(Group);
            Heads->SetMobility(EComponentMobility::Movable);
            Heads->SetupAttachment(Root);
            Heads->SetCanEverAffectNavigation(false);
            Heads->SetGenerateOverlapEvents(false);
            Heads->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Heads->SetCastShadow(false);
            Heads->SetVisibleInRayTracing(false);
            Heads->SetReceivesDecals(false);
            Heads->SetVisibility(false);
            LensGlow=UMaterialInstanceDynamic::Create(Glass,this);
            Heads->SetMaterial(0,LensGlow.Get());
            Heads->RegisterComponent();
            FProcMeshSection Part;
            Part.bEnableCollision=false;
            Part.bSectionVisible=true;
            Part.SectionLocalBox.Init();
            Part.ProcVertexBuffer.SetNum(Bytes.Num()/16);
            Part.ProcIndexBuffer.SetNumUninitialized(Bytes.Num()/16);
            for(int32 Id=0;Id<Part.ProcVertexBuffer.Num();++Id)
            {
                FProcMeshVertex& V=Part.ProcVertexBuffer[Id];
                const uint8* Data=Bytes.GetData()+Id*16;
                float Pos[3]; FMemory::Memcpy(Pos,Data,12);
                V.Position=FVector(Pos[0],Pos[1],Pos[2]);
                V.Color=FColor(Data[12],Data[13],Data[14],255);
                V.Normal=FVector::UpVector;
                Part.SectionLocalBox+=V.Position;
                Part.ProcIndexBuffer[Id]=Id;
            }
            Heads->SetProcMeshSection(0,Part);
            Emitters=Heads;
            UE_LOG(LogTemp,Display,TEXT("CAMPUS EXTERIOR diffusers %d faces"),Bytes.Num()/48);
        }
    }
    if (auto* Light=Air.Get())
    {
        // Use one hemispheric source for all three legacy starting maps.
        if(auto* Cube=LoadObject<UTextureCube>(nullptr,TEXT("/Game/Surfaces/kloofendal_overcast_puresky_4k.kloofendal_overcast_puresky_4k")))
        {
            Light->SourceType=ESkyLightSourceType::SLS_SpecifiedCubemap;
            Light->SetCubemap(Cube);
            Light->MarkRenderStateDirty();
        }
    }
}

void USchoolClimate::MoveClouds()
{
    // The two repeating wind fields span 1490 m and 745 m. The motion
    // remains continuous across a wrap, even at very long session times.
    const FLinearColor Wind(
        float(FMath::Fmod(CloudMotion.Bearing,2.*UE_DOUBLE_PI)),
        float(FMath::Fmod(-.91*CloudMotion.Travel,1490.)),
        float(FMath::Fmod(.312*CloudMotion.Travel,1490.)),1.f);
    for (auto* M:{Sky.Get(),Valley.Get(),HighCloud.Get()})
        if (M) M->SetVectorParameterValue(TEXT("CloudWind"),Wind);
}

void USchoolClimate::SetSky()
{
    const auto D=Solar.Direction;
    if (auto* M=HighCloud.Get())
    {
        M->SetVectorParameterValue(TEXT("ToSun"),FLinearColor(D.X,D.Y,D.Z,1.f));
        M->SetVectorParameterValue(TEXT("Weather"),Current);
    }
    for(auto* M:{Sky.Get(),Valley.Get()})
    {
        if(!M) continue;
        M->SetVectorParameterValue(TEXT("ToSun"),FLinearColor(D.X,D.Y,D.Z,1.f));
        M->SetVectorParameterValue(TEXT("Weather"),Current);
        M->SetVectorParameterValue(TEXT("LightState"),FLinearColor(Solar.Day,Solar.Dusk,Solar.Night,1.f));
    }
}

void USchoolClimate::UpdateSun()
{
    Solar=SunAt(Clock);
    SetSky();
    auto* Key=Sun.Get(); auto* Bounce=Fill.Get();
    const float Cloud=Current.R, Rain=Current.G, Mist=Current.A;
    const float N=Solar.Night, Day=Solar.Day, Dusk=Solar.Dusk;
    if(Key)
    {
        // Use the actual solar vector and a soft opposing moon after dusk.
        const FVector D=Solar.Direction;
        const FVector Ray=D.Z>-.034?-D:D;
        const float Moon=.139f*N;
        const float Force=2.706f*Solar.Power*FMath::Lerp(1.f,.122f,Cloud)+Moon;
        Key->SetWorldRotation(Ray.Rotation());
        // The sun and the moon share one directional component. At the
        // handover, keep a trace of unsaturated horizon light. Dropping
        // the component below IsAlmostBlack makes Lumen choose a different
        // primary light, discarding its history for a single dusk frame.
        const float Beam=Force*(1.f-.81f*Rain);
        constexpr float HorizonLight=.00565f;
        Key->SetIntensity(FMath::Sqrt(Beam*Beam+HorizonLight*HorizonLight));
        Key->SetLightSourceAngle(1.05f+13.74f*Cloud+1.4f*N);
        Key->SetUseTemperature(true);
        Key->SetTemperature(FMath::Lerp(FMath::Lerp(5570.f+670.f*Cloud,3160.f+1820.f*Cloud,Dusk),9600.f,N));
        Key->SetLightColor(FMath::Lerp(FLinearColor::White,FLinearColor(.47f,.666f,1.f),N),false);
    }
    const float Sunlight=FMath::Lerp(.019f,1.f,Day);
    if(Bounce)
    {
        Bounce->SetIntensity((.139f-.054f*Cloud-.052f*Rain)*Sunlight+.019f+.016f*N);
        Bounce->SetTemperature(7100.f+970.f*N);
    }
    if(auto* Skylight=Air.Get())
    {
        float Brightness=FMath::Lerp(.096f,.682f-.146f*Cloud-.247f*Rain,Day);
        Brightness*=1.f-.23f*N*Rain;
        Skylight->SetIntensity(Brightness);
        auto Tint=FMath::Lerp(FLinearColor(.96f,.985f,1.f),FLinearColor(1.f,.784f,.673f),Dusk*(1.f-Cloud));
        Tint=FMath::Lerp(Tint,FLinearColor(.483f,.655f,.965f),N);
        Skylight->SetLightColor(Tint);
    }
    if(auto* Fog=Haze.Get())
    {
        Fog->SetFogDensity(.0085f+.027f*Mist+.048f*Rain*Rain);
        Fog->SetStartDistance(2680.f-Mist*2280.f);
        // The far relief already computes wavelength-dependent aerial haze.
        // Keep local exponential fog above the campus only.
        Fog->SetFogCutoffDistance(71800.f);
        auto Tint=FMath::Lerp(FLinearColor(.053f,.091f,.137f),FLinearColor(.116f,.153f,.181f),Cloud);
        Tint=FMath::Lerp(Tint,FLinearColor(.177f,.088f,.056f),Dusk*(1.f-Cloud));
        Tint=FMath::Lerp(Tint,FLinearColor(.0068f,.013f,.026f),N);
        Fog->SetFogInscatteringColor(Tint);
        Fog->SetDirectionalInscatteringColor(Tint*(.53f+.494f*Day));
    }
}

void USchoolClimate::UpdateLighting(bool bNow)
{
    const float Twilight=1.f-FMath::SmoothStep(-.6f,7.7f,Solar.Elevation);
    const float Evening=FMath::Max(Twilight,FMath::SmoothStep(.655f,1.f,Current.G)*.463f);
    const float Deep=FMath::SmoothStep(22.25f,23.85f,float(Clock/3600.))+
        (1.f-FMath::SmoothStep(5.0f,6.4f,float(Clock/3600.)));
    const float L=Evening+2.f*Deep;
    if(bNow||FMath::Abs(L-LastLamp)>.014f)
    {
        LastLamp=L;
        if(auto* Glow=LensGlow.Get()) Glow->SetScalarParameterValue(TEXT("OutputPower"),Evening);
        if(auto* Heads=Emitters.Get()) if(Heads->IsVisible()!=(Evening>.015f)) Heads->SetVisibility(Evening>.015f);
        for(const auto& Item:Lights)
        {
            auto* Lamp=Item.Light.Get();
            if(!Lamp) continue;
            float F=0.f;
            if(Item.bStreet)
            {
                F=Evening;
                bool bEnabled=F>.015f;
                if (Lamp->IsVisible()!=bEnabled) Lamp->SetVisibility(bEnabled);
            }
            else
            {
                float AfterHours=FMath::SmoothStep(.244f,.371f,Item.Threshold);
                F=.957f+Evening*(.076f+.132f*Item.Threshold);
                F*=1.f-AfterHours*(.121f*Twilight+.852f*Deep);
                F*=1.f-.187f*Deep;
            }
            Lamp->SetIntensity(Item.Base*F);
        }
        for(auto W:Lamps) if(auto* M=W.Get()) M->SetScalarParameterValue(TEXT("LampLight"),.514f+.43f*Evening-.691f*Deep);
    }
    // The indirect sky through an aperture is much cooler than the
    // fluorescents. Let it subside gradually at dusk, independently of them.
    const float SkyPower=Solar.Day*(.31f+.69f*Solar.Power)*
        (1.f-.272f*Current.R-.405f*Current.G);
    if(bNow||FMath::Abs(SkyPower-LastWindowPower)>.006f||
       (SkyPower<=.004f)!=(LastWindowPower<=.004f))
    {
        LastWindowPower=SkyPower;
        for(const auto& Item:WindowLights)
        {
            if(auto* Source=Item.Light.Get())
            {
                if(Source->IsVisible()!=(SkyPower>.004f)) Source->SetVisibility(SkyPower>.004f);
                Source->SetIntensity(Item.Base*SkyPower);
            }
        }
    }
    if(bNow) UpdateWater();
    const auto State=FLinearColor(Twilight*(1.f-.754f*Deep),Current.G,Current.B,1.f);
    for(auto* Glass:{ClearGlass.Get(),ClosedWindow.Get()})
        if(Glass) Glass->SetVectorParameterValue(TEXT("WindowMood"),State);
    if(auto* Cloth=Drape.Get()) Cloth->SetScalarParameterValue(TEXT("WindMotion"),
        .138f+.187f*Solar.Day+.625f*Current.G);
}

// Follow the continuous weather front even between changes to the light rig.
// When the weather is steady there is no per-material work to do.
void USchoolClimate::UpdateWater()
{
    const bool First=AppliedWetness<0.f;
    const bool Pool=AppliedWetness!=Current.B;
    const bool DropsChanged=AppliedRain!=Current.G;
    if(!Pool && !DropsChanged) return;
    AppliedWetness=Current.B;
    AppliedRain=Current.G;
    for (auto M:Wet) if(auto* V=M.Get())
    {
        if(Pool) V->SetScalarParameterValue(TEXT("RetainedRain"),Current.B);
        if(DropsChanged) V->SetScalarParameterValue(TEXT("RainAmount"),Current.G);
    }
    // Hide only once the dynamic decal has already become transparent.
    const bool Dry=Current.B<(GateWater.IsValid() ? .116f : .407f);
    if(First || Dry!=bDryDecals)
    {
        for(auto Item:Decals) if(auto* Comp=Item.Get()) Comp->SetVisibility(!Dry);
        bDryDecals=Dry;
    }
}
