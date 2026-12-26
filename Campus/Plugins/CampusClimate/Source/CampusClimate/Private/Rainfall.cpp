#include "SchoolClimate.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Kismet/GameplayStatics.h"
#include "Components/AudioComponent.h"
#include "Components/SpotLightComponent.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"

namespace
{
// Stable world-space seed per 4 m cell. Each falling segment ends exactly
// at its sampled impact point, even during a reversal of walking direction.
uint32 Scramble(uint32 X)
{
    X^=X>>16; X*=0x7feb352du; X^=X>>15; X*=0x846ca68bu; X^=X>>16; return X;
}
double Jitter(uint32 X)
{
    return (Scramble(X)&0xFFFFFFu)/16777216.;
}
// A small list of visible outdoor luminaires, built once per frame.
// Rain catches warm light under the entrance and along the tree-lined walk.
struct FRainEmitter
{
    FVector Position,Axis;
    float RadiusSq,Strength,Cutoff;
    float Contribution(const FVector& P) const
    {
        const FVector D=P-Position;
        const double Sq=D.SizeSquared();
        if(Sq>=RadiusSq) return 0.f;
        const float T=float(Sq/RadiusSq);
        const float Radial=(1.f-T)*(1.f-T)/(1.f+5.8f*T);
        if(Cutoff<0.f) return Radial*Strength;
        const float Angle=float(FVector::DotProduct(D,Axis)/FMath::Sqrt(FMath::Max(Sq,.001)));
        return Radial*Strength*FMath::SmoothStep(Cutoff,Cutoff+.173f,Angle);
    }
};
struct FRainBatch
{
    FProcMeshSection Mesh;
    int N=0;
    FRainBatch(int32 Capacity)
    {
        Mesh.bEnableCollision=false;
        Mesh.bSectionVisible=true;
        Mesh.ProcVertexBuffer.Reserve(4*Capacity);
        Mesh.ProcIndexBuffer.Reserve(6*Capacity);
    }
    void Quad(FVector P, FVector Across, FVector Along, float Opacity, float Day, float Warm=0.f)
    {
        if (Opacity<.004f) return;
        // The colour bytes are read by VertexColor, not a colour texture.
        FColor Data((uint8)FMath::Clamp(FMath::RoundToInt(Opacity*255.f),0,255),
            (uint8)FMath::Clamp(FMath::RoundToInt(Day*255.f),0,255),
            (uint8)FMath::Clamp(FMath::RoundToInt(Warm*255.f),0,255),255);
        int Id=Mesh.ProcVertexBuffer.Num();
        Mesh.ProcVertexBuffer.AddDefaulted(4);
        FProcMeshVertex* Out=Mesh.ProcVertexBuffer.GetData()+Id;
        for(int i=0;i<4;++i)
        {
            const int X=(i==1||i==2), Y=(i>1);
            Out[i].Position=P+Across*(2*X-1)+Along*(2*Y-1);
            Out[i].UV0=FVector2D(X,Y);
            Out[i].Color=Data;
            Out[i].Normal=FVector::UpVector;
        }
        for(unsigned i:{0u,1u,2u,2u,3u,0u}) Mesh.ProcIndexBuffer.Add(Id+i);
        N++;
    }
    void Submit(UProceduralMeshComponent* Comp,const FVector& Eye)
    {
        if (!Comp) return;
        if(Comp->IsVisible()!=(N>0)) Comp->SetVisibility(N>0);
        if(N>0)
        {
            Mesh.SectionLocalBox=FBox(Eye-FVector(5350.),Eye+FVector(5350.));
            Comp->SetProcMeshSection(0,Mesh);
        }
    }
};
}

void USchoolClimate::MakeRain()
{
    auto* A=Effects.Get();
    if(!A) return;
    auto Water=[&](const TCHAR* Path)
    {
        auto* Sheet=NewObject<UProceduralMeshComponent>(A);
        Sheet->SetMobility(EComponentMobility::Movable);
        Sheet->SetupAttachment(A->GetRootComponent());
        Sheet->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Sheet->SetGenerateOverlapEvents(false);
        Sheet->SetCanEverAffectNavigation(false);
        Sheet->SetCastShadow(false);
        Sheet->SetVisibleInRayTracing(false);
        Sheet->SetReceivesDecals(false);
        Sheet->SetVisibility(false);
        if (auto* Mat=LoadObject<UMaterialInterface>(nullptr,Path)) Sheet->SetMaterial(0,Mat);
        Sheet->RegisterComponent();
        return Sheet;
    };
    Drops=Water(TEXT("/Game/Climate/M_Drops.M_Drops"));
    Impacts=Water(TEXT("/Game/Climate/M_Splash.M_Splash"));
    if(!FParse::Param(FCommandLine::Get(),TEXT("nosound")))
    {
        if(auto* S=LoadObject<USoundBase>(nullptr,TEXT("/Game/Climate/LS_Courtyard.LS_Courtyard")))
            RainLoop=UGameplayStatics::SpawnSound2D(A,S,.0001f,1.f,0.f,nullptr,false,false);
        if(auto* S=LoadObject<USoundBase>(nullptr,TEXT("/Game/Climate/LS_Fans.LS_Fans")))
            FanLoop=UGameplayStatics::SpawnSound2D(A,S,.0001f,1.f,0.f,nullptr,false,false);
        if(!FanLoop.IsValid()) { UE_LOG(LogTemp,Warning,TEXT("CAMPUS Fan playback could not start")); }
        if(!RainLoop.IsValid()) { UE_LOG(LogTemp,Warning,TEXT("CAMPUS Rain playback could not start")); }
        else { UE_LOG(LogTemp,Display,TEXT("CAMPUS AUDIO %s ready"),*RainLoop->GetName()); }
    }
}

float USchoolClimate::Cover(double X,double Y) const
{
    if(!Roof.Num()) return -32768.f;
    int32 Col=FMath::FloorToInt((X+28000.)*.04);
    int32 Row=FMath::FloorToInt((20000.-Y)*.04);
    if(Col<0||Col>=2048||Row<0||Row>=2048) return -32768.f;
    return Roof[Row*2048+Col];
}

void USchoolClimate::DrawRain(const FVector& Eye,const FVector& Forward,float)
{
    float R=Current.G;
    if(!Drops.IsValid()||!Impacts.IsValid()) return;
    if (R<.006f || !Roof.Num())
    {
        if(Drops->IsVisible()) Drops->SetVisibility(false);
        if(Impacts->IsVisible()) Impacts->SetVisibility(false);
        VisibleRain=0; Splashes=0;
        return;
    }
    const int Span=bReduced?6:8;
    const float Range=Span*400.f;
    const int HomeX=FMath::FloorToInt(Eye.X/400.);
    const int HomeY=FMath::FloorToInt(Eye.Y/400.);
    TArray<FRainEmitter,TInlineAllocator<12>> EmittersInRange;
    for(const auto& Item:Lights)
    {
        if(!Item.bStreet) continue;
        auto* Source=Cast<UPointLightComponent>(Item.Light.Get());
        if(!Source||!Source->IsVisible()) continue;
        const FVector Position=Source->GetComponentLocation();
        const float Reach=FMath::Min(960.f,Source->AttenuationRadius*.862f);
        if(FVector::DistSquared(Eye,Position)>FMath::Square(Range+Reach)) continue;
        auto* Spot=Cast<USpotLightComponent>(Source);
        const float Cone=Spot?FMath::Cos(FMath::DegreesToRadians(Spot->OuterConeAngle)):-1.f;
        const float Power=FMath::Min(1.f,Source->Intensity/Item.Base);
        EmittersInRange.Add({Position,Source->GetForwardVector(),Reach*Reach,Power,Cone});
    }
    auto Highlight=[&](const FVector& P)
    {
        float Lit=0.f;
        for(const auto& Light:EmittersInRange) Lit+=Light.Contribution(P);
        return FMath::Min(1.f,Lit);
    };
    const float Amount=(19.f+148.f*R)*(bReduced?.602f:1.f);
    const float Illum=.038f+.57f*Solar.Day+.035f*Current.R;
    const float Strength=FMath::Min(1.f,R*5.2f);
    const double Wind=.048+.128*R+.033*sin(Elapsed*.74)+.011*cos(Elapsed*.39);
    FRainBatch Lines(2800), Hits(250);
    for (int X=HomeX-Span;X<=HomeX+Span;X++)
    {
        for (int Y=HomeY-Span;Y<=HomeY+Span;Y++)
        {
            const FVector Centre((X+.5)*400.,(Y+.5)*400.,Eye.Z);
            const FVector Rel=Centre-Eye;
            const double Radius=Rel.Size2D();
            if (Radius>Range+284. || (FVector::DotProduct(Forward,Rel)<-.48*Radius-535. && FMath::Abs(Forward.Z)<.58)) continue;
            const uint32 Base=Scramble((uint32(X)*0x9e3779b9u) ^ (uint32(Y)*0x7734575bu));
            const float Density=(.51f+.49f*FMath::Clamp((1450.f-float(Radius))/890.f,0.f,1.f))*Amount;
            const int Limit=FMath::CeilToInt(Density);
            for (int K=0;K<Limit;K++)
            {
                uint32 Seed=Base+K*17u;
                const double PX=(X+Jitter(Seed))*400.;
                const double PY=(Y+Jitter(Seed+1))*400.;
                const double Ground=Cover(PX,PY);
                if(Ground==-32768.||Ground>Eye.Z+1710.) continue;
                const double Fine=Jitter(Seed+2);
                const double Length=2270.+Jitter(Seed+3)*1270.;
                const double Phase=Length*Jitter(Seed+4)-RainTravelCm-Elapsed*(Fine*196.);
                const double Low=FMath::Max(Ground,Eye.Z-1430.);
                const double Z=Phase+Length*ceil((Low-Phase)/Length);
                if(Z>Eye.Z+1720.) continue;
                const double H=Z-Ground;
                const double Lean=Wind*(.817+.391*Fine);
                const double Drift=FMath::Min(1730.,H)*Lean;
                const double DX=PX-Drift, DY=PY+.36*Drift;
                FVector P(DX,DY,Z);
                const FVector To=P-Eye;
                const double Dist=To.Size();
                if(Dist<79.||Dist>Range||FVector::DotProduct(Forward,To)<Dist*.192) continue;
                if (Cover(DX,DY)>Z-2. || Cover(DX+9.*Lean,DY-3.2*Lean)>Z-9.) continue;
                const float Fade=FMath::SmoothStep(79.f,206.f,float(Dist))*(1.f-FMath::SmoothStep(Range*.69f,Range,float(Dist)));
                // Keep near drops soft. Length scales with falling speed,
                // not clock rate. Far rain resolves as denser, fainter lines.
                const float Warm=Highlight(P);
                const float Focus=.382f+.618f*FMath::SmoothStep(144.f,633.f,float(Dist));
                const float Birth=FMath::Clamp(Density-float(K),0.f,1.f);
                const float Alpha=float((.107+.188*Fine)*(.691+.433*R))*
                    Fade*Strength*Focus*Birth*(1.f+.24f*Warm);
                const double Exposure=.0093+.0054*Fine;
                const double Trail=FMath::Min(.951*H,(RainSpeedCm()+196.*Fine)*Exposure);
                if(Trail<=.06) continue;
                FVector Along(-Lean,.36*Lean,1.);
                FVector Across=FVector::CrossProduct(To,Along).GetSafeNormal();
                if (Across.IsNearlyZero()) continue;
                const double W=FMath::Clamp(.033+Dist*.000574,.097,1.87)*(.85+.29*Fine);
                Lines.Quad(P,Across*W,Along*Trail,Alpha,Illum,Warm);
            }
            // A density-limited population of splashes, independent from the
            // drop visibility so roof and paving ripples have a stable phase.
            if (Radius>1385.) continue;
            int Count=FMath::RoundToInt((bReduced?9:17)*R);
            for(int K=0;K<Count;K++)
            {
                const uint32 Seed=Base+K*19u+3400u;
                const double Frequency=1.11+Jitter(Seed+1)*1.6;
                const double Cycle=Elapsed*Frequency+Jitter(Seed);
                const double T=Cycle-floor(Cycle);
                if (T>.436) continue;
                const uint32 Turn=Seed+uint32(floor(Cycle))*31u;
                const double PX=(X+Jitter(Turn+3))*400.;
                const double PY=(Y+Jitter(Turn+6))*400.;
                const double G=Cover(PX,PY);
                if(G==-32768. || G>Eye.Z-9. || G<Eye.Z-1100.) continue;
                FVector P(PX,PY,G+.39);
                const auto To=P-Eye;
                if(FVector::DotProduct(Forward,To)<To.Size()*.21) continue;
                const double Age=T/Frequency;
                const double Wave=.73+Age*(23.+8.6*Jitter(Turn+7));
                const float Fade=(1.f-float(T)/.436f)*.367f*Strength*(1.f-FMath::SmoothStep(850.f,1357.f,float(To.Size())));
                const float Warm=Highlight(P);
                Hits.Quad(P,FVector(Wave,0.,0.),FVector(0.,Wave,0.),Fade,Illum,Warm);
                // Small ballistic secondary droplets use real seconds. Each
                // jet rises and falls back to its wet surface under gravity.
                if (Age<.181 && R>.28f)
                {
                    const int Jets=bReduced?1:(R>.72f?3:2);
                    for(int J=0;J<Jets;++J)
                    {
                        const uint32 ID=Turn+uint32(J)*43u;
                        const double SpeedZ=34.+53.*Jitter(ID+9);
                        const double Lift=Age*(SpeedZ-490.5*Age);
                        if(Lift<=.015) continue;
                        const double A=6.28318530718*Jitter(ID+10);
                        const double SpeedXY=13.+29.*Jitter(ID+11);
                        const FVector D(SpeedXY*cos(A),SpeedXY*sin(A),0.);
                        const FVector CentreJet=P+D*Age+FVector(0.,0.,Lift);
                        const FVector Velocity=D+FVector(0.,0.,SpeedZ-981.*Age);
                        const FVector Side=FVector::CrossProduct(To,Velocity).GetSafeNormal();
                        const double Width=FMath::Clamp(.058+.00033*To.Size(),.089,.386);
                        Lines.Quad(CentreJet,Side*Width,Velocity*(.0032+.004*Jitter(ID+14)),
                                   Fade*(.62f+.37f*R),Illum,Warm);
                    }
                }
            }
        }
    }
    VisibleRain=Lines.N;
    Splashes=Hits.N;
    Lines.Submit(Drops.Get(),Eye);
    Hits.Submit(Impacts.Get(),Eye);
}
