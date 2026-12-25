#include "Match.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Animation/AnimSequence.h"
#include "CourtMarker.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHandleRhythmTest,"T3.Stride.HandleRhythm",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHandleRhythmTest::RunTest(const FString&)
{
    using namespace HandleRhythm;
    constexpr float Dt=1.f/60;
    const int32 BounceFrames[]={34,6,6,6,10,34,6,6,34,41,41,18};
    static_assert(UE_ARRAY_COUNT(BounceFrames)==UE_ARRAY_COUNT(Takes));
    int32 Variants=0;
    for (int32 J=0;J<UE_ARRAY_COUNT(Takes);++J)
    {
        const auto& Take=Takes[J];
        for (int K=1;K+1<Take.Count;++K)
        {
            const float Hit=Take.Keys[K].Beat;
            if (Hit!=FMath::RoundToFloat(Hit)) continue;
            const FVector Palm(16,40,95),Helper(23,48,69);
            TestTrue(TEXT("Helper remains free at floor"),Take.Attach(Helper,Palm,Hit,.2f).Equals(Helper));
            for (float ContactBeat : {Take.Keys[K-1].Beat,Take.Keys[K+1].Beat})
            {
                const FVector BallCenter=Take.Attach(Helper,Palm,ContactBeat,.1f);
                TestTrue(TEXT("Move release and catch within 3 cm"),
                    FMath::Abs(FVector::Dist(BallCenter,Palm)-CarryBounce::RadiusCm)<=3);
            }
        }
        for (const TCHAR* Suffix : {TEXT("_L"),TEXT("_R"),TEXT("_L_Repeat"),TEXT("_R_Repeat")})
        {
            if (Take.ReturnCross && FCString::Strlen(Suffix)>2) continue;
            if (Take.Single && FCString::Strcmp(Suffix,TEXT("_L"))) continue;
            const FName Name=Take.Single ? FName(Take.Family) : FName(*(FString(TEXT("OB_"))+Take.Family+Suffix));
            TestEqual(TEXT("Hand and repeat select the same profile"),Find(Name),J);
            ++Variants;
            for (float Speed : {0.f,1.5f,4.f,7.f})
            {
                const float Hz=CarryBounce::Rate(Speed);
                TestTrue(TEXT("Shorter than source playback"),Take.Beats()/Hz<Take.Sample(Take.Last())*1.08f);
                for (float Start : {.01f,.2f,.49f,.66f,.85f,.99f})
                {
                    FClock Clock;
                    float Phase=Start,Prev=0;
                    int Hits=0;
                    bool Valid=true;
                    for (int N=0;N<180;++N)
                    {
                        Clock.Tick(Name,N*Dt,Phase,Hz,Dt,false,true);
                        Phase=Clock.Phase();
                        if (!N) Valid&=Clock.Playing() && Clock.Seconds()>0;
                        if ((N+1)*Dt>=Take.Sample(Take.Last())*1.08f)
                            Valid&=(Clock.Left()!=Take.ReturnCross) && !Clock.Playing();
                        const float Frame=Clock.Seconds()*30;
                        Valid&=Frame>=Prev-.001f;
                        for (int Target : {Take.ReturnCross?13:Take.Single?24:J==0?8:-1,BounceFrames[J]})
                            if (Prev<Target && Frame>=Target)
                            {
                                Valid&=FMath::Min(Phase,1-Phase)<=Hz*Dt+.001f;
                                ++Hits;
                            }
                        Prev=Frame;
                    }
                    TestTrue(*Name.ToString(),Valid && Hits==((Take.ReturnCross || Take.Single || J==0)?2:1) && !Clock.Playing());
                }
            }
        }
    }
    // Sweep input phases and planted destinations at sub-tick spacing.
    for (const auto& Take : Takes)
    {
        const FName Name=Take.Single ? FName(Take.Family) : FName(*(FString(TEXT("OB_"))+Take.Family+TEXT("_L")));
        const bool Hesitation=FString(Take.Family).StartsWith(TEXT("Hesitation"));
        for (float Resume : {0.f,.144f,.18f})
        {
            if (Resume && Find(Name)!=0 && Find(Name)!=4 && !Hesitation) continue;
            if (Resume && (Resume==.18f)!=Hesitation) continue;
            bool Prompt=true;
            for (float Hz : {1.2f,30.f/19,30.f/16})
                for (int N=0;N<1000;++N)
                {
                    FClock Clock;
                    Clock.Linked=Resume>0;
                    Clock.Tick(Name,Resume,N*.001f,Hz,0,false,true,1.08f);
                    Prompt&=Clock.Playing() && FMath::IsNearlyEqual(Clock.Phase(),N*.001f,.0001f);
                    Prompt&=Clock.Seconds()+.0001f>=Resume/1.08f;
                    const float Resolve=Take.Sample(Take.Last())*1.08f-Resume;
                    Prompt&=(Clock.Lead+Take.Last())/Hz<=Resolve+.0001f;
                }
            TestTrue(*FString::Printf(TEXT("%s enters immediately and exits by resolve at %.3f"),*Name.ToString(),Resume),Prompt);
        }
    }
    TestEqual(TEXT("All handle takes"),Variants,43);
    for (bool Left : {false,true})
    {
        FClock Pair;
        Pair.Tick(Left ? "OB_DoubleCross_L" : "OB_DoubleCross_R",0,.75f,1.2f,0,Left,Left);
        TestTrue(TEXT("Double spans two beats"),Pair.DoubleCross() && Pair.Lead+Takes[Pair.Row].Last()==2.f);
        for (float Beat : {-.25f,.5f,1.25f})
        {
            Pair.At=Beat;
            TestTrue(TEXT("Apex hand follows both transfers"),Pair.Left()==(Left!=(Beat==.5f)));
        }
    }
    // Check both starting hands on the same stick clock.
    {
        FMatch Trial;
        Trial.Start(-1,119,nullptr,0,false,FString(),3);
        for (bool Left : {false,true})
        {
            Trial.Gain(0);
            auto& Handler=Trial.A[0];
            Handler.MoveClip=Left ? "OB_DoubleCross_L" : "OB_DoubleCross_R";
            const auto& Timing=Trial.MoveTiming(Handler.MoveClip);
            TestTrue(TEXT("Two sprint beats including the setup"),
                FMath::IsNearlyEqual(Timing.DurationS,64*Dt) &&
                FMath::IsNearlyEqual(Timing.BreakResolveS,Timing.DurationS));
            TestTrue(TEXT("Read, loss and exposure fit the stick clock"),
                Timing.SellS<Timing.BiteAtS && Timing.BiteAtS<Timing.ChainCancelStartS &&
                Timing.FirstExposureSStart<Timing.FumbleS && Timing.FumbleS<Timing.FirstExposureSEnd &&
                Timing.FirstExposureSEnd<Timing.ChainCancelEndS && !Timing.FumbleClip.IsNone());
            const FString Key=Handler.MoveClip.ToString();
            for (const TCHAR* Rig : {TEXT("Guard"),TEXT("Forward")})
            {
                const auto* Asset=LoadObject<UAnimSequence>(nullptr,
                    *FString::Printf(TEXT("/Game/Hoops/%s/TimingV2/%s.%s"),Rig,*Key,*Key));
                bool Cancel=false;
                if (Asset) for (const auto& Notify:Asset->Notifies)
                    if (const auto* Cue=Cast<UCourtMarker>(Notify.Notify))
                        if (Cue->Cue=="chain_cancel_start")
                            Cancel=FMath::IsNearlyEqual(Notify.GetTime()*30.f,13.f,.001f);
                TestTrue(TEXT("Cancel notify on the first floor"),Cancel);
            }
            Handler.Left=!Left;
            for (int Frame=0;Frame<64;++Frame)
            {
                Handler.CrossAge=Frame*Dt+UE_SMALL_NUMBER;
                Handler.StickCross=Frame<16 ? 1 : 3;
                if (Frame==16) Handler.Left=Left;
                Trial.Travel(Dt);
                TestTrue(TEXT("Continuous stick beat through return"),Trial.HandleBeat.DoubleCross() &&
                    FMath::IsNearlyEqual(Trial.HandleBeat.At,Frame/32.f-.5f,.0001f));
                if (Frame==16 || Frame==48)
                    TestTrue(TEXT("Crossing on time"),FMath::IsNearlyEqual(Trial.HandleBeat.Seconds()*30,
                        Frame==16 ? 13.f : 41.f,.001f));
            }
            for (int Exit : {64,32})
            {
                Handler.StickCross=Exit==32 ? 1 : 3;
                Handler.CrossAge=(Exit-1)*Dt;
                Trial.Travel(Dt);
                Handler.CrossAge=0;
                Handler.Extra=.2f;
                Trial.Travel(Dt);
                TestTrue(TEXT("Exit at the receiving apex"),FMath::IsNearlyEqual(Trial.DribbleBeat.Phase,.5f,.0001f));
                Trial.Travel(Dt);
                TestFalse(TEXT("No extra transfer during bonus travel"),Trial.HandleBeat.DoubleCross());
                Handler.Extra=0;
            }
        }
    }
    for (uint8 Id:CarryStudy::Ids)
        for (bool Left:{false,true})
        {
            const FString Key=CarryStudy::Clip(Id,Left).ToString();
            for (const TCHAR* Bind : {TEXT("Guard"),TEXT("Forward")})
                TestNotNull(*Key,LoadObject<UAnimSequence>(nullptr,
                    *FString::Printf(TEXT("/Game/Hoops/%s/TimingV2/%s.%s"),Bind,*Key,*Key)));
            FClock Study;
            Study.Study=Id;
            Study.Tick(CarryStudy::Clip(Id,Left),0,.5f,1.2f,0,!Left,Left);
            TestTrue(TEXT("Carry study covers one full beat"),Study.Studied() &&
                FMath::IsNearlyEqual(Study.Lead+Takes[Study.Row].Last(),1.f));
            Study.At=0;
            TestTrue(TEXT("Low sampled at frame 18"),FMath::IsNearlyEqual(Study.Seconds()*30,18.f));
        }
    using E=SigMoves::ETake;
    TestEqual(TEXT("Redirect"),int(CarryStudy::Select(E::DropHesitation,.8,.6,false,false,false,false)),2);
    TestEqual(TEXT("Straight rocker"),int(CarryStudy::Select(E::DropHesitation,1,0,false,false,false,false)),4);
    TestEqual(TEXT("Inside wrap"),int(CarryStudy::Select(E::Behind,.4,.9,false,false,false,false)),8);
    TestEqual(TEXT("Upright approach"),int(CarryStudy::Select(E::Quick,.7,.7,false,true,true,false)),11);
    TestEqual(TEXT("Pivot wrap"),int(CarryStudy::Select(E::Behind,0,1,false,false,false,true)),1);
    TestEqual(TEXT("Diagonal"),int(CarryStudy::Select(E::PushCross,.5,.8,false,true,false,false)),5);
    TestEqual(TEXT("Retreat"),int(CarryStudy::Select(E::Back,-.7,.7,true,false,false,false)),7);
    TestEqual(TEXT("Wide"),int(CarryStudy::Select(E::InAndOut,0,1,false,false,false,false)),9);
    TestEqual(TEXT("Sleepy"),int(CarryStudy::Select(E::InAndOut,1,0,false,false,false,false)),6);
    FClock Sig;
    Sig.Tick("UL_Tala_Shammgod",0,.5f,1.2f,0,false,true,1.08f);
    TestTrue(TEXT("Right hand push"),Sig.Playing() && !Sig.Left());
    Sig.At=.36f;
    TestTrue(TEXT("Left receives the pull"),Sig.Left() && FMath::IsNearlyEqual(Sig.Seconds()*30,31.f));
    Sig.At=1.11f;
    TestTrue(TEXT("Pickup excludes the dunk"),Sig.Left() && !Sig.Playing() && FMath::IsNearlyEqual(Sig.Seconds()*30,43.f));
    for (const TCHAR* Suffix : {TEXT("_L"),TEXT("_R"),TEXT("_L_Repeat"),TEXT("_R_Repeat")})
    {
        const auto& Base=Takes[Find(FName(*(FString(TEXT("OB_Hesitation"))+Suffix)))];
        const auto& Drop=Takes[Find(FName(*(FString(TEXT("OB_Hesitation_Drop"))+Suffix)))];
        bool Same=Base.Count==Drop.Count;
        for (int K=0;Same && K<Base.Count;++K)
            Same=Base.Keys[K].Beat==Drop.Keys[K].Beat && Base.Keys[K].Frame==Drop.Keys[K].Frame;
        TestTrue(TEXT("Drop hesitation keeps the Hesitation beats"),Same);
    }
    TestEqual(TEXT("Shot remains authored"),Find("OB_StepBack_L"),INDEX_NONE);
    // Check the carry handoff across an authored branch.
    {
        FMatch M;
        M.Start(-1,119,nullptr,0,false,FString(),3);
        M.Gain(0);
        auto& H=M.A[0];
        H.Velocity={};
        H.Left=false;
        M.Travel(Dt);
        const float Initial=M.DribbleBeat.Phase;
        H.MoveClip="OB_Quick_L";
        H.CrossAge=.01f;
        H.Left=true;
        const float Fuel=H.Fuel;
        for (int N=0;N<60;++N) M.Travel(Dt);
        TestTrue(TEXT("Continuous entry phase"),FMath::IsNearlyEqual(M.DribbleBeat.Phase,FMath::Frac(Initial+1.2f),.001f));
        TestTrue(TEXT("No consumption or simulation seek"),H.CrossAge==.01f && H.Fuel==Fuel);
        H.Link.Clip="OB_Link_Quick_L_To_Spin_R";
        M.Travel(Dt);
        TestTrue(TEXT("Authored link takes over"),M.HandleBeat.Linked && !M.HandleBeat.Playing());
        H.Link={};
        H.MoveClip="OB_Spin_R";
        H.CrossAge=.15f;
        M.Travel(Dt);
        TestTrue(TEXT("New take after branch"),M.HandleBeat.Clip==H.MoveClip);
        TestTrue(TEXT("Branch never replays the destination wind-up"),M.HandleBeat.Seconds()>=.15f/M.T.HandleMoveTimeScale-.0001f);
        H.CrossAge=0;
        H.MoveClip=NAME_None;
        H.Hold=.1f;
        M.Travel(Dt);
        TestFalse(TEXT("Gather beats recovery"),M.HandleBeat.Valid());
        M.Gain(1);
        TestFalse(TEXT("No stale take on new owner"),M.HandleBeat.Valid());
    }
    return true;
}
#endif
