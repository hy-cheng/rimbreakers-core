#include "Match.h"
#include "SpinSupport.h"
#include "AITravel.h"
#include "DunkFlight.h"

void FLayupTiming::Load()
{
    auto Read=[](const TCHAR* Key,float& Value)
    {
        GConfig->GetFloat(TEXT("LayupTiming"),Key,Value,GGameIni);
        Value=FMath::Max(Value,0.f);
    };
    Read(TEXT("ShortS"),ShortS);
    Read(TEXT("LongS"),LongS);
    ShortS=FMath::Clamp(ShortS,.60f,.90f);
    LongS=FMath::Clamp(LongS,ShortS,.90f);
    Read(TEXT("Peak"),Peak);
    Read(TEXT("Window"),Window);
    Read(TEXT("Penalty"),Penalty);
    Read(TEXT("Average"),Average);
    Read(TEXT("SlowError"),SlowError);
    Read(TEXT("FastError"),FastError);
    Peak=FMath::Clamp(Peak,.5f,.95f);
}

float FLayupTiming::Quality(float Age,float Span) const
{
    const float Offset=Age-Span*Peak;
    const float Side=Span*(Offset<0 ? Peak : 1-Peak);
    const float Half=FMath::Min(Window,Side*.6f);
    return 1-FMath::SmoothStep(Half,Side,FMath::Abs(Offset));
}

float FLayupTiming::Chance(float Base,float Age,float Span,float Floor) const
{
    // Base already includes distance, Finish, contest and caps. Perfect preserves it.
    return FMath::Max(Floor,Base-(Age<0 ? Average : Penalty*(1-Quality(Age,Span))));
}

float DunkFlight::RunningPlant(const FMatch& M)
{
    constexpr float Base=6.f/26;
    if (M.DunkIndex>=0 || M.DunkRunRate<=1 || M.Duration<=0) return Base;
    const float Speed=M.DunkRunRate*M.Distance/M.Duration;
    // A long approach uses a quick plant. On short entries reserve at least
    // 56% of the distance for flight so the runner lifts before the hoop.
    const float Run=FMath::SmoothStep(3.5f,6.5f,Speed)*FMath::SmoothStep(2.f,2.3f,float(M.Distance));
    return FMath::Min(FMath::Lerp(Base,.11f,Run),.44f/M.DunkRunRate);
}

float FMatch::DunkProgress(float U) const
{
    // Carry the run through launch (6 of 26 frames). On very short starts
    // reserve the last fifth of the distance for the airborne hand-off.
    const float Rate=DunkRunRate;
    if (Rate<=1) return U;
    const float Run=.25f*(DunkFlight::RunningPlant(*this)/(6.f/26));
    const float Lift=FMath::Min(DunkFlight::PowerBeat(*this,Run,.35f),.8f/Rate);
    if (U<=Lift) return Rate*U;
    // A rational ease matches the incoming speed at lift and reaches the
    // rim at the original contact time without overshooting or reversing.
    const float Left=1-Rate*Lift;
    const float Tail=(U-Lift)/(1-Lift);
    return 1-Left*(1-Tail)/(1-Tail+Rate*(U-Lift)/Left);
}

// Predicting the runner and moving the actual runner share the same ground
// and flight clocks. No shot meter, controller input or future contact here.
HoopsAI::FGatherStride HoopsAI::GatherStride(const FMatch& M,int I,const FHooper& P,float BeforeS)
{
    const auto& Profile=M.MoveTiming(P.MoveClip);
    const float LeadEnd=P.LeadS>0 ? P.LeadEnd(Profile) : 0.f;
    const float LeadFraction=LeadEnd>0 ? FMath::Min(P.LayElapsed/LeadEnd,1.f) : 0.f;
    const float Lift=P.LeadS+Profile.LaneOpenS/P.GroundRate;
    const float Next=P.LayElapsed<Lift ? (P.LayElapsed-P.LeadS*LeadFraction)*P.GroundRate :
        FMath::Lerp(Profile.LaneOpenS,Profile.LayTime,
            (P.LayElapsed-Lift)/FMath::Max(.0001f,P.LaySpan-Lift));
    const float Step=FMath::Clamp(Next-P.Lay,0.f,Profile.LayTime-P.Lay);
    V2 Change=Profile.Root.IsEmpty() ? V2(Step/Profile.LayTime,0) : Profile.Travel(P.Lay+Step)-Profile.Travel(P.Lay);
    if (!P.RunIn.IsNearlyZero() && !Profile.Root.IsEmpty())
    {
        // Keep the two plants on their authored frames. A running euro must
        // spend one travel budget, not stack a drive on top of its root peaks.
        // One scale for both cuts also brings the release back to centre.
        double MaxSlope=0;
        for (int K=1;K<Profile.Root.Num();++K)
            MaxSlope=FMath::Max(MaxSlope,FMath::Abs(Profile.Root[K].Y-Profile.Root[K-1].Y)*(Profile.Root.Num()-1));
        if (P.MoveClip=="OB_Euro_Step" && Next>Profile.LaneOpenS)
        {
            // Keep both authored cuts on the floor. In flight drift along
            // the chord to the release instead of steering back midair.
            auto Side=[&](float Age)
            {
                if (Age<=Profile.LaneOpenS) return Profile.Travel(Age).Y;
                return Profile.Travel(Profile.LaneOpenS).Y*
                    FMath::Max(0.f,Profile.LayTime-Age)/(Profile.LayTime-Profile.LaneOpenS);
            };
            Change.Y=Side(Next)-Side(P.Lay);
        }
        Change.X=Step/Profile.LayTime;
        if (MaxSlope>.5) Change.Y*=.5/MaxSlope;
    }
    // Match the actual entry velocity, spend the necessary braking on
    // the last planted step and keep horizontal velocity in flight. Solve
    // for a braking window W such that brake*W*(flight+W/2) absorbs the
    // excess travel. Short approaches may require the entire plant.
    const float Early=LeadEnd>0 ? (LeadEnd-P.LeadS)*P.GroundRate : 0.f;
    const double Ground=Lift-LeadEnd, Flight=P.LaySpan-Lift;
    const double Pace=P.TravelM*P.GroundRate/FMath::Max(.0001f,Profile.LayTime-Early);
    const bool Euro=P.MoveClip=="OB_Euro_Step" && Ground>.0001 && Flight>0 && P.TravelM>.0001f;
    double Entry=LeadEnd<=0 && Profile.Root.IsEmpty() ? FMath::Max(Pace,P.RunIn.Size()) : Pace;
    if (Euro)
    {
        // GroundRate maps markers, not metres per second. Match ApproachAt
        // at the handoff, or the actual downhill component on a direct cut.
        Entry=FMath::Max(0.,P.RunIn|P.Lean);
        if (LeadEnd>0)
            Entry=M.HumanControlled(I) || M.Basics ? P.LeadM/LeadEnd :
                HoopsAI::PushSpeed(M,I,Entry,M.Speed(I,P.LeadTurbo),LeadEnd,P.LeadTurbo);
    }
    const double Excess=Entry*(Ground+Flight)-P.TravelM;
    double Window=0, Brake=0;
    if (Euro)
    {
        // Start loading at the gather. Integrate a linear change of speed
        // over W, then coast to release. Limit W to the travel budget at entry
        // pace so even a short gather reserves forward travel for flight.
        Window=Ground;
        if (Excess>0)
            Window=FMath::Min(Ground,FMath::Min(Entry/M.Braking(I),P.TravelM/Entry));
        Brake=Excess/(Window*(Ground+Flight-.5*Window));
    }
    else if (Excess>.0001 && Ground>.0001 && Flight>.0001 && P.TravelM>.0001f &&
        !P.RunIn.IsNearlyZero() && !M.Basics && !M.HumanControlled(I))
    {
        Window=FMath::Min(Ground,FMath::Sqrt(Flight*Flight+2*Excess/M.Braking(I))-Flight);
        if (Window>0) Brake=Excess/(Window*(Flight+.5*Window));
    }
    auto FinishAt=[&](float Seconds,float Age)
    {
        if (Window<=0) return double(P.TravelM*FMath::Max(0.f,Age-Early)/FMath::Max(.0001f,Profile.LayTime-Early));
        const double At=FMath::Clamp(double(Seconds-LeadEnd),0.,Ground+Flight);
        if (Euro)
        {
            const double Load=FMath::Min(At,Window);
            return Entry*At-Brake*Load*(At-.5*Load);
        }
        const double Plant=FMath::Clamp(At-Ground+Window,0.,Window);
        return Entry*At-Brake*(.5*Plant*Plant+Window*FMath::Max(0.,At-Ground));
    };
    if (Window>0 && LeadEnd<=0)
        Change.X=(FinishAt(P.LayElapsed,Next)-FinishAt(BeforeS,P.Lay))/P.TravelM;
    const double Extra=SpinSupport::Extra(P,Profile);
    if (Euro && LeadEnd<=0 && P.LayLeft) Change.Y=-Change.Y;
    V2 Delta=(P.Lean*Change.X+V2(-P.Lean.Y,P.Lean.X)*Change.Y)*P.TravelM;
    if (Extra>0)
        Delta=SpinSupport::Offset(P,Profile,Extra,P.LayElapsed)-
            SpinSupport::Offset(P,Profile,Extra,BeforeS);
    const bool Handoff=P.MidDrive==EMidDrive::Running && BeforeS<LeadEnd && P.LayElapsed>=LeadEnd;
    V2 ToHandoff{};
    if (LeadEnd>0)
    {
        // Reserve the physical finish for the final metres. Integrate both
        // portions across the split frame, without adding the run-in twice.
        const auto AlongLead=[&](float Time)
        {
            return HoopsAI::ApproachAt(M,I,P,Time,LeadEnd);
        };
        const double Extra=AlongLead(P.LayElapsed)-AlongLead(BeforeS);
        const double Finish=FinishAt(P.LayElapsed,Next)-FinishAt(BeforeS,P.Lay);
        Delta=P.Lean*(Extra+Finish);
        if (Handoff) ToHandoff=P.Lean*Extra;
        if (P.CutAtM>0)
        {
            // Reach the chosen shoulder before contact and finish back on
            // line. Integrate differences so real contact is never undone.
            auto Offset=[&](float Seconds,float Age)
            {
                const float Along=float(AlongLead(Seconds)+FinishAt(Seconds,Age));
                const float End=P.LeadM+P.TravelM;
                const float Edge=FMath::Min(P.CutAtM*.5f,M.T.Gap*.5f);
                // A shoulder next to the rim leaves no room for a full
                // detour. Overlap the two curves instead of pulling the
                // player sideways a metre in the last two flight frames.
                // SmoothStep peaks at slope 1.5, so use at least twice
                // the lateral distance for each leg of the cut.
                const float Width=FMath::Min(End,2*FMath::Abs(P.CutSideM));
                const float Out=FMath::Max(Width,P.CutAtM-Edge);
                const float Back=FMath::Min(End-Width,P.CutAtM+Edge);
                return P.CutSideM*FMath::SmoothStep(0.f,Out,Along)*(1-FMath::SmoothStep(Back,End,Along));
            };
            const V2 Across(-P.Lean.Y,P.Lean.X);
            const float StartOffset=Offset(BeforeS,P.Lay);
            Delta+=Across*(Offset(P.LayElapsed,Next)-StartOffset);
            if (Handoff) ToHandoff+=Across*(Offset(LeadEnd,Early)-StartOffset);
        }
        if (P.MidDrive==EMidDrive::Euro)
            Delta+=V2(-P.Lean.Y,P.Lean.X)*(Change.Y*P.TravelM*(P.LayLeft ? -1. : 1.));
    }
    if (P.Finish==EFinish::Putback && !M.Basics && !M.HumanControlled(I) && Ground>.0001 && Flight>0)
    {
        // Push off after landing and loading. A short tap cannot acquire
        // a full stride on its first frame, even next to the basket.
        const double Speed=FMath::Min(P.TravelM/(Flight+.5*Ground),M.Acceleration(I,false)*Ground);
        auto Push=[&](double Time)
        {
            const double T=FMath::Min(Time,Ground);
            return Speed*(.5*T*T/Ground+Time-T);
        };
        Delta=P.Lean*(Push(P.LayElapsed)-Push(BeforeS));
    }
    // Sweep pays a body check on the last grounded step. Expiration of
    // that slowdown cannot give the runner a new push in midair.
    if (P.Lay>=Profile.LaneOpenS && (Euro || Profile.Root.IsEmpty()) && P.Bowl.Keep<1 &&
        P.LayElapsed>BeforeS && !P.LobLay && (Euro || (!M.Basics && !M.HumanControlled(I))))
        Delta=Delta.GetClampedToMaxSize(P.Velocity.Size()*(P.LayElapsed-BeforeS));
    if (Extra>0 && BeforeS>=Lift+Extra && P.LayElapsed>BeforeS)
        Delta=Delta.GetClampedToMaxSize(FMath::Max(0.,P.Velocity|P.Lean)*(P.LayElapsed-BeforeS));
    return {Delta,ToHandoff,Step,LeadEnd,Handoff};
}

void FMatch::AdvanceLay(int I,bool Release,float Dt)
{
    auto& P=A[I];
    const auto& Profile=MoveTiming(P.MoveClip);
    // Keep animation markers in clip time. The input and meter use elapsed
    // seconds. Reach the plant at approach speed, then map the remaining
    // flight onto the rest of the release window without slowing the gather.
    if (P.LaySpan<=0) P.LaySpan=Profile.LayTime;
    if (P.Finish==EFinish::Putback && !P.LayElapsed && !HumanControlled(I) && !Basics)
    {
        // The board was secured in the air. Read the rim from the plant.
        const V2 To=Rim(Team)-P.P;
        P.Lean=To.GetSafeNormal();
        P.TravelM=FMath::Max(0.f,float(To.Size())-.6f);
    }
    const float BeforeS=P.LayElapsed;
    P.LayElapsed=FMath::Min(P.LayElapsed+Dt,P.LaySpan);
    auto [Delta,ToHandoff,Step,LeadEnd,Handoff]=HoopsAI::GatherStride(*this,I,P,BeforeS);
    if (Release && P.LayButton<0 && P.ShotCue()==EShotCue::Layup)
    {
        P.LayButton=P.LayElapsed;
    }
    if (P.LeadTurbo && BeforeS<LeadEnd && !P.Hot)
        Spend(I,FMath::Min(Dt,LeadEnd-BeforeS)*T.SprintCost);
    const V2 Before=P.P;
    float Remaining=Dt;
    if (Handoff)
    {
        // Choose at the swept end of the approach. A full frame can cross
        // from the paid launch into the free dunk band before the read.
        const float ApproachDt=FMath::Min(Dt,LeadEnd-BeforeS);
        Sweep(I,ToHandoff,ApproachDt);
        if (P.Stun) return;
        if (ApproachDt>UE_KINDA_SMALL_NUMBER) P.Velocity=(P.P-Before)/ApproachDt;
        FCommands Drive;
        Drive.Move=P.Lean;
        Drive.Turbo=Drive.Shoot=true;
        const float Range=V2::Distance(P.P,Rim(Team));
        if (Range<=T.DunkRadius && Open(I) && Choose(I,Drive)==EFinish::Power)
        {
            P.PressD=Range;
            P.Finish=EFinish::Power;
            CommitGather(I);
            if (LaunchGather(I))
            {
                // Travel advances the new dunk later in this same tick.
                // This much of the tick was already swept on the approach.
                Elapsed=-ApproachDt;
                return;
            }
        }
        // A late defender or spent turbo keeps the live layup. Sweep only
        // the unused displacement, retaining any contact on the approach.
        Delta-=ToHandoff;
        Remaining-=ApproachDt;
    }
    if (Remaining>UE_SMALL_NUMBER)
    {
        const double Extra=SpinSupport::Extra(P,Profile);
        if (Extra>0)
        {
            const double End=Profile.LaneOpenS/P.GroundRate+Extra;
            if (BeforeS>=End) MoveBy(I,Delta,Delta.Size());
            else if (P.LayElapsed<=End) Sweep(I,Delta,Remaining);
            else
            {
                // Only sweep the grounded part of the crossing tick. A check
                // can take momentum away but never create a second push.
                auto Partial=P;
                Partial.LayElapsed=float(End);
                const V2 Plant=HoopsAI::GatherStride(*this,I,Partial,BeforeS).Delta;
                const float Support=Partial.LayElapsed-BeforeS;
                if (Support>0) Sweep(I,Plant,Support);
                if (P.Stun || P.Down || Owner!=I || Phase!=EPlay::Carry) return;
                V2 Air=Delta-Plant;
                if (Support>UE_SMALL_NUMBER)
                {
                    const double Forward=FMath::Max(0.,(P.P-Before)|P.Lean);
                    Air=Air.GetClampedToMaxSize(Forward*(P.LayElapsed-Partial.LayElapsed)/Support);
                }
                MoveBy(I,Air,Air.Size());
            }
        }
        else if (P.Lay < Profile.LaneOpenS-UE_SMALL_NUMBER)
            Sweep(I,Delta,Remaining);
        else
            MoveBy(I,Delta,Delta.Size());
    }
    if (P.Stun) return;
    // Release may consume only part of this tick. Keep the real outgoing
    // speed for the landing instead of treating the unused time as a stop.
    const float Used=P.LayElapsed-BeforeS;
    const bool ForwardLay=P.Finish==EFinish::Lay;
    P.Velocity=(P.P-Before)/((P.MoveClip=="OB_Euro_Step" || P.ScoreStyle==EScoreStyle::SpinLayup ||
        (!HumanControlled(I) && (ForwardLay || P.Finish==EFinish::Putback || !P.RunIn.IsNearlyZero()))) &&
        Used>UE_KINDA_SMALL_NUMBER && P.LayElapsed>=P.LaySpan ? Used : Dt);
    if (P.MidDrive==EMidDrive::Euro && BeforeS<LeadEnd && P.LayElapsed>=LeadEnd)
        BeginRead(I); // Help may have rotated during the run-in.
    if (RollHandle(I,P.Lay,P.Lay+Step)) return;
    TrackRead(I,P.Lay,P.Lay+Step);
    P.Lay += Step;
    if (P.Lay>Profile.ChainCancelEndS+UE_KINDA_SMALL_NUMBER) P.CurtainChain=false;
    if (P.Lay + .0001f >= Profile.LayTime)
    {
        const bool Under=P.Post.Style==FPostState::EStyle::Under;
        Shoot();
        if (Dt>Used && (Runout[I].Kind==FRunout::Finish || P.LayReleaseLift>0))
            ContinueRun(I,Dt-Used);
        if (Under) P.Post.Style=FPostState::EStyle::Under;
    }
}
