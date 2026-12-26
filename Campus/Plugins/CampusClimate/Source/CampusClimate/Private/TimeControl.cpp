#include "SchoolClimate.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/HUD.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Components/AudioComponent.h"
#include "InputCoreTypes.h"
#include "Widgets/SLeafWidget.h"
#include "Rendering/DrawElements.h"
#include "Framework/Application/SlateApplication.h"
#include "Styling/CoreStyle.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Fonts/FontMeasure.h"
#include "Rendering/SlateRenderer.h"
#include "Misc/DateTime.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Layout/WidgetPath.h"

namespace
{
FLinearColor Colour(const TCHAR* Hex,float A=1.f)
{
    FLinearColor C=FLinearColor::FromSRGBColor(FColor::FromHex(Hex));
    C.A=A;
    return C;
}
struct FPanelViewport
{
    float S=1.f,X=0.f,Y=0.f;
    explicit FPanelViewport(const FGeometry& G)
    {
        FVector2D Dim=G.GetLocalSize();
        S=FMath::Clamp(float(FMath::Min(Dim.X/1232.,Dim.Y/818.)),.54f,1.81f);
        S=FMath::Min(S,float(FMath::Min(Dim.X/463.,Dim.Y/627.)));
        X=float(Dim.X)-458.f*S;
        Y=(float(Dim.Y)-566.f*S)*.5f;
    }
    FVector2f Position(float U,float V) const{return FVector2f(X+U*S,Y+V*S);}
    FVector2f Local(const FGeometry& G,const FPointerEvent& E) const
    {
        FVector2D P=G.AbsoluteToLocal(E.GetScreenSpacePosition());
        return FVector2f(float(P.X-X)/S,float(P.Y-Y)/S);
    }
};
struct FPanelDraw
{
    const FGeometry& G;
    FSlateWindowElementList& Out;
    FPanelViewport V;
    int32 Z;
    float Opacity=1.f;
    FPanelDraw(const FGeometry& Geo,FSlateWindowElementList& L,int32 InZ):G(Geo),Out(L),V(G),Z(InZ){}
    void Rect(float X,float Y,float W,float H,FLinearColor Col,float Radius=0.f)
    {
        Col.A*=Opacity;
        FSlateRoundedBoxBrush B(FLinearColor::White,V.S*Radius);
        FSlateDrawElement::MakeBox(Out,Z,G.ToPaintGeometry({W*V.S,H*V.S},FSlateLayoutTransform(V.Position(X,Y))),&B,ESlateDrawEffect::None,Col);
    }
    void Line(float X,float Y,float U,float T,FLinearColor C,float Width=1.3f)
    {
        C.A*=Opacity;
        FSlateDrawElement::MakeLines(Out,Z,G.ToPaintGeometry(),TArray<FVector2f>{V.Position(X,Y),V.Position(U,T)},ESlateDrawEffect::None,C,true,Width*V.S);
    }
    void Arc(float X,float Y,float Radius,float Begin,float End,FLinearColor C,float Width=1.55f,int N=18)
    {
        TArray<FVector2f> P;
        for(int I=0;I<=N;I++)
        {
            float A=FMath::Lerp(Begin,End,float(I)/N);
            P.Add(V.Position(X+Radius*FMath::Cos(A),Y+Radius*FMath::Sin(A)));
        }
        C.A*=Opacity;
        FSlateDrawElement::MakeLines(Out,Z,G.ToPaintGeometry(),MoveTemp(P),ESlateDrawEffect::None,C,true,V.S*Width);
    }
    void Text(const FString& T,float X,float Y,int Size,FLinearColor C,float Align=0.f,bool Bold=false)
    {
        auto Style=FCoreStyle::GetDefaultFontStyle(Bold?TEXT("Bold"):TEXT("Regular"),
              FMath::Max(7,FMath::RoundToInt(float(Size)*V.S)));
        FVector2f D=FVector2f(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(T,Style));
        FVector2f P=V.Position(X,Y);
        P.X=FMath::RoundToFloat(P.X-Align*D.X); P.Y=FMath::RoundToFloat(P.Y-D.Y*.5f);
        C.A*=Opacity;
        FSlateDrawElement::MakeText(Out,Z,G.ToPaintGeometry(D,FSlateLayoutTransform(P)),T,Style,ESlateDrawEffect::None,C);
    }
    void Symbol(int Mode,float X,float Y,FLinearColor C)
    {
        auto Sun=[&](float A,float B,float R)
        {
            Arc(A,B,R,0.f,2*PI,C,1.68f,25);
            for(int K=0;K<8;K++)
            {
                float Angle=K*(PI/4);
                float U=cos(Angle),VY=sin(Angle);
                Line(A+U*(R+2.9f),B+VY*(R+2.9f),A+U*(R+5.4f),B+VY*(R+5.4f),C,1.55f);
            }
        };
        if (Mode==0) {Sun(X,Y,6.1f); return;}
        if(Mode==5)
        {
            Arc(X+6,Y-4,5.1f,3.53f,6.73f,C);
            for (int K=0;K<4;K++)
            {
                float U=cos(3.91f+K*.87f),VY=sin(3.91f+K*.87f);
                Line(X+6+U*7.4f,Y-4+VY*7.4f,X+6+U*9.6f,Y-4+VY*9.6f,C);
            }
            X-=2;Y+=3;
        }
        if(Mode>=2 && Mode<=4) Y-=4;
        Arc(X-6,Y+2,4.9f,PI*.50f,PI*1.51f,C);
        Arc(X+.31f,Y-1.05f,6.52f,PI*1.08f,PI*1.935f,C,1.7f);
        Arc(X+6.42f,Y+2,4.9f,PI*1.45f,PI*2.51f,C);
        Line(X-6,Y+6.85f,X+6.42f,Y+6.85f,C,1.58f);
        if(Mode>=2&&Mode<=4)
        {
            int Count=Mode==4?4:Mode==3?3:2;
            for(int K=0;K<Count;K++)
            {
                float J=X+5.4f*(K-.5f*(Count-1));
                Line(J+1.32f,Y+9.2f,J-.49f,Y+11.35f+(Mode==4?3.61f:Mode==3?1.99f:.29f),C,1.58f);
            }
        }
    }
};
FString PhaseOfDay(double H)
{
    if(H<5.43) return TEXT("深夜");
    if(H<7.) return TEXT("晨曦");
    if(H<11.5) return TEXT("上午");
    if(H<14.) return TEXT("正午");
    if(H<18.45) return TEXT("午后");
    if(H<20.03) return TEXT("黄昏");
    return TEXT("夜晚");
}
}

class SCampusTime final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SCampusTime) {}
      SLATE_ARGUMENT(USchoolClimate*, Model)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args)
    {
        State=Args._Model;
        SetVisibility(EVisibility::HitTestInvisible);
        SetCanTick(false);
        ForceVolatile(true);
    }
    virtual bool SupportsKeyboardFocus() const override {return true;}
    virtual FVector2D ComputeDesiredSize(float) const override {return FVector2D(460.,584.);}
    virtual int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& Out,
        int32 Z,const FWidgetStyle&,bool) const override
    {
        USchoolClimate* M=State.Get();
        if(!M || (!M->PanelUp()&&!M->HintActive())) return Z;
        FPanelDraw D(G,Out,Z+1);
        const FLinearColor Paper=Colour(TEXT("F6F4E9")),Gold=Colour(TEXT("F0CE89")),Muted=Colour(TEXT("ADBCC0"));
        const FLinearColor Thin=Colour(TEXT("879B9F"),.32f),Ink=Colour(TEXT("0B1A21"));
        int Active=M->Mode();
        FString Clock=M->ClockText(M->TimeOfDay());
        const auto& Modes=M->Modes();
        if(!M->PanelUp())
        {
            D.Opacity=M->HintAlpha();
            D.V.Y=30.f*D.V.S;
            D.Rect(131,0,290,45,Colour(TEXT("07151D"),.849f),8);
            D.Z++;
            D.Symbol(Active,155,21.8f,Gold);
            D.Text(Modes[Active].Label,178,21.8f,12,Paper);
            D.Text(Clock,224,21.8f,13,Paper,0,true);
            D.Line(289,12,289,32,Thin);
            D.Rect(305,11,23,23,Colour(TEXT("33464C")),.0f+4);
            D.Z++;
            D.Text(TEXT("T"),316.5f,21.8f,11,Gold,.5f,true);
            D.Text(TEXT("时间天气"),340,21.8f,11,Paper);
            return D.Z+1;
        }
        D.Rect(0,5,426,568,Colour(TEXT("010A0F"),.31f),16);
        D.Rect(0,0,426,566,Colour(TEXT("0B1A22"),.972f),16);
        D.Z++;
        D.Text(TEXT("时间与天气"),27,36,17,Paper,0,true);
        D.Text(TEXT("邻水  /  初夏"),355,37,11,Muted,1);
        D.Line(27,68,398,68,Thin);
        D.Rect(371,21,30,30,Hover==20?Colour(TEXT("41525A")):Colour(TEXT("213139")),8);
        D.Z++;
        D.Line(380,30,392,42,Muted,1.68f); D.Line(392,30,380,42,Muted,1.68f);
        D.Text(Clock,25,114,36,Paper,0,true);
        D.Text(PhaseOfDay(M->TimeOfDay()/3600.),167,121,13,Gold);
        D.Text(M->Rate()==0.?TEXT("已暂停"):FString::Printf(TEXT("时间流速  %.0f×"),M->Rate()),398,119,11,Muted,1);
        // A solar arc with a separate 24-hour rail. Sun direction is computed
        // by the same ephemeris used for the campus directional light.
        const float Progress=float(M->TimeOfDay()/86400.);
        auto At=[&](float H){return 193.f-36.f*float(FMath::Max(0.,M->SunAt(H*86400.).Direction.Z));};
        for(int I=0;I<96;++I)
        {
            float F=I/96.f,U=(I+1)/96.f;
            float Day=M->SunAt(F*86400.).Day;
            auto C=FMath::Lerp(Colour(TEXT("6988A7")),Gold,Day);
            D.Line(28+F*370,At(F),28+U*370,At(U),C,1.47f);
        }
        float Indicator=28+370*Progress;
        D.Rect(27,205,372,3,Colour(TEXT("4B5B60")),1.4f);
        if(Indicator>29.) D.Rect(27,205,Indicator-27,3,Gold,1.4f);
        D.Z++;
        D.Line(Indicator,At(Progress),Indicator,206,Gold,1.12f);
        D.Rect(Indicator-4.2f,At(Progress)-4.2f,8.4f,8.4f,Gold,4.2f);
        D.Rect(Indicator-7.5f,199,15,15,Paper,7.5f);
        for(int I=0;I<5;I++) D.Text(FString::Printf(TEXT("%02d"),I*6),28+I*92.5f,228,10,Muted,.5f);
        auto Cell=[&](int Id,float X,float Y,float W,float H,bool Selected)
        {
            D.Rect(X,Y,W,H,Selected?Gold:Id==Hover?Colour(TEXT("384D54")):Colour(TEXT("203139")),7);
            return Selected?Ink:Paper;
        };
        for(int I=0;I<5;I++)
        {
            float X=27+75.6f*I;
            float Rate=M->Rates()[I];
            auto C=Cell(10+I,X,252,69.6f,37,M->Rate()==Rate);
            D.Z++;
            D.Text(I?FString::Printf(TEXT("%.0f×"),Rate):TEXT("暂停"),X+34.8f,270,12,C,.5f,true);
        }
        D.Line(27,313,398,313,Thin);
        D.Text(TEXT("天气"),27,341,13,Paper,0,true);
        const bool Auto=M->IsAutomatic();
        D.Text(TEXT("自动变天"),82,341,11,Hover==25||Auto?Gold:Muted);
        D.Rect(152,331,36,20,Auto?Gold:Hover==25?Colour(TEXT("63737B")):Colour(TEXT("40535F")),10);
        D.Z++;
        D.Rect(Auto?171:155,334,14,14,Auto?Ink:Paper,7);
        if(Auto) D.Text(M->NextWeather(),398,341,10,Muted,1);
        else D.Text(TEXT("Y   快速切换"),398,341,10,Muted,1);
        for(int I=0;I<6;++I)
        {
            float X=27+126*(I%3),Y=365+58*(I/3);
            auto C=Cell(I,X,Y,118.5f,50,Active==I);
            D.Z++;
            D.Symbol(I,X+30,Y+25,C);
            D.Text(Modes[I].Label,X+58,Y+24.5f,13,C,0,Active==I);
        }
        D.Line(27,498,398,498,Thin);
        D.Text(TEXT("恢复初始"),27,532,11,Hover==21?Gold:Muted);
        D.Text(TEXT("同步北京时间"),127,532,11,Hover==22?Gold:Muted);
        D.Rect(297,514,101,36,Hover==23?Paper:Gold,7);
        D.Z++;
        D.Text(TEXT("完成"),347.5f,531.5f,12,Ink,.5f,true);
        return D.Z+1;
    }
    int Hit(FVector2f P) const
    {
        auto In=[&](float X,float Y,float W,float H){return P.X>=X&&P.X<=X+W&&P.Y>=Y&&P.Y<=Y+H;};
        if(!In(0,0,426,566)) return 24;
        if(In(370,18,34,36))return 20;
        if(In(18,145,390,97))return 9;
        if(In(73,321,124,40))return 25;
        if(In(19,510,94,46))return 21;
        if(In(120,510,144,46))return 22;
        if(In(293,510,109,46))return 23;
        for(int I=0;I<5;I++)if(In(27+75.6f*I,252,69.6f,37))return 10+I;
        for(int I=0;I<6;I++)if(In(27+126*(I%3),365+58*(I/3),118.5,50))return I;
        return -1;
    }
    void ClearHover(){ Hover=-1; bDragging=false; }
    void Drag(FVector2f Pos)
    {
        if(auto* M=State.Get())
        {
            int Minutes=FMath::Clamp(FMath::RoundToInt(1440.f*(Pos.X-28.f)/370.f),0,1439);
            M->SetTime(Minutes*60.);
        }
    }
    virtual FReply OnMouseButtonDown(const FGeometry& G,const FPointerEvent& E) override
    {
        if(!State.IsValid() || E.GetEffectingButton()!=EKeys::LeftMouseButton)return FReply::Handled();
        auto* M=State.Get();
        auto P=FPanelViewport(G).Local(G,E);
        int Item=Hit(P);
        if(Item<0)return FReply::Handled();
        if(Item<6)M->SetMode(Item);
        if(Item==25)M->SetAutomatic(!M->IsAutomatic());
        if(Item==9)
        {
            bDragging=true;Drag(P);
            return FReply::Handled().CaptureMouse(SharedThis(this));
        }
        if(Item>=10&&Item<=14)M->SetRate(M->Rates()[Item-10]);
        if(Item==21)M->ResetDay();
        if(Item==22)
        {
            FDateTime Local=FDateTime::UtcNow()+FTimespan::FromHours(8.);
            M->SetTime(Local.GetTimeOfDay().GetTotalSeconds()); M->SetRate(1.);
        }
        if(Item==20||Item==23||Item==24)M->ClosePanel();
        return FReply::Handled();
    }
    virtual void OnMouseCaptureLost(const FCaptureLostEvent& E) override
    {
        bDragging=false;
        SLeafWidget::OnMouseCaptureLost(E);
    }
    virtual FReply OnMouseMove(const FGeometry& G,const FPointerEvent& E) override
    {
        auto P=FPanelViewport(G).Local(G,E);
        Hover=Hit(P);
        if(bDragging&&HasMouseCapture()) Drag(P);
        return FReply::Handled();
    }
    virtual FReply OnMouseButtonUp(const FGeometry&,const FPointerEvent&) override
    {
        bDragging=false;
        return FReply::Handled().ReleaseMouseCapture();
    }
    virtual FReply OnMouseWheel(const FGeometry&,const FPointerEvent& E) override
    {
        if(auto* M=State.Get())M->Step(E.GetWheelDelta()*10.f);
        return FReply::Handled();
    }
    virtual FReply OnKeyDown(const FGeometry&,const FKeyEvent& Event) override
    {
        if(auto* M=State.Get())
        {
            auto K=Event.GetKey();
            if(K==EKeys::Left||K==EKeys::LeftBracket)M->Step(-10.f);
            else if(K==EKeys::Right||K==EKeys::RightBracket)M->Step(10.f);
            else if(!Event.IsRepeat())
            {
                if(K==EKeys::T||K==EKeys::Enter||K==EKeys::Escape||K==EKeys::Tab) M->ClosePanel();
                else if(K==EKeys::BackSpace)M->ClosePanel(true);
                else if(K==EKeys::U)M->SetAutomatic(!M->IsAutomatic());
                else if(K==EKeys::Y||K==EKeys::Down)M->SetMode(M->Mode()+1);
                else if(K==EKeys::Up) M->SetMode(M->Mode()-1);
                else if(K==EKeys::P||K==EKeys::SpaceBar)M->PlayPause();
                else if(K==EKeys::R)M->ResetDay();
            }
        }
        return FReply::Handled();
    }
private:
    TWeakObjectPtr<USchoolClimate> State;
    int Hover=-1;
    bool bDragging=false;
};

void USchoolClimate::MountUI()
{
    if(auto* V=GetWorld()->GetGameViewport())
    {
        Panel=SNew(SCampusTime).Model(this);
        V->AddViewportWidgetContent(Panel.ToSharedRef(),121);
    }
}
void USchoolClimate::Input(APlayerController* PC)
{
    // Repeated Pressed messages (including held console input) must not
    // advance multiple presets, or open and immediately close the panel.
    uint32 Down=0, Press=0;
    auto Read=[&](const FKey& K,uint32 Bit)
    {
        const bool Held=PC->IsInputKeyDown(K);
        if(Held) Down|=Bit;
        if(!(PreviousKeys&Bit) && (Held || PC->WasInputKeyJustPressed(K))) Press|=Bit;
    };
    Read(EKeys::T,1); Read(EKeys::Y,2); Read(EKeys::P,4);
    Read(EKeys::LeftBracket,8); Read(EKeys::RightBracket,16);
    PreviousKeys=Down;
    if(Press&1) TogglePanel();
    if(Press&2) {SetMode(Choice+1); Announce();}
    if(Press&4) PlayPause();
    if(Press&8) Step(-30.);
    if(Press&16) Step(30.);
}
void USchoolClimate::TogglePanel()
{
    if(bOpen){ClosePanel();return;}
    if(!Panel.IsValid()) MountUI();
    if(!Panel.IsValid())return;
    auto* PC=GetWorld()->GetFirstPlayerController();
    if(!PC||GetWorld()->IsPaused()) return;
    PreviousChoice=Choice; OldClock=Clock; OldSpeed=Speed; OldResume=ResumeSpeed;
    bOldAutomatic=bAutomatic;
    bOpen=true; Hint=0.f;
    PC->SetIgnoreMoveInput(true); PC->SetIgnoreLookInput(true);
    Panel->SetVisibility(EVisibility::Visible);
    PC->SetShowMouseCursor(true);
    PC->SetInputMode(FInputModeGameAndUI().SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock)
        .SetHideCursorDuringCapture(false).SetWidgetToFocus(Panel));
    FSlateApplication::Get().SetKeyboardFocus(Panel,EFocusCause::SetDirectly);
}
void USchoolClimate::ClosePanel(bool bCancel)
{
    if(!bOpen) return;
    bOpen=false;
    if(bCancel)
    {
        SetMode(PreviousChoice);SetTime(OldClock);SetRate(OldSpeed);ResumeSpeed=OldResume;
        SetAutomatic(bOldAutomatic);
    }
    if(Panel.IsValid()){Panel->ClearHover();Panel->SetVisibility(EVisibility::HitTestInvisible);}
    if(auto* PC=GetWorld()->GetFirstPlayerController())
    {
        PC->SetIgnoreMoveInput(false); PC->SetIgnoreLookInput(false);
        PC->SetShowMouseCursor(false);
        PC->SetInputMode(FInputModeGameOnly());
        // Explicitly release the focus granted to the Slate panel. The input
        // mode request itself can be deferred until after this key-up.
        if(Panel.IsValid() && Panel->HasKeyboardFocus())
            FSlateApplication::Get().SetUserFocusToGameViewport(0,EFocusCause::SetDirectly);
    }
}
// Run only in an explicitly selected, offscreen game. Input travels through
// Slate exactly as it does in the play viewport. No OS cursor is moved.
void USchoolClimate::ProbePanel(const FString& StepName)
{
#if WITH_EDITOR
    if(!bOpen || !Panel.IsValid() || !FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen"))
        || !FParse::Param(FCommandLine::Get(),TEXT("LSCheckPanel"))) return;
    auto& App=FSlateApplication::Get();
    const FGeometry G=Panel->GetCachedGeometry();
    const FPanelViewport V(G);
    bool bKey=false, bHit=false;
    auto Point=[&](double X,double Y){ return FVector2D(G.LocalToAbsolute(V.Position(X,Y))); };
    auto Send=[&](FString Kind,FVector2D P,FVector2D Prev,float Wheel=0.f)
    {
        auto Path=App.LocateWindowUnderMouse(P,App.GetInteractiveTopLevelWindows(),false,0);
        if(!Path.IsValid() || !Path.ContainsWidget(Panel.Get())) return;
        bHit=true;
        const bool Down=Kind==TEXT("down"), Up=Kind==TEXT("up");
        TSet<FKey> Buttons;
        if(Down || Kind==TEXT("move")) Buttons.Add(EKeys::LeftMouseButton);
        const FPointerEvent E(FSlateApplication::CursorPointerIndex,P,Prev,Buttons,
            (Down||Up)?EKeys::LeftMouseButton:EKeys::Invalid,Wheel,FModifierKeysState());
        if(Down) App.RoutePointerDownEvent(Path,E);
        else if(Up) App.RoutePointerUpEvent(Path,E);
        else if(Wheel) App.RouteMouseWheelOrGestureEvent(Path,E);
        else App.RoutePointerMoveEvent(Path,E,false);
    };
    auto Click=[&](double X,double Y)
    {
        auto P=Point(X,Y); Send(TEXT("down"),P,P);
        if(bOpen) Send(TEXT("up"),P,P);
    };
    auto Key=[&](FKey K)
    {
        bKey=App.ProcessKeyDownEvent(FKeyEvent(K,FModifierKeysState(),uint32(0),false,0,0));
        App.ProcessKeyUpEvent(FKeyEvent(K,FModifierKeysState(),uint32(0),false,0,0));
    };
    if(StepName.StartsWith(TEXT("weather")))
        {int32 N=FMath::Clamp(FCString::Atoi(*StepName.Mid(7)),0,5); Click(81+126*(N%3),388+58*(N/3));}
    else if(StepName.StartsWith(TEXT("speed")))
        Click(61+75.6*FMath::Clamp(FCString::Atoi(*StepName.Mid(5)),0,4),270);
    else if(StepName==TEXT("drag"))
    {
        auto First=Point(120.5,207.), Last=Point(305.5,208.);
        Send(TEXT("down"),First,First);
        Send(TEXT("move"),Last,First);
        Send(TEXT("up"),Last,Last);
    }
    else if(StepName==TEXT("wheel")) Send(TEXT("scroll"),Point(190.,201.),Point(190.,201.),1.f);
    else if(StepName==TEXT("reset")) Click(56.,530.);
    else if(StepName==TEXT("program")) Click(172.,341.);
    else if(StepName==TEXT("programkey")) Key(EKeys::U);
    else if(StepName==TEXT("sync")) Click(193.,532.);
    else if(StepName==TEXT("done")) Click(350.,529.);
    else if(StepName==TEXT("outside")) Click(-31.,301.);
    else if(StepName==TEXT("close")) Click(386.,35.);
    else if(StepName==TEXT("right")) Key(EKeys::Right);
    else if(StepName==TEXT("left")) Key(EKeys::Left);
    else if(StepName==TEXT("prev")) Key(EKeys::Up);
    else if(StepName==TEXT("next")) Key(EKeys::Down);
    else if(StepName==TEXT("cancel")) Key(EKeys::BackSpace);
    else if(StepName==TEXT("tab")) Key(EKeys::Tab);
    else if(StepName==TEXT("escape")) Key(EKeys::Escape);
    else if(StepName==TEXT("pause")) Key(EKeys::P);
    else if(StepName==TEXT("return")) Key(EKeys::Enter);
    auto* PC=GetWorld()->GetFirstPlayerController();
    UE_LOG(LogTemp,Display,TEXT("CAMPUS PANEL %s hit %d key %d cursor %d move %d gaze %d focus %d capture %d"),
        *StepName,bHit,bKey,PC&&PC->ShouldShowMouseCursor(),PC&&PC->IsMoveInputIgnored(),
        PC&&PC->IsLookInputIgnored(),Panel->HasKeyboardFocus(),Panel->HasMouseCapture());
#endif
}
void USchoolClimate::Deinitialize()
{
    bLive=false;
    if(auto* R=RainLoop.Get())R->Stop();
    if(auto* F=FanLoop.Get())F->Stop();
    if(Panel.IsValid())
    {
        if(GetWorld())if(auto* V=GetWorld()->GetGameViewport())V->RemoveViewportWidgetContent(Panel.ToSharedRef());
        Panel.Reset();
    }
    Super::Deinitialize();
}
