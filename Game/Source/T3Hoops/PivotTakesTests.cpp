#include "PivotTakes.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPivotTakesTest,"T3.TripleThreat.PivotTakes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPivotTakesTest::RunTest(const FString&)
{
    using TripleThreat::EMove;
    TripleThreat::FState S;
    FPostState Post;
    FPostRules Rules;
    auto Pick=[&](FName Threat,FName Previous=NAME_None,FName Base=NAME_None,float Charge=0.f)
    {
        return PivotTakes::Select(S,Post,Rules,Base,Threat,Previous,.5f,Charge);
    };
    S.Move=EMove::Settle;
    TestEqual(TEXT("Side catch"),Pick("TT_Catch").Clip,FName("TT_K17_B05"));
    TestTrue(TEXT("Keep mirror"),Pick("TT_CatchMirror").Clip.IsNone());
    S.Move=EMove::Jab;
    S.Fakes=1;
    TestEqual(TEXT("Probe"),Pick("TT_Jab_R").Clip,FName("TT_K17_B04"));
    S.Fakes=2;
    TestEqual(TEXT("Pump to jab"),Pick("TT_Jab_R","TT_Pump").Clip,FName("TT_K17_B10"));
    TestEqual(TEXT("Continue chain"),Pick("TT_Jab_R","TT_K17_B10").Clip,FName("TT_K17_B10"));
    S.Move=EMove::Retreat;
    TestEqual(TEXT("Jab retreat"),Pick("TT_Reset","TT_K17_B04").Clip,FName("TT_K17_C08"));
    TestTrue(TEXT("Ordinary reset"),Pick("TT_Reset","TT_Pump").Clip.IsNone());
    S={};
    TestEqual(TEXT("Moving catch"),Pick(NAME_None,"OB_Catch_Move","OB_Catch_Shoot",.2f).Clip,FName("TT_K17_B07"));
    TestTrue(TEXT("Yield to shot"),Pick(NAME_None,"TT_K17_B07","OB_Catch_Shoot",.5f).Clip.IsNone());
    TestTrue(TEXT("No standing override"),Pick(NAME_None,"OB_Catch_Set","OB_Catch_Shoot",.2f).Clip.IsNone());
    Rules.DropS=Rules.HookS=.4f;
    Post.Active=Post.Drop=true;
    Post.Age=.2f;
    TestEqual(TEXT("Under-leg pivot"),Pick(NAME_None,NAME_None,"Power_Drop_Step").Clip,FName("TT_K17_B08"));
    Post.Drop=false;
    Post.Hook=true;
    TestEqual(TEXT("Inside pickup"),Pick(NAME_None,NAME_None,"Hook_Left").Clip,FName("TT_K17_B09"));
    TestEqual(TEXT("Sample post clock"),Pick(NAME_None,NAME_None,"Hook_Left").Phase,.5f);
    TestTrue(TEXT("Retain unrelated reaction"),Pick("TT_BitePump",NAME_None,"Hook_Left").Clip.IsNone());
    return true;
}
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPivotPoseTest,"T3.TripleThreat.PivotPoses",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPivotPoseTest::RunTest(const FString&)
{
    for (const TCHAR* Rig : {TEXT("Guard"),TEXT("Forward")})
    for (const TCHAR* Id : {TEXT("B04"),TEXT("B05"),TEXT("B07"),TEXT("B08"),TEXT("B09"),TEXT("B10"),TEXT("C08")})
    {
        const FString Path=FString::Printf(TEXT("/Game/Hoops/%s/TimingV2/TT_K17_%s.TT_K17_%s"),Rig,Id,Id);
        const auto* Seq=LoadObject<UAnimSequence>(nullptr,*Path);
        if (!TestNotNull(*Path,Seq) || !TestNotNull(TEXT("Bound skeleton"),Seq->GetSkeleton())) return false;
        const auto& Ref=Seq->GetSkeleton()->GetReferenceSkeleton();
        const int Spine=Ref.FindBoneIndex("spine_05");
        const int Frames=Seq->GetNumberOfSampledKeys();
        if (!TestTrue(*Path,Frames>=9 && Spine!=INDEX_NONE)) return false;
        for (int K=0;K<Frames;++K)
        {
            const double Time=Seq->GetPlayLength()*double(K)/(Frames-1);
            auto Relative=[&](int Index,bool Rest)
            {
                FTransform Result=FTransform::Identity;
                for (int B=Index;B!=Spine && B!=INDEX_NONE;B=Ref.GetParentIndex(B))
                {
                    FTransform Local;
                    if (Rest) Local=Ref.GetRefBonePose()[B];
                    else Seq->GetBoneTransform(Local,FSkeletonPoseBoneIndex(B),FAnimExtractContext(Time),false);
                    Result=Result*Local;
                }
                return Result.GetLocation();
            };
            bool BothNeutral=true;
            for (bool Left : {false,true})
            {
                const int Upper=Ref.FindBoneIndex(Left?"upperarm_l":"upperarm_r");
                const int Elbow=Ref.FindBoneIndex(Left?"lowerarm_l":"lowerarm_r");
                if (Upper==INDEX_NONE || Elbow==INDEX_NONE) return false;
                const FVector Axis=(Relative(Elbow,false)-Relative(Upper,false)).GetSafeNormal();
                const FVector Bind=(Relative(Elbow,true)-Relative(Upper,true)).GetSafeNormal();
                if (!TestTrue(*Path,!Axis.ContainsNaN() && !Axis.IsNearlyZero())) return false;
                BothNeutral &= (Axis|Bind)>=FMath::Cos(FMath::DegreesToRadians(5.0));
            }
            if (!TestFalse(*FString::Printf(TEXT("%s frame %d in bind pose"),*Path,K),BothNeutral)) return false;
        }
    }
    return true;
}
#endif
