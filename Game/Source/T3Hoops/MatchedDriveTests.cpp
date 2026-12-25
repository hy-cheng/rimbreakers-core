#include "Match.h"
#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMatchedPadTrial, "T3.Proof.MatchedPadTrial", EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FMatchedPadTrial::RunTest(const FString&)
{
    // AI Spacing b4a65cb9. Lossless runs of decoded Xbox samples, 72 ticks each.
    // RT was held throughout. Replay each row with RT toggled and both starting states.
    struct FStick { int Frames; double X,Y; };
    static const FStick Rows[][11]={
        {{60,0.99,-0.0},{3,0.98,-0.0},{3,0.97,-0.0},{1,0.96,-0.0},{5,0.96,0.0}},
        {{65,0.99,-0.0},{2,0.98,-0.0},{3,0.97,-0.0},{1,0.96,-0.0},{1,0.96,0.0}},
        {{1,0.89,0.17},{2,0.87,0.23},{10,0.85,0.28},{1,0.84,0.3},{1,0.82,0.32},{1,0.81,0.34},{1,0.79,0.38},{1,0.77,0.4},{1,0.76,0.42},{1,0.75,0.44},{52,0.73,0.48}},
        {{59,0.99,-0.0},{2,0.98,-0.0},{3,0.97,-0.0},{2,0.96,-0.0},{6,0.96,0.01}},
        {{10,0.91,0.16},{2,0.9,0.18},{1,0.88,0.21},{1,0.87,0.22},{1,0.87,0.24},{1,0.86,0.26},{1,0.85,0.28},{1,0.84,0.29},{1,0.83,0.31},{53,0.83,0.33}},
        {{59,0.99,-0.0},{2,0.98,-0.0},{2,0.97,-0.0},{2,0.96,-0.0},{1,0.95,0.01},{6,0.95,0.03}},
        {{66,0.99,-0.0},{3,0.98,-0.0},{3,0.97,-0.0}},
        {{59,0.99,-0.0},{3,0.98,-0.0},{3,0.97,-0.0},{2,0.96,-0.0},{5,0.96,0.0}},
        {{2,0.87,0.24},{1,0.84,0.29},{2,0.83,0.31},{2,0.8,0.36},{1,0.79,0.39},{64,0.78,0.4}},
        {{67,0.99,-0.0},{2,0.98,-0.0},{3,0.97,-0.0}},
        {{72,1.0,-0.0}},
        {{72,1.0,-0.0}},
        {{53,0.99,-0.0},{2,0.98,-0.0},{4,0.97,-0.0},{2,0.96,-0.0},{11,0.96,0.01}},
        {{1,0.88,0.21},{4,0.87,0.24},{2,0.86,0.26},{2,0.84,0.29},{1,0.83,0.31},{1,0.82,0.33},{2,0.81,0.35},{1,0.79,0.39},{58,0.78,0.4}},
        {{56,0.99,-0.0},{3,0.98,-0.0},{3,0.97,-0.0},{2,0.96,-0.0},{8,0.96,0.0}},
        {{53,0.99,-0.0},{2,0.98,-0.0},{2,0.97,-0.0},{2,0.96,-0.0},{1,0.95,0.01},{12,0.95,0.03}},
        {{20,0.99,-0.0},{2,0.98,-0.0},{2,0.97,-0.0},{3,0.96,-0.0},{45,0.95,-0.03}},
        {{22,0.8,-0.37},{1,0.78,-0.39},{1,0.77,-0.41},{1,0.75,-0.44},{1,0.73,-0.46},{1,0.7,-0.49},{2,0.67,-0.54},{1,0.65,-0.57},{42,0.63,-0.59}},
        {{55,1.0,-0.0},{4,0.99,-0.0},{4,0.98,-0.0},{9,0.97,-0.0}},
        {{59,0.99,-0.0},{2,0.98,-0.0},{1,0.97,-0.0},{3,0.96,-0.0},{1,0.96,0.0},{6,0.95,0.02}},
        {{2,0.83,0.29},{1,0.82,0.32},{1,0.79,0.37},{1,0.77,0.4},{1,0.74,0.46},{66,0.72,0.48}},
        {{59,0.99,-0.0},{3,0.98,-0.0},{2,0.97,-0.0},{2,0.96,-0.0},{1,0.95,0.01},{5,0.95,0.03}},
        {{59,0.99,-0.0},{3,0.98,-0.0},{1,0.97,-0.0},{2,0.96,-0.0},{7,0.96,0.0}},
        {{72,1.0,-0.0}},
        {{72,0.9,0.17}},
    };
    const FName Names[]={"ishani_menon","mina_takahashi","sina_taufa","ji_yeon_park","amara_okafor","luana_ferraz"};
    const float Dt=1.f/60;
    for(bool NearPaint : {false,true})
    for(int Gap : {-10,0,10})
    for(int Mode : {0,1,2,3}) // square, recovering, established RT, live analog curve
    for(bool Turbo : {false,true})
    {
        const bool Recover=Mode==1, Lock=Mode==2, Analog=Mode==3;
        if (NearPaint && Mode!=0) continue;
        int FullPaint=0, Wins=0,Valid=0,Pokes=0,Marked=0,Bowled=0, Held=0, Corner=0, Middle=0, Paint=0;
        for (int Trial=0; Trial<int(UE_ARRAY_COUNT(Rows)); ++Trial)
        {
            FMatch M;
            M.Start(0,119+Trial*13,Names,180,false,FString(),3);
            M.ConfigureQuickMatch();
            M.Gain(0); M.Selected=0; M.Live=10; M.Clock=12;
            M.Transition=M.Takeaway=-100; M.ControlAt=5;
            const V2 Rim=M.Rim(0);
            auto& H=M.A[0];auto& D=M.A[3];
            const double Side=Trial%2 ? -1. : 1.;
            const double Offset=.15*(Trial%5);
            V2 Spots[]={{1.0,0},{5,5.4},{5,-5.4},{3.0+.1*(Trial%3),Side*Offset},{6,5.4},{6,-5.4}};
            // Same stick path beginning 3 m above the painted rectangle.
            if (NearPaint) for (int J:{0,3}) Spots[J]+=V2(M.T.Length*.5-5.8-4.,Side*1.5);
            for(int J:M.Players())
            {
                auto& P=M.A[J];
                P.Cancel(); P.P=P.Prev=Spots[J];P.Velocity=V2::ZeroVector;
                P.Fuel=60;P.Face=J<3 ? V2(1,0) : (H.P-P.P).GetSafeNormal();
                P.Mark=(J+3)%6;P.Caught=1;P.Rest=2;
            }
            M.Data[0].Power=M.Data[3].Power=60; M.Data[0].Pace=M.Data[3].Pace=75; M.Data[0].Handle=75;M.Data[3].Steal=75-Gap;
            D.Stance=D.Plant=M.T.PlantTime;
            H.Velocity=V2(4.4,0);M.Ball=H.P;
            // Populate the defender's observation history before the drive arrives.
            for(int k=10;k>=1;--k)
            {
                H.P=Spots[0]-H.Velocity*(Dt*k);M.Ball=H.P;
                M.Live=10-k*Dt;M.ObserveCourt(Dt);
            }
            H.P=Spots[0]; M.Ball=H.P; M.Live=10;
            if (M.Selected!=0 || M.Owner!=0 || H.Mark!=3 || M.IsLockedDown(3) ||
                D.Velocity.Size()>1.6 || (D.Face|(H.P-D.P).GetSafeNormal())<.5 || (D.P-H.P).Size()>2.5) continue;
            if (Recover) { D.Stance=D.Plant=0; D.Velocity=V2(-3,0); D.Retreat=.45f; }
            if (Lock)
            {
                // A held lock is already established before the drive, unlike a late closeout.
                M.LocalTeams=true;
                for (int J:M.Players()) M.Cpu[J]=J!=0 && J!=3;
                D.P=H.P+V2(M.DefenseRules.SpotM,Side*Offset*.5);
                D.Prev=D.P;
                D.GuardState.Handler=0;
                M.Script[3].Turbo=true;
                if (!M.IsLockedDown(3)) continue;
            }
            ++Valid; bool Impact=false, Entered=false, Contained=false, Cleared=false, InPaint=false;
            V2 At={},Out={};
            int Run=0, Left=Rows[Trial][0].Frames;
            for (int k=0;k<72;++k)
            {
                if (Left==0) Left=Rows[Trial][++Run].Frames;
                --Left;
                const auto& F=Rows[Trial][Run];
                FCommands C; C.Move=V2(F.X,F.Y); C.Turbo=Turbo;
                C.Analog=Analog;
                if (Lock) { M.Script[0]=C; M.Script[3].Turbo=true; }
                M.Step(Dt,C);
                if (k==0 && D.Bowl.Driver==0 && D.Bowl.DriveId==M.Id)
                    TestEqual(TEXT("Drive entry uses the guard's motion before the first slide"),D.Bowl.Recovering,Recover);
                // A backdoor cutter can bowl this defender too. Attribute only the tested drive.
                Impact |= D.Bowl.StumbleSpan>0 && D.Bowl.BowledBy==0;
                if (!Contained && M.IsContained(0))
                {
                    Contained=true;
                    At=H.P;
                    Out=M.AngleDirection(0);
                }
                InPaint|=M.Owner==0 && M.T.Length*.5-H.P.X<=5.8 && FMath::Abs(H.P.Y)<=2.45;
                if (!Cleared) Entered=InPaint;
                if (k==0 && H.Mark==3) ++Marked;
                if(M.Owner!=0 || M.Phase!=EPlay::Carry || M.Selected!=0){++Pokes;break;}
                const V2 Dir=(Rim-H.P).GetSafeNormal();
                if (!Cleared && ((D.P-H.P)|Dir)<-.2 && (Rim-Spots[0]).Size()-(Rim-H.P).Size()>=.6 && (H.Velocity|Dir)>=1.5)
                {
                    Cleared=true;
                    ++Wins;
                    if (Impact) ++Bowled;
                    if (!NearPaint) break;
                }
            }
            Paint+=Entered;
            FullPaint+=InPaint;
            if (Contained)
            {
                ++Held;
                const double Travel=(H.P-At)|Out;
                Corner+=Travel>.1;
                Middle+=Travel<-.1;
            }
        }
        if (Lock || Analog)
        {
            if (Lock) TestTrue(TEXT("Established lockdown allows at most two of 25"),Wins<=2);
            TestEqual(TEXT("Full paired input set"),Valid,25);
            TestEqual(TEXT("No equal power knockdowns on shoulder wins"),Bowled,0);
            UE_LOG(LogTemp,Display,TEXT("PADEXTRA lock=%d analog=%d gap=%d turbo=%d wins=%d"),Lock,Analog,Gap,Turbo,Wins);
            continue;
        }
        UE_LOG(LogTemp,Display,TEXT("PADCHANNEL near=%d gap=%d recover=%d turbo=%d held=%d corner=%d middle=%d paint=%d full=%d"),NearPaint,Gap,Recover,Turbo,Held,Corner,Middle,Paint,FullPaint);
        TestEqual(TEXT("Valid approaches"),Valid,25);
        TestEqual(TEXT("Equal power never bowls a winner"),Bowled,0);
        if (NearPaint) continue;
        if (!Recover)
        {
            const int Target=Gap<0 ? 4 : Gap>0 ? 13 : 8;
            TestTrue(TEXT("Set drive stays within two attempts of the design target"),FMath::Abs(Wins-Target)<=2);
        }
        UE_LOG(LogTemp,Display,TEXT("PADMATCH gap=%d recover=%d turbo=%d attempts=%d wins=%d interrupted=%d point=%d bowlWins=%d"),Gap,Recover,Turbo,Valid,Wins,Pokes,Marked,Bowled);
    }
    return true;
}
#endif

