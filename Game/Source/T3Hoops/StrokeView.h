#pragma once
#include "Match.h"

// Presentation snapshot. Caller retains the preceding completed step, never a future pose.
// Discard history on seek, restart or lineup change. Units are metres and seconds.
namespace StrokeView {
enum class EStage { None, OrdinaryDown, OrdinaryUp, OrdinaryCatch, Load, SplitDown, SplitUp, Receive, Settle, Unresolved };
struct FSample {
    int Owner=-1, Hand=0, Source=0; // -1 left, +1 right, zero free or unobserved
    EStage Stage=EStage::None;
    V2 Position{}, Velocity{};
    double Z=0, Vz=0, Age=0, Phase=0;
    // Completed-step ownership, independent of the ordinary beat stage.
    bool SplitActive=false, SplitStarted=false;
    bool VelocityValid=false, SplitFloor=false, Received=false, Settled=false;
};
inline FSample Read(const FMatch& m,const FSample* previous=nullptr,double seconds=0) {
    FSample v;
    v.Owner=m.Owner; v.Position=m.Ball; v.Z=m.Z;
    if(previous && seconds>0 && !m.Paused) {
        v.Velocity=(m.Ball-previous->Position)/seconds;
        v.Vz=(m.Z-previous->Z)/seconds;
        v.VelocityValid=true;
    }
    if(m.Phase!=EPlay::Carry || m.Owner<0 || m.Stroke.Requested) return v;
    const auto& s=m.Split;
    v.Settled=v.VelocityValid && previous->Owner==v.Owner && (previous->Stage==EStage::Receive || previous->Stage==EStage::Settle) && s.Stage==0;
    const auto& f=m.FreeBeat;
    const int stage=s.I==m.Owner?s.Stage:0;
    v.SplitActive=stage>=1 && stage<=6;
    v.SplitStarted=v.SplitActive && v.VelocityValid && previous->Owner==v.Owner && !previous->SplitActive;
    if(stage>=2) {
        v.Source=s.Left?-1:1;
        const double prep=1.40*s.Rise,down=1.38*s.Drop;
        if(stage==2) {v.Stage=EStage::Load;v.Hand=v.Source;v.Age=s.Age;v.Phase=s.Age/prep;}
        if(stage==3) {v.Stage=EStage::SplitDown;v.Age=s.Age-prep;v.Phase=v.Age/down;}
        if(stage==4) {v.Stage=EStage::SplitUp;v.Age=s.Age-prep-down;v.Phase=v.Age/down;}
        if(stage==5 || stage==6) {
            v.Stage=stage==5?EStage::Receive:EStage::Settle;
            v.Hand=-v.Source;v.Age=s.Vz;v.Phase=FMath::Min(1.,v.Age/s.Rise);
        }
        if(stage==7)v.Stage=EStage::Unresolved;
    } else if(f.I==m.Owner && (stage==1 || m.DribbleBeat.Phase<.36f || m.DribbleBeat.Phase>.64f)) {
        v.Source=f.Left?-1:1;
        const bool up=f.Rising || f.T>f.Floor;
        v.Stage=up?EStage::OrdinaryUp:EStage::OrdinaryDown;
        // Passive samples report authored progress. Once acquired, use
        // elapsed physical seconds and the measured floor crossing.
        if(stage==1)
        {
            v.Age=f.T-(up?f.Floor:0.);
            v.Phase=f.Floor>0?v.Age/f.Floor:m.DribbleBeat.Phase;
        }
        else
        {
            v.Phase=m.DribbleBeat.Phase;
            v.Age=m.DribbleBeat.Hz>0 ? (up?v.Phase:v.Phase-.64)/m.DribbleBeat.Hz : 0.;
        }
    } else if(m.Dribbling && m.DribbleBeat.Hz>0 && m.DribbleBeat.Phase>=.36f &&
              m.DribbleBeat.Phase<=.64f && !m.HandleBeat.Valid() && !m.HandleBeat.Linked) {
        v.Stage=EStage::OrdinaryCatch;
        v.Hand=v.Source=m.A[m.Owner].Left?-1:1;
        v.Phase=m.DribbleBeat.Phase;
        v.Age=(v.Phase-.36)/m.DribbleBeat.Hz;
    }
    if(v.VelocityValid && previous->Owner==v.Owner) {
        v.SplitFloor=previous->Stage==EStage::SplitDown && v.Stage==EStage::SplitUp;
        v.Received=v.Hand && !previous->Hand;
    }
    return v;
}
}
