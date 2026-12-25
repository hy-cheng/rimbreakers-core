#include "TakeoffRipple.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MeshDescriptionBuilder.h"
#include "StaticMeshAttributes.h"

// One smooth torus per court. A hollow centre keeps the shoes and player marker clear.
void TakeoffRipple::Prepare(FPool& Pool,AActor* Arena,UStaticMesh* Sphere)
{
    auto* Lens=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Hoops/M_PressureWave.M_PressureWave"));
    if (!ensure(Lens)) return;
    FMeshDescription Desc;
    FStaticMeshAttributes Attributes(Desc);
    Attributes.Register();
    FMeshDescriptionBuilder Builder;
    Builder.SetMeshDescription(&Desc);
    Builder.SetNumUVLayers(1);
    const FName Slot(TEXT("Pressure"));
    const auto Group=Builder.AppendPolygonGroup(Slot);
    constexpr int Sides=72, Profile=12;
    FVertexInstanceID Grid[Sides+1][Profile+1];
    for (int I=0;I<=Sides;++I)
    {
        const double A=2.*PI*I/Sides;
        const FVector Out(cos(A),sin(A),0), Tangent(-sin(A),cos(A),0);
        for (int J=0;J<=Profile;++J)
        {
            const double B=2.*PI*J/Profile;
            const FVector Normal=Out*cos(B)+FVector::UpVector*sin(B);
            const auto Vertex=Builder.AppendVertex(Out*100.+Normal*13.);
            const auto V=Builder.AppendInstance(Vertex);
            Grid[I][J]=V;
            Builder.SetInstanceTangentSpace(V,Normal,Tangent,1.f);
            Builder.SetInstanceUV(V,FVector2D(double(I)/Sides,double(J)/Profile));
        }
    }
    for (int I=0;I<Sides;++I)
        for (int J=0;J<Profile;++J)
        {
            const int K=I+1,L=J+1;
            Builder.AppendTriangle(Grid[I][J],Grid[I][L],Grid[K][L],Group);
            Builder.AppendTriangle(Grid[I][J],Grid[K][L],Grid[K][J],Group);
        }
    auto* Mesh=NewObject<UStaticMesh>(Arena,NAME_None,RF_Transient);
    Mesh->GetStaticMaterials().Add(FStaticMaterial(Lens,Slot));
    UStaticMesh::FBuildMeshDescriptionsParams Params;
    Params.bFastBuild=true;
    Params.bCommitMeshDescription=false;
    Params.bMarkPackageDirty=false;
    if (!ensure(Mesh->BuildFromMeshDescriptions({&Desc},Params))) return;
    // Three wave fronts and up to six tapered sections per strand. No component
    // creation, attachment or destruction on the contact frame.
    auto* Wake=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Hoops/M_StealPulse.M_StealPulse"));
    if (!ensure(Wake && Sphere)) return;
    for (int I=0;I<15;++I)
    {
        auto* Part=NewObject<UStaticMeshComponent>(Arena);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCastShadow(false);
        Part->SetStaticMesh(I<3 ? Mesh : Sphere);
        Part->SetVisibility(false);
        Part->CreateDynamicMaterialInstance(0,I<3 ? Lens : Wake);
        Part->RegisterComponent();
        Pool.Add(Part);
    }
}

void TakeoffRipple::Present(FPool& Pool,const FMatch& M,FVector Ball,FLinearColor Tint,float Swish,FVector Rim)
{
    if (Pool.Num()!=15) return;
    int Used=0;
    auto Draw=[&](int N,FVector At,FQuat Rotation,FVector Scale,FLinearColor Color,double Pressure,double Phase)
    {
        if (Pressure<=.001) return;
        auto* Part=Pool[N].Get();
        Used|=1<<N;
        Part->SetWorldTransform(FTransform(Rotation,At*100.,Scale));
        auto* MID=CastChecked<UMaterialInstanceDynamic>(Part->GetMaterial(0));
        MID->SetVectorParameterValue("Tint",Color);
        MID->SetScalarParameterValue("Pressure",float(Pressure));
        if (N<3)
        {
            MID->SetScalarParameterValue("Phase",float(Phase));
            MID->SetScalarParameterValue("Glint",N==0 ? .115f*float(Pressure) : 0.f);
        }
        Part->SetVisibility(true);
    };
    auto Streak=[&](int N,FVector A,FVector B,double Width,FLinearColor Color,double Power)
    {
        const FVector D=B-A;
        if (D.SizeSquared()<.00001) return;
        Draw(3+N,(A+B)*.5,FRotationMatrix::MakeFromX(D).ToQuat(),
            FVector(D.Size()+Width,Width,Width),Color,Power,0.);
    };
    const FVector Up=FVector::UpVector;
    // A fast leading crest, a broad compression band, and a weaker echo.
    auto Pulse=[&](double AgeS,FVector Center,FVector Axis,double Size,FLinearColor Color,
                   double Travel=0.,double Aspect=1.,bool Ground=false)
    {
        for (int I=0;I<3;++I)
        {
            const double T=(AgeS-.064*I)/.285;
            if (T<0 || T>=1.) continue;
            const double R=Size*Radius(T)*(1.-.095*I);
            // Lift the tube clear of the court. The first crest rolls over the
            // ankles and the trailing bands collapse back toward the floor.
            const double Depth=Ground ? (.75+.85*R)*(1.-I*.19) : R*(I==1 ? .92 : .58);
            const double Fade=1.-FMath::SmoothStep(.23,1.,T);
            const FVector At=Center+Axis*(Ground ? .018+.13*Depth : Travel*T);
            Draw(I,At,FRotationMatrix::MakeFromZ(Axis).ToQuat(),FVector(R,R*Aspect,Depth),
                Color,(I==0 ? 1.12 : I==1 ? .87 : .49)*Fade,T);
        }
    };
    auto Anchor=[&](FVector Start)
    {
        for (int I=0;I<3;++I)
            if (Pool[I]->IsVisible()) return Pool[I]->GetComponentLocation()*.01;
        return Start;
    };
    const FLinearColor Ice(1.6f,3.1f,3.6f), Pearl(2.4f,2.55f,2.8f);
    auto Launch=[&](double Seconds,V2 PlantPoint)
    {
        Pulse(Seconds,FVector(PlantPoint,0),Up,1.15,Pearl+Tint,0.,1.,true);
    };
    const bool Trio=M.TeamSize==3 && M.Phase!=EPlay::Final;
    const bool Attack=Trio && M.IsPlayer(M.Caller) && (M.Ultimate || M.Phase==EPlay::Tell);
    const double Plant=Age(M);
    if (Trio && M.StopLeft>0 && M.IsPlayer(M.Stopper))
    {
        const auto& D=M.Data[M.Stopper];
        const double At=D.CinemaBeatWallS-M.StopLeft;
        const FVector Hit(M.StopBall,M.StopZ);
        const FVector Out=FVector((M.StopBall-M.A[M.Stopper].P).GetSafeNormal(),0)
            .GetSafeNormal(UE_SMALL_NUMBER,FVector::ForwardVector);
        const FVector Side=Up^Out;
        const double T=FMath::Clamp(At/.38,0.,1.);
        const double Fade=1.-FMath::SmoothStep(.15,1.,T);
        if (D.UltimatePrimary=="RimCatch")
        {
            const FLinearColor Teal(.8f,3.8f,3.1f);
            // A steep, forward-travelling clap leaves the ball visible in the hollow centre.
            Pulse(At,Hit,(Out+Up*.32).GetSafeNormal(),1.02,Teal,1.18,.72);
        }
        else if (D.UltimatePrimary=="GateSwat")
        {
            const FVector Dir=(Out-Up*.36).GetSafeNormal();
            Pulse(At,Hit,Dir,.77,FLinearColor(3.8f,2.35f,1.25f),1.95);
            for (int I=0;I<5;++I)
            {
                const double A=I*2.*PI/5.;
                Streak(I,Hit,Hit+(Dir*1.9+(Side*cos(A)+Up*sin(A))*.94)*T,.12,Pearl,Fade*.6);
            }
        }
        else if (D.UltimatePrimary=="BlackoutPin")
        {
            const FLinearColor Indigo(.29f,.14f,1.15f);
            Pulse(At,Hit,(Out-Up*.24).GetSafeNormal(),.98,Indigo,.86,.62);
            for (int I=-1;I<=1;++I)
                Streak(2+I,Hit-(Out+Up*.4)*(1.7-T)+Side*(I*.24),Hit,.105,Indigo,Fade*.72);
        }
        else if (D.UltimatePrimary=="ChasePin")
        {
            Pulse(At,Hit,(Up+Side*.7).GetSafeNormal(),1.12,Ice,.24,.53);
            for (int Wing:{-1,1})
            {
                auto Sweep=[&](double U){return Hit+Side*(Wing*U*1.44)+Out*(U*U*.83)-Up*(U*.52);};
                for (int I=0;I<5;++I)
                    Streak((Wing>0?5:0)+I,Sweep(I*.2*T),Sweep((I+1)*.2*T),.14-.016*I,Ice,Fade*.84);
            }
        }
    }
    else if (Trio && Plant>=0 && Plant<Duration)
    {
        const FVector Center=Anchor(FVector(M.A[M.Owner].P,0));
        Launch(Plant,V2(Center));
    }
    else if (Attack && M.Data[M.Caller].UltimatePrimary=="ApexThree" && M.Phase==EPlay::Shot)
    {
        const auto& D=M.Data[M.Caller];
        const double Leap=M.Elapsed-(M.Duration-D.UltimateFlightS);
        Launch(Leap,M.OrbitalSpot());
        const double Flight=Leap-D.UltimateApexReleaseS;
        for (int I=0;I<7 && Flight>.025*I;++I)
        {
            const FVector A=M.OrbitalBall(M.Elapsed-.025f*I);
            const FVector B=M.OrbitalBall(M.Elapsed-FMath::Min(float(Flight),.025f*(I+1)));
            Streak(I,A,B,.27-.029*I,Ice,.84-.095*I);
        }
    }
    else if (Attack && M.Data[M.Caller].UltimatePrimary=="DoubleSpinFade")
    {
        const auto& D=M.Data[M.Caller];
        const auto& U=D.UltimateTiming;
        const double At=M.Elapsed+(M.Phase==EPlay::Tell ? 0. : D.UltimateTellS);
        const double T=(At-U.Spin1Start)/FMath::Max(.01,double(U.BallRelease-U.Spin1Start));
        const FLinearColor Violet(2.2f,1.35f,3.8f);
        if (T>=0 && T<1.)
        {
            const FVector Feet(M.A[M.Caller].P,M.Height(M.Caller));
            for (int Strand=0;Strand<2;++Strand)
            {
                auto Coil=[&](double F)
                {
                    const double A=4.*PI*T+Strand*PI-F*3.2;
                    return Feet+FVector(.71*cos(A),.71*sin(A),.28+1.68*T-.75*F);
                };
                for (int I=0;I<6;++I)
                    Streak(6*Strand+I,Coil(I/6.),Coil((I+1)/6.),.16-.016*I,Strand?Ice:Violet,
                        (.92-.105*I)*FMath::SmoothStep(.12,.38,T+.12-I*.02));
            }
        }
        const double Release=At-U.BallRelease;
        if (Release>=0 && Release<Duration)
        {
            const FVector AtHand=Anchor(Ball);
            Pulse(Release,AtHand,Up,.48,Violet);
        }
    }
    else if (Trio && Swish>=0 && M.ScoredReset)
        Pulse(Swish,Rim,Up,.64,FLinearColor(3.6f,3.1f,1.7f),-.23);
    for (int I=0;I<Pool.Num();++I)
        if (!(Used&(1<<I)) && Pool[I]->IsVisible()) Pool[I]->SetVisibility(false);
}
