// Editor-only offscreen sweep. The previous view must finish before its
// component timestamps are read or the next simulation sample is posed.
constexpr float Sample=1.f/60;
static int Route=-1, Frame=0, Errors=0, Checked=0, Tail=0;
int Only=INDEX_NONE;
FParse::Value(FCommandLine::Get(),TEXT("DunkFrameRoute="),Only);
static bool SawDunk=false, SawPoster=false, Finished=false;
if (Finished) return;
static float Stamps[4][2]{};
static FVector Pelvis[4];
static const FName Cast[]={"mina_takahashi","sina_taufa","ji_yeon_park"};
static const FName Feed[]={"val_kovacs","ishani_menon","nour_el_sayed","ishani_menon"};
int Tracks=0;
while (PowerDunks::Timing(PowerDunks::Count+Tracks)) ++Tracks;
const int PerHero=Tracks*2+PowerDunks::Count+2+UE_ARRAY_COUNT(Feed);
const int PosterCase=2*Tracks+PowerDunks::Count+1;
if (Route>=0)
{
    FlushRenderingCommands();
    for (int J=0;J<(Route%PerHero==PosterCase ? 4 : 3);++J)
    {
        auto* Mesh=Players[J].Get();
        const auto Local=Mesh->GetBoneSpaceTransforms();
        const auto* Node=Mesh->GetSingleNodeInstance();
        const bool Bound=Node && Node->GetAnimationAsset();
        const auto& Ref=Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().GetRefBonePose();
        int Changed=0;
        if (Local.Num()==Ref.Num())
            for (int B=0;B<Local.Num();++B)
                Changed+=!Local[B].GetRotation().Equals(Ref[B].GetRotation(),.001);
        const FVector Hip=Mesh->GetSocketLocation(TEXT("pelvis"));
        const double Delta=FVector::Distance(Hip,Pelvis[J]);
        Pelvis[J]=Hip;
        for (int Part=0;Part<2;++Part)
        {
            USkinnedMeshComponent* Piece=Mesh;
            if (Part) Piece=Hair[J].Get();
            if (!Piece) continue;
            const float Stamp=Piece->GetLastRenderTimeOnScreen();
            const bool Rendered=Stamp>Stamps[J][Part];
            Stamps[J][Part]=Stamp;
            if (Frame<=0) continue;
            const bool Visible=Piece->IsVisible() && !Piece->bHiddenInGame && !Piece->GetOwner()->IsHidden();
            const FVector Head=Mesh->GetSocketLocation(TEXT("head"));
            const auto& Box=Piece->Bounds;
            const double Depth=(Head-Cam->GetActorLocation())|Cam->GetActorForwardVector();
            // A relay can keep its render timestamp while a planted dribble
            // pulls the airborne skeleton several metres out of its bounds.
            const bool Relay=M.Ultimate && M.Phase==EPlay::Dunk && M.Caller!=J && J==M.Owner;
            const FName Expected=M.Data[0].UltimatePrimary=="SplitLaser" ? "Partner_Clutch" : "Partner_Reverse";
            const bool Stable=!Relay || (Playing[J]==Expected && Delta<80.);
            const bool Good=Visible && Rendered && Bound && Stable && Changed>0 && !Hip.ContainsNaN();
            Errors+=!Good;
            ++Checked;
            UE_LOG(LogTemp,Display,TEXT("DUNK_FRAME route=%d f=%d slot=%d hero=%s part=%d clip=%s ok=%d visible=%d rendered=%d stamp=%.5f bound=%d bones=%d delta=%.2f hip=%s head=%s center=%s extent=%s depth=%.1f lod=%d stencil=%d"),
                Route,Frame-1,J,*M.Data[J].Id.ToString(),Part,*Playing[J].ToString(),int(Good),int(Visible),int(Rendered),Stamp,int(Bound),Changed,Delta,
                *Hip.ToString(),*Head.ToString(),*Box.Origin.ToString(),*Box.BoxExtent.ToString(),Depth,Piece->GetPredictedLODLevel(),int(Piece->CustomDepthStencilValue));
        }
    }
}
if (Route<0 || Tail>=8 || Frame>=360)
{
    if (Route>=0 && (!SawDunk || (Route%PerHero==PosterCase && !SawPoster) || Frame>=360))
    {
        ++Errors;
        UE_LOG(LogTemp,Display,TEXT("DUNK_INCOMPLETE route=%d"),Route);
    }
    Route=Only<0 ? Route+1 : Route<0 ? Only : Only+1;
    if ((Only>=0 && Route!=Only) || Route>=PerHero*int(UE_ARRAY_COUNT(Cast)))
    {
        UE_LOG(LogTemp,Display,TEXT("DUNK_FRAMES_DONE routes=%d samples=%d errors=%d"),Only>=0 ? 1 : Route,Checked,Errors);
        Finished=true;
        FPlatformMisc::RequestExitWithStatus(false,Errors ? 1 : 0);
        return;
    }
    Frame=-6;
    Tail=0;
    SawDunk=SawPoster=false;
    const int K=Route%PerHero, Special=K-(PerHero-int(UE_ARRAY_COUNT(Feed)));
    const bool Poster=K==PosterCase;
    const bool Lob=K<Tracks || Poster;
    const int Index=Poster ? PowerDunks::Count : K<2*Tracks ? PowerDunks::Count+K%Tracks :
        K<2*Tracks+PowerDunks::Count ? K-2*Tracks : INDEX_NONE;
    const auto* Track=PowerDunks::Timing(Index);
    const FName Names[]={Special>=0 ? Feed[Special] : FName("ishani_menon"),Cast[Route/PerHero],"camille_laurent","amara_okafor","freya_lindqvist","soraia_vance"};
    M.Start(-1,119,Names,180,true,FString(),3);
    M.Harness=true;
    M.ConfigureQuickMatch();
    M.Gain(Special>=0 || Lob ? 0 : 1);
    M.Live=M.ControlAt=M.Takeaway=2;
    const V2 Hoop=M.Rim(0), In=Hoop.GetSafeNormal();
    for (int J:M.Players())
    {
        M.Cpu[J]=false;
        M.A[J].P=Hoop-In*(5.+J)+V2(0,5);
        M.A[J].Face=In;
    }
    M.A[0].P=Special==2 ? -In*2 : Hoop-In*(Special==1 ? 10. : 8.)+V2(0,-2);
    M.A[1].P=Hoop-In*(Special>=0 ? 2. : Track ? (Track->NearM+Track->FarM)*.5 : 3.);
    if (Poster) M.A[3].P=Hoop-In*.8;
    M.A[2].P=Hoop-In*3.+V2(0,3);
    for (int J:M.Players()) M.A[J].Prev=M.A[J].P;
    M.Ball=M.A[M.Owner].P;
    ApplyArtStyle(false);
    for (int J:M.Players()) BindAthlete(J);
    ApplyArtStyle(!FParse::Param(FCommandLine::Get(),TEXT("Standard")));
    if (Special==3)
    {
        M.A[1].Velocity=In*2;
        M.Economy.Power[0]=M.ChargeCost(0,false);
        FCommands Cmd;
        Cmd.Move=In;
        Cmd.PassTarget=1;
        M.Signature(0,Cmd,Sample);
    }
    else if (Special>=0)
    {
        M.A[0].Meter=M.ChargeCost(0,true);
        M.Commit(0,In);
        if (M.LegendaryFrozen()) M.Step(M.LegendaryDurationS,{});
    }
    else if (Lob)
    {
        // Also stress the ground-only clips, without changing gameplay eligibility.
        FAlleyOopPlan Plan;
        if (Poster) Plan.PosterMark=3;
        Plan.Index=Index;
        Plan.Apex=Track->Apex;
        Plan.Grip=M.AlleyRules.TwoHand.Contains(Track->Clip) ? 2 : M.AlleyRules.LeftHand.Contains(Track->Clip) ? 1 : 0;
        Plan.Release=FVector(M.Ball,M.T.PassHeight);
        const auto& Socket=Track->Rig[M.A[1].ForwardRig].CatchM[Plan.Grip];
        Plan.Catch=FVector(Hoop+In*(Socket.Y-Track->RimM)+V2(In.Y,-In.X)*Socket.X,Socket.Z+.015);
        Plan.GripOffset=Plan.Catch-Track->Ball(Hoop-In*Track->RimM,In,M.A[1].ForwardRig,Plan.Apex,M.A[1].P);
        Plan.Chance=Plan.ScreenedChance=1;
        M.LaunchAlleyOop(0,1,Plan);
    }
    else
    {
        M.A[1].Finish=Index>=0 ? EFinish::Power : EFinish::Lay;
        M.Launch(1,false,Index);
        if (M.DunkIndex!=Index) ++Errors;
    }
    UE_LOG(LogTemp,Display,TEXT("DUNK_CASE route=%d special=%d lob=%d index=%d"),Route,Special,int(Lob),Index);
}
else if (Frame>0)
{
    if (SawDunk && M.Phase!=EPlay::Dunk) ++Tail;
    M.Step(Sample,{});
}
SawPoster|=M.PosterLocked;
SawDunk|=M.Phase==EPlay::Dunk;
ActivePower=M.Ultimate || M.DunkTrack() ? -1 : M.DunkIndex;
Pose(Sample);
const FVector Aim(M.Rim(0)*100-V2(450,0),260);
const FVector Eye=Aim+FVector(-380,-1530,180);
Cam->SetActorLocationAndRotation(Eye,(Aim-Eye).Rotation());
Cam->GetCameraComponent()->SetFieldOfView(64);
if ((Route==0 || (Route/PerHero==2 && Route%PerHero==PerHero-3)) && Frame>=0 && Frame<145)
    FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("DunkProof/%02d-%03d.png"),Route,Frame),false,false);
++Frame;
