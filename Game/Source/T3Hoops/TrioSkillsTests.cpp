#include "TrioSkills.h"
#include "ShotOpenness.h"
#include "RulesBake.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"

namespace TrioSkillsTests
{
constexpr float Dt=1.f/60;

struct FCourt
{
    FAutomationTestBase& Test;
    FMatch M;
    int I, Mate, Rival;
    V2 In, Rim;
    FCommands C;

    FCourt(FAutomationTestBase& InTest,FName Hero,int Size,int Slot,int Lane,bool Defense)
        : Test(InTest), I(Slot)
    {
        // Keep real roster data, including both binds. Other players are idle local seats.
        FName Names[]={"val_kovacs","amara_okafor","dani_reyes","mina_takahashi","camille_laurent","freya_lindqvist"};
        for (FName& Name:Names)
            if (Name==Hero) Swap(Name,Names[I]);
        Names[I]=Hero;
        M.Start(-1,119,Names,180,false,FString(),Size);
        M.ConfigureQuickMatch();
        M.LocalTeams=true;
        for (int J:M.Players()) M.Cpu[J]=false;
        Mate=M.Teammates(I)[Lane%(Size-1)];
        Rival=M.Opponents(I)[Lane];
        M.Live=5;
        M.Gain(Defense ? Rival : I);
        Rim=M.Rim(M.Team);
        In=Rim.GetSafeNormal();
        C.Move=In;
        C.PassTarget=Mate;
        for (int J:M.Players())
        {
            auto& P=M.A[J];
            P.Face=M.TeamOf(J)==M.Team ? In : -In;
            P.P=P.Prev=-In*(8.-J*2.)+V2(0,5);
            P.Fuel=40;
            P.Rest=2;
        }
        M.A[I].Mark=Rival;
        M.A[Rival].Mark=I;
        Test.PushContext(FString::Printf(TEXT("%dv%d slot %d mate %d rival %d"),Size,Size,I,Mate,Rival));
    }
    ~FCourt() { Test.PopContext(); }

    void Check(const TCHAR* Label,bool Ok) { Test.TestTrue(Label,Ok); }
    void At(int J,V2 Pos) { M.A[J].P=M.A[J].Prev=Pos; }
    void Reject()
    {
        M.Economy.Power[M.TeamOf(I)]=M.ChargeCost(I,false);
        const int Left=M.TeamUsesLeft(I,false);
        Check(TEXT("Ineligible action keeps charge and team budget"),
              M.Ready(I) && !M.Signature(I,C,Dt) && M.Ready(I) && M.TeamUsesLeft(I,false)==Left);
    }
    bool Start()
    {
        M.Economy.Power[M.TeamOf(I)]=0;
        Check(TEXT("No charge, no start"),!M.Signature(I,C,Dt));
        M.Economy.Power[M.TeamOf(I)]=M.ChargeCost(I,false);
        const int Left=M.TeamUsesLeft(I,false), Other=M.TeamUsesLeft(Rival,false);
        const int Personal=M.RemainingUses(I,false), Ultimate=M.Charge(I,true);
        float Fuel[FMatch::MaxPlayers]{};
        for (int J:M.Players()) Fuel[J]=M.A[J].Fuel;
        if (!Test.TestTrue(TEXT("Accepted earned signature"),M.Ready(I) && M.Signature(I,C,Dt))) return false;
        Check(TEXT("One signature debit only"),M.TeamUsesLeft(I,false)==Left-1 &&
            M.RemainingUses(I,false)==Personal-1 && M.TeamUsesLeft(Rival,false)==Other &&
            !M.Charge(I,false) && M.Charge(I,true)==Ultimate && M.A[I].Fuel==Fuel[I] &&
            M.A[I].Used==M.Id && !M.Signature(I,C,Dt));
        Check(TEXT("Single cue"),M.Star==I && M.Banner==M.Data[I].SignatureName.ToUpper());
        for (int J:M.Players()) if (J!=I)
            Check(TEXT("No bystander spent"),M.A[J].Used!=M.Id && M.A[J].Fuel==Fuel[J]);
        return true;
    }
    void CatchPass()
    {
        M.Elapsed=M.Duration;
        M.PassFlight(1,M.Duration);
    }
    void Contest(bool Jumper)
    {
        const V2 From=M.A[I].P;
        At(Rival,From+In*.5);
        M.A[Rival].Face=-In;
        M.A[Rival].Palm=1;
        Check(TEXT("Single contest"),M.BestContest(I,From,Jumper)==Rival);
        const EFinish Kind=Jumper ? EFinish::Jumper : EFinish::Lay;
        auto Grade=[&](){return M.Grade(I,From,Kind,M.ShotTarget(I),3,false,M.ShotContested(I,From,Jumper));};
        const float Solo=Grade().Pct;
        for (int J:M.Opponents(I))
        {
            At(J,M.A[Rival].P);
            M.A[J].Face=-In;
            M.A[J].Palm=1;
        }
        Check(TEXT("Simultaneous contests do not stack"),Grade().Pct==Solo);
        if (M.A[I].ReadTimer>0)
        {
            M.A[Rival].Velocity={0,2};
            const auto Read=TrioSkills::LeftMargin(M);
            Check(TEXT("Every facing rival projected once"),Read.Mask==M.TeamMask(1-M.Team) &&
                FMath::IsNearlyEqual(Read.Projected[Rival].Y,M.A[Rival].P.Y+.7,.001));
            M.A[Rival].Down=1;
            Check(TEXT("Downed defender excluded"),!(TrioSkills::LeftMargin(M).Mask&(1<<Rival)));
            M.A[Rival].Down=0;
        }
        for (int J:M.Opponents(I)) M.A[J].Face=In;
        Check(TEXT("Turned backs do not contest"),!M.ShotContested(I,From,Jumper) && !TrioSkills::LeftMargin(M).Mask);
        M.A[Rival].Face=-In; // Leave one real closeout at release.
    }
    void SweepContact(int BodySlot)
    {
        const V2 From=M.A[I].P;
        const V2 Dir=M.A[I].Stride;
        At(BodySlot,From+Dir*(M.T.Gap+.15));
        const V2 Body=M.A[BodySlot].P;
        M.Advance(I,1);
        Check(TEXT("Sweep brakes at contact"),!M.A[I].Step && M.A[BodySlot].P==Body &&
            V2::Distance(M.A[I].P,Body)>=M.T.Body-.001 && M.A[I].P!=From);
    }
};

using FPlay=void(*)(FCourt&);

bool Exercise(FAutomationTestBase& Test,FName Hero,bool Defense,FPlay Play)
{
    for (int Size:{2,3})
        for (int Slot=0;Slot<2*Size;++Slot)
            for (int Lane=0;Lane<Size;++Lane)
            {
                FCourt Court(Test,Hero,Size,Slot,Lane,Defense);
                if (!Test.TestTrue(TEXT("Quick Match earned rules enabled"),Court.M.EarnedSpecials())) return false;
                Play(Court);
            }
    return true;
}

#define KIT(Name,Id,Defense) \
    static void Play##Name(FCourt&); \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKit##Name,"T3.TrioSkills." #Name, \
        EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter) \
    bool FKit##Name::RunTest(const FString&) { return Exercise(*this,Id,Defense,Play##Name); } \
    static void Play##Name(FCourt& F)

KIT(Val,"val_kovacs",false)
{
    auto& M=F.M;
    const int I=F.I;
    auto& P=M.A[I];
    F.At(I,F.Rim-F.In*3);
    auto Rating=[&](){return M.Grade(I,P.P,EFinish::Lay,0,3,false,false).Rating;};
    M.Clock=4.1f;
    const float Base=Rating();
    M.Clock=4;
    F.Check(TEXT("Live Wire on her late attempt"),Rating()==Base+M.Data[I].SkillValue);
    F.At(I,F.Rim-F.In*(M.Data[I].SignatureValue+.1));
    F.Reject();
    F.At(I,F.Rim-F.In*6.9);
    F.C.Turbo=true;
    F.Check(TEXT("Earned band uses shared dunk eligibility"),
        M.CanDunk(I,F.C,M.Data[I].SignatureValue,M.SignatureTurboCost(I)));
    if (!F.Start()) return;
    F.Check(TEXT("Blockable Skywire"),M.Phase==EPlay::Dunk && M.Sky && !M.Ultimate && M.Owner==I && !M.PosterLocked);
    auto& Q=M.A[F.Rival];
    Q.Air=M.T.BlockStart+.01f;
    Q.Face=-F.In;
    F.At(F.Rival,P.P+F.In*M.T.HandOffset);
    M.Ball=P.P;
    M.Z=M.T.Hand+M.AirHeight(Q);
    M.Travel(Dt);
    F.Check(TEXT("Live rival blocks the launch"),M.BlockedAttempt && M.Last==F.Rival && !M.Score[M.Team]);
}

KIT(Camille,"camille_laurent",false)
{
    auto& M=F.M;
    auto& P=M.A[F.I];
    F.At(F.I,F.Rim-F.In*3);
    F.Reject();
    F.At(F.I,F.Rim-F.In*7);
    if (!F.Start()) return;
    M.Advance(F.I,.25f);
    F.Check(TEXT("Left Margin read window"),P.ReadTimer==M.Data[F.I].SignatureValue);
    F.Contest(true);
    for (bool Plant:{false,true})
    {
        P.Stationary=Plant ? .5f : .49f;
        M.HandleShot(F.I,{},Dt);
        // Just past her unplanted green half: only Set Square's x1.4 plant covers it.
        const auto W=ShotOpenness::Windows(M,F.I,ShotOpenness::Assumed(M,F.I,P.P,false));
        const float Unplanted=P.Planted ? W.GreenS/ShotOpenness::SetSquareGreen : W.GreenS;
        const auto Grade=M.Grade(F.I,P.P,EFinish::Jumper,M.ShotTarget(F.I)+Unplanted+.005f,0,false,false);
        F.Check(TEXT("Set Square uses only her own plant"),P.Planted==Plant && (Grade.Band==FShotGrade::EBand::Perfect)==Plant);
        P.Cancel();
    }
}

KIT(Dani,"dani_reyes",false)
{
    auto& M=F.M;
    F.At(F.I,F.Rim-F.In*4);
    F.Reject();
    const int Id=M.Id;
    for (int Board:M.TeamPlayers(M.Team))
    {
        M.Phase=EPlay::Loose;
        M.RimHit=true;
        M.Secure(Board);
        if (Board!=F.I) { M.Phase=EPlay::Pass; M.Gain(F.I); }
        F.Check(TEXT("Any retained offensive board"),M.Id==Id && M.BoardAt==M.Live);
        const auto Rating=[&](){return M.Grade(F.I,{},EFinish::Jumper,1,0,false,false).Rating;};
        const float Boost=Rating();
        M.Live+=2.1f;
        F.Check(TEXT("Second Laugh expires"),Boost==Rating()+M.Data[F.I].SkillValue);
    }
    F.At(F.I,F.Rim-F.In*8);
    if (!F.Start()) return;
    M.Shoot();
    F.Check(TEXT("Personal bank attempt"),M.Bank && M.Owner==F.I && M.Points==3 && M.Economy.Direct && !M.Ultimate);
    M.Basket();
    F.Check(TEXT("No self funding"),!M.Charge(F.I,false));
}

KIT(JiYeon,"ji_yeon_park",false)
{
    auto& M=F.M;
    auto& P=M.A[F.I];
    F.At(F.I,{});
    F.At(F.Rival,F.In);
    F.Reject();
    F.C.Move={0,1};
    const TrioSkills::FEvent Exit{TrioSkills::EEvent::FalseExit,F.I,F.Rival,M.Team,M.Id};
    const int Help=M.Teammates(F.Rival)[0];
    F.At(Help,F.In*.8);
    F.Check(TEXT("Closer help cannot take the mark"),TrioSkills::ResolveTarget(M,Exit)==F.Rival);
    M.A[F.Rival].Face=F.In;
    F.Check(TEXT("Back turned denies False Exit"),TrioSkills::ResolveTarget(M,Exit)==INDEX_NONE);
    F.Reject();
    F.Check(TEXT("Rejected feint leaves no tell"),!P.Step && !P.Cross && !P.Delay);
    M.A[F.Rival].Face=-F.In;
    M.A[F.Rival].Down=1;
    F.Reject();
    M.A[F.Rival].Down=0;
    F.At(F.Rival,F.In*(M.Data[F.I].SignatureRadiusM+.1));
    F.Reject();
    F.At(F.Rival,F.In*M.Data[F.I].SignatureRadiusM);
    if (!F.Start()) return;
    F.Check(TEXT("Dispatch retains the original mark over closer help"),P.Victim==F.Rival);
    P.Mark=Help;
    for (int J:M.Opponents(F.I)) M.A[J].P=P.Destination+F.C.Move*.3;
    M.Advance(F.I,.31f);
    for (int J:M.Players())
        F.Check(TEXT("Only the original mark bites"),M.A[J].Slow==(J==F.Rival ? M.Data[F.I].SignatureValue : 0));
    P.MoveClip="OB_Quick_L";
    P.CrossAge=M.MoveTiming(P.MoveClip).ChainCancelStartS;
    FCommands Chain;
    Chain.Flick=-F.In;
    M.Passives=false;
    F.Check(TEXT("No chain without Curtain Call"),!M.TryChain(F.I,Chain));
    M.Passives=true;
    F.Check(TEXT("Curtain Call"),M.TryChain(F.I,Chain));
    for (int J:M.Opponents(F.I))
        F.Check(TEXT("Chain stops even a rush"),!M.CanPoke(J,P.P,0,true));
}

KIT(Amara,"amara_okafor",true)
{
    auto& M=F.M;
    auto& P=M.A[F.I];
    // Let either opposing outlet catch just outside the ordinary contest.
    // Only facing the actual catch should extend reach to hands-up range.
    for (int Receiver:M.Teammates(F.Rival))
    for (bool Facing:{false,true})
    {
        FMatch Catch=M;
        auto& Guard=Catch.A[F.I];
        auto& Runner=Catch.A[Receiver];
        const float Gap=(M.T.ContestRadius+M.T.HandRange)*.5f;
        Runner.P=F.Rim-F.In*2;
        Guard.P=Runner.P+F.In*Gap;
        Guard.Face=Facing ? -F.In : F.In;
        Catch.Phase=EPlay::Pass;
        Catch.PassReceiver=Receiver;
        Catch.Gain(Receiver);
        F.Check(TEXT("High Hands only meets a facing paint catch"),
            Guard.Palm==(Facing ? M.T.PalmTime : 0.f) &&
            Catch.ShotContested(Receiver,Runner.P,false)==Facing);
        F.Check(TEXT("No automatic strip, debit or lock"),Catch.Owner==Receiver &&
            Guard.Free() && !Guard.Plant && !Guard.Stun && !Runner.Stun &&
            Catch.TeamUsesLeft(F.I,false)==M.TeamUsesLeft(F.I,false));
        if (!Facing) continue;
        FMatch Delay=Catch;
        Delay.Step(Dt,{});
        const float Left=TrioSkills::HighHands(Delay,F.I);
        F.Check(TEXT("Hand time counts down without input"),Left>0 && Left<M.T.PalmTime &&
            Delay.A[F.I].Palm==Left && Delay.ShotContested(Receiver,Delay.A[Receiver].P,false));
        FMatch Loose=Delay;
        Loose.Phase=EPlay::Loose;
        Loose.Gain(Receiver);
        F.Check(TEXT("Recovery is not a catch"),!TrioSkills::HighHands(Loose,F.I) &&
            !Loose.A[F.I].Palm && !Loose.ShotContested(Receiver,Loose.A[Receiver].P,false));
        for (int Tick=0;Tick<M.T.PalmTime/Dt+1;++Tick) Delay.Step(Dt,{});
        F.Check(TEXT("Wait out High Hands"),!TrioSkills::HighHands(Delay,F.I) &&
            !Delay.A[F.I].Palm && Delay.Owner==Receiver);
        Guard.Plant=M.T.PlantTime;
        const int Id=Catch.Id;
        Catch.Data[Receiver].Power=Catch.Data[F.I].Power;
        Catch.Sweep(Receiver,F.In*Gap,.2f);
        F.Check(TEXT("Equal power leaves Amara upright and preserves control"),
            !Guard.Stun && Guard.Bowl.Resolved && !Runner.Stun && Catch.Owner==Receiver && Catch.Id==Id &&
            Catch.Phase==EPlay::Carry && !Runner.Turnovers);
    }
    M.Phase=EPlay::Shot;
    M.ReboundSpot=F.Rim;
    F.At(F.I,{});
    F.Reject();
    F.At(F.I,F.Rim-F.In*.3);
    F.At(F.Rival,P.P-F.In*.8);
    P.Brace=true;
    P.Stationary=.39f;
    M.Glass(M.T.SealTime+.01f);
    const float Base=P.Rank, RivalRank=M.A[F.Rival].Rank;
    P.Stationary=.4f;
    M.Glass(Dt);
    F.Check(TEXT("Bedrock only improves Amara's seal"),P.Sealed && P.Rank>Base && RivalRank==M.A[F.Rival].Rank);
    if (!F.Start()) return;
    F.Check(TEXT("Roofline vertical block"),P.Roof && P.Air && P.Stride.IsNearlyZero());
    float Gap=0;
    const FVector Shot(P.P,M.T.Hand);
    const float WithRoof=M.HandGap(F.I,P,Shot,Shot,false,Gap);
    const float ExtraReach=Gap-WithRoof;
    P.Roof=false;
    const float WithoutRoof=M.HandGap(F.I,P,Shot,Shot,false,Gap);
    F.Check(TEXT("Roofline extends normal reach"),
        FMath::IsNearlyEqual(ExtraReach-(Gap-WithoutRoof),M.Data[F.I].SignatureValue,.001f));
}

KIT(Mina,"mina_takahashi",true)
{
    auto& M=F.M;
    const int I=F.I;
    F.At(F.Rival,{});
    F.At(I,F.In*4);
    F.Reject();
    F.At(I,F.In*1.6);
    if (!F.Start()) return;
    const int Id=M.Id;
    M.A[I].SkillHands=true; // Exercise the winning draw and its original-target restriction.
    FMatch Escape=M;
    const int Other=M.Teammates(F.Rival)[0];
    Escape.A[Other].P={};
    Escape.Owner=Other;
    Escape.Steal(I);
    F.Check(TEXT("Changed carrier escapes, no Quick Fuse"),Escape.Owner==Other && Escape.A[I].Whiff && Escape.A[I].Fuel==40);
    M.Advance(I,1);
    F.Check(TEXT("Only Mina's strip pays Quick Fuse"),M.Owner==I && M.Id==Id+1 &&
        M.A[I].Fuel==40+M.Data[I].SkillValue && !M.Charge(I,true) && M.A[F.Mate].Fuel==40);
}

KIT(Soraia,"soraia_vance",true)
{
    auto& M=F.M;
    const int I=F.I;
    const int Target=M.Teammates(F.Rival)[M.Teammates(I).Find(F.Mate)];
    F.At(F.Rival,-F.In*3);
    F.At(Target,F.In*3);
    F.At(I,{});
    F.Reject();
    M.BeginPass(F.Rival,false,{},Target);
    F.C.Move={0,1};
    if (!F.Start()) return;
    FMatch Miss=M;
    Miss.Advance(I,1);
    F.Check(TEXT("Miss locks, no First Read"),Miss.A[I].Lock>0 && !Miss.A[I].Buff);
    M.A[I].SkillHands=true; // Passive reward is conditional on a winning draw.
    F.CatchPass();
    F.Check(TEXT("Only winning interceptor gets First Read"),M.Owner==I && M.A[I].Buff==2 && !M.A[F.Mate].Buff);
    // Soraia can replace a chest pass with a bounce. Compare the same lane.
    FMatch Plain=M;
    Plain.A[I].Buff=0;
    Plain.BeginPass(I,false,{},F.Mate);
    M.BeginPass(I,false,{},F.Mate);
    F.Check(TEXT("First Read consumed on one outlet"),M.PassReceiver==F.Mate && !M.A[I].Buff &&
        FMath::IsNearlyEqual(M.PassRate,Plain.PassRate*(1+M.Data[I].SkillValue/100),.001f));
}

KIT(Freya,"freya_lindqvist",true)
{
    auto& M=F.M;
    F.At(F.I,F.Rim-F.In*2);
    F.Reject();
    M.Phase=EPlay::Shot;
    M.ReboundSpot=F.Rim;
    M.A[F.I].Sealed=true;
    if (!F.Start()) return;
    F.Check(TEXT("Clear Deck drops the seal"),!M.A[F.I].Sealed);
    const FHooper Before=M.A[F.I];
    F.SweepContact(F.Rival);
    M.A[F.I]=Before;
    F.At(F.Rival,{0,5});
    F.SweepContact(F.Mate);
    auto Board=[&](){ M.Phase=EPlay::Loose; M.RimHit=true; M.Secure(F.I); };
    FMatch Clamped=M;
    Clamped.A[F.Mate].Fuel=M.T.MaxTurbo-1;
    Clamped.Phase=EPlay::Loose;
    Clamped.RimHit=true;
    Clamped.Secure(F.I);
    F.Check(TEXT("Share respects turbo cap"),Clamped.A[F.Mate].Fuel==M.T.MaxTurbo);
    Board();
    const int Id=M.Id;
    Board();
    float Restored=0;
    for (int J:M.Players())
    {
        const float Gain=M.A[J].Fuel-40;
        F.Check(TEXT("Each teammate once, no self or rival"),Gain==(M.IsTeammate(F.I,J) ? M.Data[F.I].SkillValue : 0));
        Restored+=Gain;
    }
    F.Check(TEXT("Retained board shares one budget"),Id==M.Id &&
        Restored==M.Teammates(F.I).Num()*M.Data[F.I].SkillValue);
}

KIT(Sina,"sina_taufa",false)
{
    auto& M=F.M;
    auto& P=M.A[F.I];
    F.At(F.I,F.Rim-F.In*4);
    F.Reject();
    P.Near=.95f;
    M.Step(Dt,{});
    F.Check(TEXT("Gap breaks Low Tide"),!P.Near && !P.Buff);
    F.At(F.Rival,P.P+F.In*1.25);
    P.Near=.98f;
    for (int J:M.Opponents(F.I)) F.At(J,P.P+F.In*1.25);
    M.Step(Dt,{});
    F.Check(TEXT("Three rivals advance one timer"),P.Near<1 && !P.Buff);
    F.At(F.Rival,P.P+F.In*1.25);
    M.Step(Dt,{});
    F.Check(TEXT("Continuous pressure grants one buff"),P.Buff>0);
    if (!F.Start()) return;
    F.Contest(false);
    M.Act(F.I,{},.56f);
    F.Check(TEXT("Fault Line uses live contest and consumes Low Tide"),M.Contested && M.Scoop && !P.Buff &&
        M.ShotRating==M.Data[F.I].Finish+M.Data[F.I].SkillValue && M.Economy.Direct);
}

KIT(Ishani,"ishani_menon",false)
{
    auto& M=F.M;
    F.At(F.I,{});
    F.Reject();
    for (int J:M.Teammates(F.I))
    {
        F.At(J,F.Rim-F.In*5+V2(0,J==F.Mate ? 1 : -1));
        M.A[J].Velocity=F.In*2;
    }
    for (bool Help:{false,true})
    {
        FMatch Finish=M;
        auto& Cutter=Finish.A[F.Mate];
        Cutter.P=F.Rim-F.In*2;
        if (Help) Finish.A[F.Rival].P=Finish.A[F.Rival].Prev=F.Rim;
        if (!F.Test.TestTrue(TEXT("Close cutter eligible"),Finish.Signature(F.I,F.C,Dt))) return;
        Finish.Elapsed=Finish.Duration;
        Finish.PassFlight(1,Finish.Duration);
        F.Check(TEXT("Only the open receiver launches"),Finish.Owner==F.Mate &&
            Finish.Phase==(Help ? EPlay::Carry : EPlay::Dunk) && !Finish.Ultimate);
    }
    if (!F.Start()) return;
    F.Check(TEXT("Skyline locks requested cutter"),M.PassReceiver==F.Mate && M.PoweredPass && M.LobFlight);
    F.CatchPass();
    F.Check(TEXT("Actual catcher and passer"),M.Owner==F.Mate && M.Passer==F.I && M.Phase==EPlay::Carry);
    const auto Rating=[&](){return M.Grade(F.Mate,M.A[F.Mate].P,EFinish::Jumper,1,0,false,false).Rating;};
    const float Boost=Rating();
    M.Owner=F.I;
    F.Check(TEXT("A previous catcher cannot keep Sightline"),Boost==Rating()+M.Data[F.I].SkillValue);
    M.Owner=F.Mate;
    for (int J:M.Teammates(F.I)) if (J!=F.Mate)
    {
        M.A[J].Caught=0;
        const auto Other=M.Grade(J,M.A[J].P,EFinish::Jumper,1,0,false,false);
        M.A[J].Caught=2;
        F.Check(TEXT("Earlier passer cannot inherit Sightline"),
            Other.Rating==M.Grade(J,M.A[J].P,EFinish::Jumper,1,0,false,false).Rating);
    }
    M.A[F.Mate].Caught=1.51f;
    F.Check(TEXT("Sightline expires"),Boost==Rating()+M.Data[F.I].SkillValue);
    M.A[F.Mate].Caught=0;
    M.Phase=EPlay::Shot;
    M.Points=2;
    M.Basket();
    F.Check(TEXT("Powered assist pays no charge"),!M.Charge(F.I,true) && M.Score[M.TeamOf(F.I)]==2);
}

KIT(Luana,"luana_ferraz",false)
{
    auto& M=F.M;
    auto& P=M.A[F.I];
    F.At(F.I,-F.In*4);
    M.Takeaway=-100;
    F.Reject();
    M.Takeaway=M.ControlAt;
    FMatch Inbound=M;
    Inbound.Restart(M.Team,true);
    Inbound.Gain(F.I);
    F.Check(TEXT("Retained inbound does not carry a stop through the dead ball"),
        !Inbound.AfterLiveStop(M.Data[F.I].SignatureWindowS));
    M.Live=M.Takeaway+M.Data[F.I].SignatureWindowS+.1f;
    F.Reject();
    F.At(F.I,F.Rim-F.In*6);
    M.Live=M.ControlAt+5;
    F.Reject();
    auto Sprint=[&](float Age)
    {
        M.Live=M.ControlAt+Age;
        F.C.Turbo=true;
        P.Fuel=40;
        M.Act(F.I,F.C,.1f);
        return 40-P.Fuel;
    };
    const float Full=Sprint(5);
    const float Reduced=Sprint(3);
    FMatch Defense=M;
    Defense.Gain(F.Rival);
    Defense.A[F.I].Fuel=40;
    Defense.Act(F.I,F.C,.1f);
    F.Check(TEXT("No Head Start on an opponent's gain"),FMath::IsNearlyEqual(40-Defense.A[F.I].Fuel,Full,.001f));
    F.Check(TEXT("Head Start uses team gain time"),Full>0 && FMath::IsNearlyEqual(Reduced,Full*.5f,.001f));
    if (!F.Start()) return;
    FMatch Drive=M;
    auto& Defender=Drive.A[F.Rival];
    Defender.P=P.P+P.Stride*(M.T.Gap+.15);
    Defender.Plant=M.T.PlantTime;
    const auto Start=P.P;
    Drive.Advance(F.I,.1f);
    const auto& Runner=Drive.A[F.I];
    F.Check(TEXT("Afterburn goes through a planted rival once without losing the ball"),
        Defender.Stun>0 && !Runner.Stun && Runner.Step>0 && (Runner.P-Start|P.Stride)>.15 &&
        Drive.Owner==F.I && Drive.Id==M.Id && Drive.Phase==EPlay::Carry && !Runner.Turnovers);
    // Teammates remain solid and cannot be knocked down.
    F.SweepContact(F.Mate);
}

KIT(Tala,"tala_dizon",false)
{
    auto& M=F.M;
    F.At(F.I,{});
    F.Reject();
    auto Land=[&](int J)
    {
        M.A[J].Air=M.T.Jump-.001f;
        M.Act(J,{},Dt);
    };
    Land(F.Rival);
    F.Check(TEXT("No distant Paper Wings"),!M.A[F.I].Buff);
    F.At(F.I,F.Rim-F.In*4);
    F.At(F.Rival,M.A[F.I].P+F.In*1.5);
    M.A[F.Rival].Air=M.T.Jump-.001f;
    M.RecordBlock(F.Rival);
    Land(F.Rival);
    F.Check(TEXT("Landing after a block cannot grant Paper Wings"),
        !M.A[F.I].Buff && !M.A[F.Rival].JumpBlocked);
    for (int J:M.Opponents(F.I))
    {
        F.At(J,M.A[F.I].P+F.In*1.5);
        Land(J);
    }
    F.Check(TEXT("One Paper Wings window"),M.A[F.I].Buff==1.5f);
    if (!F.Start()) return;
    F.Contest(true);
    M.Shoot();
    F.Check(TEXT("Lantern Drop spends one bonus"),M.Contested && M.Floater && M.Points==2 && !M.A[F.I].Buff &&
        M.ShotRating==M.Data[F.I].Finish+M.Data[F.I].SkillValue && !M.Ultimate);
}

KIT(Defne,"defne_aksoy",true)
{
    auto& M=F.M;
    auto& P=M.A[F.I];
    F.At(F.Rival,{});
    F.At(F.I,F.In*5);
    F.Reject();
    F.At(F.I,F.In*2.5);
    M.A[F.Rival].Velocity={0,1};
    M.Step(Dt,{});
    F.Check(TEXT("One sample is no reversal"),!P.Buff);
    M.A[F.Rival].Velocity={0,-1};
    M.Step(Dt,{});
    F.Check(TEXT("Mirror Step sees actual carrier"),P.Buff>0);
    if (!F.Start()) return;
    F.At(F.Mate,P.P+P.Stride*.9);
    M.Advance(F.I,1);
    F.Check(TEXT("Eclipse plants at first contact"),P.Arm>0 && !P.Step &&
        V2::Distance(P.P,M.A[F.Mate].P)>=M.T.Body-.001);
}

KIT(Nadege,"nadege_pierre_louis",true)
{
    auto& M=F.M;
    auto& P=M.A[F.I];
    F.At(F.Rival,{});
    auto Sprint=[&](double Ahead)
    {
        F.At(F.I,F.In*Ahead);
        P.Fuel=40;
        F.C.Turbo=true;
        M.Act(F.I,F.C,.1f);
        return 40-P.Fuel;
    };
    const float Full=Sprint(3);
    const float Chase=Sprint(-3);
    F.Check(TEXT("Hunter's Mark requires trailing"),Full>0 && FMath::IsNearlyEqual(Chase,Full*.7f,.001f));
    F.Reject();
    M.A[F.Rival].Velocity=F.In*2;
    for (EPlay Phase:{EPlay::Pass,EPlay::Loose})
    {
        M.Phase=Phase;
        F.Reject();
        F.Check(TEXT("No discount for trailing the previous handler"),
            FMath::IsNearlyEqual(Sprint(-3),Full,.001f));
    }
    M.Phase=EPlay::Carry;
    if (!F.Start()) return;
    F.Check(TEXT("Talon Swoop tracks the runner"),P.Chasing>0 && P.Air && (P.Stride|F.In)>0);
    M.Act(F.I,{},1);
    F.Check(TEXT("Missed swoop recovers"),P.Lock>0 && !P.Chasing && M.Owner==F.Rival);
}

KIT(Saran,"saran_batbayar",true)
{
    auto& M=F.M;
    F.At(F.Rival,{});
    F.At(F.I,F.In*.9);
    F.Reject();
    F.At(F.Mate,{0,-2});
    if (!F.Start()) return;
    F.Check(TEXT("Hex on opposing handler"),M.HexTeam==M.TeamOf(F.Rival) && M.Hex==M.A[F.Rival].P &&
        M.HexDuration==M.Data[F.I].SignatureValue);
    for (int J:M.Teammates(F.I)) F.At(J,{0,-2});
    M.Step(Dt,{});
    M.Step(Dt,{});
    const int Id=M.Id;
    const int New=M.Teammates(F.Rival)[0];
    M.Phase=EPlay::Loose;
    M.Gain(New);
    F.At(New,{});
    M.Step(Dt,{});
    F.Check(TEXT("Heavy Hedge once across same-side recovery"),M.Id==Id && M.A[F.I].Passive &&
        M.A[F.Rival].Fuel==40-M.Data[F.I].SkillValue && M.A[New].Fuel==40);
}

KIT(Nour,"nour_el_sayed",false)
{
    auto& M=F.M;
    F.At(F.I,-F.In*4);
    M.Takeaway=-100;
    F.Reject();
    M.Takeaway=M.Live;
    F.At(F.I,F.In*3);
    F.Reject();
    F.At(F.I,-F.In*4);
    for (int J:M.Teammates(F.I)) F.At(J,V2(0,J==F.Mate ? 1 : -1));
    for (int J:M.Teammates(F.I)) M.A[J].Down=1;
    F.Reject();
    for (int J:M.Teammates(F.I)) M.A[J].Down=0;
    if (!F.Start()) return;
    const TrioSkills::FEvent Release{TrioSkills::EEvent::OutletRelease,F.I,F.Mate,M.Team,M.Id};
    F.Check(TEXT("Committed outlet"),TrioSkills::ResolveTarget(M,Release)==F.Mate);
    FMatch Lost=M;
    Lost.A[F.Mate].Down=1;
    Lost.Act(F.I,{},.2f);
    F.Check(TEXT("Lost target cannot redirect"),Lost.Phase==EPlay::Carry && Lost.Owner==F.I &&
        !Lost.A[F.I].Feed && !Lost.A[F.I].Wind && !Lost.Ready(F.I));
    M.Act(F.I,{},.2f);
    F.Check(TEXT("Riptide locks one receiver"),M.PassReceiver==F.Mate && M.PoweredPass);
    F.CatchPass();
    for (int J:M.Players())
        F.Check(TEXT("Only catcher gains turbo"),M.A[J].Fuel==(J==F.Mate ? 40+M.Data[F.I].SignatureValue : 40));
    F.Check(TEXT("Pass ownership"),M.Owner==F.Mate && M.Passer==F.I);
    M.Phase=EPlay::Shot;
    M.Points=2;
    FMatch Late=M;
    Late.Live+=4.1f;
    Late.Basket();
    F.Check(TEXT("No late recovery"),Late.A[F.I].Fuel==40);
    M.Basket();
    F.Check(TEXT("Second Wave for either scorer, no powered assist charge"),
        M.A[F.I].Fuel==40+M.Data[F.I].SkillValue && !M.Charge(F.I,true));
}
#undef KIT

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKitLifetime,"T3.TrioSkills.ControlAndOvertime",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FKitLifetime::RunTest(const FString&)
{
    for (int Size:{2,3})
    {
        FCourt F(*this,"defne_aksoy",Size,2*Size-1,0,true);
        auto& M=F.M;
        auto& P=M.A[F.I];
        const int Id=M.Id;
        M.Economy.Power[M.TeamOf(F.I)]=M.ChargeCost(F.I,false);
        M.SpendSpecial(F.I,false);
        const int Left=M.TeamUsesLeft(F.I,false);
        P.Passive=true;
        P.Buff=1;
        P.PriorSide=1;
        TrioSkills::OnBasketballEvent(M,{TrioSkills::EEvent::Gain,M.Owner,M.Owner,M.Team,Id-1});
        TestEqual(TEXT("Stale callback ignored"),P.PriorSide,1.f);
        for (EPlay Phase:{EPlay::Pass,EPlay::Loose})
        {
            for (auto& Q:M.ActiveAthletes()) Q.PriorSide=Q.Near=Q.ReadTimer=1;
            M.Phase=Phase;
            M.Gain(M.Teammates(M.Owner).Last());
            for (const auto& Q:M.ActiveAthletes())
                TestTrue(TEXT("New dribble clears all observations"),!Q.PriorSide && !Q.Near && !Q.ReadTimer);
            TestTrue(TEXT("Same-side gain retains ID, bonus and lock"),M.Id==Id && P.Buff==1 && P.Passive && P.Used==Id);
        }
        P.Arm=P.Slow=P.Stationary=1;
        P.Planted=true;
        M.HexTeam=M.Team;
        M.HexDuration=1;
        M.Time=0;
        M.Horn();
        TestTrue(TEXT("Overtime re-arms passive, retains spend"),M.OT && M.Id==Id+1 && !P.Passive &&
            M.TeamUsesLeft(F.I,false)==Left);
        TestTrue(TEXT("No regulation effects in OT"),!P.Buff && !P.Slow && !P.Arm && !P.Stationary &&
            !P.Planted && !M.HexDuration && M.HexTeam==INDEX_NONE);
        M.Start(-1,119,nullptr,180,false,FString(),Size);
        M.ConfigureQuickMatch();
        TestTrue(TEXT("Rematch discards all effects and spends"),M.TeamPower(M.TeamOf(F.I))==0 &&
            P.Used<0 && !P.Passive && !P.Buff && !P.PriorSide && !M.HexDuration);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKitSource,"T3.TrioSkills.AuthoredRows",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FKitSource::RunTest(const FString&)
{
    FString Json;
    if (!FFileHelper::LoadFileToString(Json,*(FPaths::ProjectDir()/TEXT("../design/ABILITIES_V2.json")))) return false;
    // Bake exactly as -Tables does, so authored counter names resolve to their primaries.
    auto* Source=NewObject<UDataTable>();
    const auto* Live=LoadObject<UDataTable>(nullptr,TEXT("/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2"));
    if (!Live || BakeRoster(*Source,Json).Num() || Source->GetRowMap().Num()!=26) return false;
    for (FName Name:Source->GetRowNames())
    {
        const auto* A=Source->FindRow<FAthleteRow>(Name,TEXT("Design"));
        const auto* B=Live->FindRow<FAthleteRow>(Name,TEXT("Live"));
        // Compare all fields, including the replacement move and its counterplay.
        TestTrue(Name.ToString(),A && B && FAthleteRow::StaticStruct()->CompareScriptStruct(A,B,0));
    }
    return true;
}
}
#endif
