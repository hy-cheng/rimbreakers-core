#include "CourtSeats.h"

void FCourtSeats::Reset(int Size)
{
    check(Size>=2 && Size<=FMatch::MaxPlayers/2);
    Slots.Init(INDEX_NONE,Size*2);
    for (auto& Control:Selections) Control={};
    for (auto& Device:Devices)
    {
        Device.Input={};
        Device.Sticks={};
    }
}

int FCourtSeats::Joined() const
{
    int Count=0;
    for (int D:Slots) Count+=D>=0;
    return Count;
}

bool FCourtSeats::HasHuman(int Side) const
{
    for (int K=0;K<PerTeam();++K)
        if (DeviceAt(Side*PerTeam()+K)>=0) return true;
    return false;
}

int FCourtSeats::Seat(int Device) const
{
    return Device>=0 ? Slots.IndexOfByKey(Device) : INDEX_NONE;
}

int FCourtSeats::SelectedFor(int Device) const
{
    return Device>=0 && Device<DeviceCount ? Selections[Device].Selected : INDEX_NONE;
}

int FCourtSeats::Driver(int Slot) const
{
    if (Slots.IsValidIndex(Slot))
        for (int D=0;D<DeviceCount;++D)
            if (SelectedFor(D)==Slot) return D;
    return INDEX_NONE;
}

void FCourtSeats::Move(int Device,int Direction)
{
    if (!Direction || Device<0 || Device>=DeviceCount) return;
    const int Current=Seat(Device);
    const int First=Direction<0 ? 0 : PerTeam();
    if (Current>=0)
    {
        if (Current>=First && Current<First+PerTeam()) return;
        // Leaving the lobby closes the gap. A mid-game disconnect instead
        // keeps the original seat reserved for a hot rejoin.
        Selections[Device]={};
        const int End=(Current/PerTeam()+1)*PerTeam();
        for (int I=Current;I+1<End;++I)
        {
            Slots[I]=Slots[I+1];
            if (Slots[I]>=0) Selections[Slots[I]]={};
        }
        Slots[End-1]=INDEX_NONE;
        return;
    }
    if (Joined()>=LocalLimit) return;
    for (int I=First;I<First+PerTeam();++I)
        if (Slots[I]<0) { Slots[I]=Device; return; }
}

FString FCourtSeats::Label(int Device) const
{
    if (Device<0) return TEXT("CPU");
    // A lone pad is P1 even when the keyboard is spectating. Rank all active devices first.
    int N=1;
    const bool PlayingHere=Seat(Device)>=0;
    for(int D=0;D<DeviceCount;++D)
    {
        const bool Playing=Seat(D)>=0;
        if(D==Device || (!Devices[D].Connected && !Playing)) continue;
        if(Playing!=PlayingHere ? Playing : D<Device) ++N;
    }
    return N<=LocalLimit ? FString::Printf(TEXT("P%d"),N) : FString(TEXT("--"));
}

FString FCourtSeats::Encode() const
{
    FString Code;
    for (int D:Slots) Code.AppendChar(TCHAR('1'+D));
    return Code;
}

bool FCourtSeats::Decode(const FString& Code)
{
    // A narrower legacy layout leaves the extra seats on each side to the CPU.
    const int Width=Code.Len()/2;
    if (Width<2 || Width>PerTeam() || Code.Len()%2) return false;
    decltype(Slots) Next;
    Next.Init(INDEX_NONE,Slots.Num());
    int Count=0;
    for (int I=0;I<Code.Len();++I)
    {
        const int D=Code[I]-'1';
        if (D==INDEX_NONE) continue;
        if (D<0 || D>=DeviceCount || Next.Contains(D) || ++Count>LocalLimit) return false;
        Next[(I/Width)*PerTeam()+I%Width]=D;
    }
    Reset(PerTeam());
    Slots=MoveTemp(Next);
    return true;
}

void FCourtSeats::Route(FMatch& M,float Dt,const FCameraBasis& View)
{
    if (M.TeamSize!=PerTeam())
    {
        for (auto& Control:Selections) Control={};
        return;
    }
    M.LocalTeams=!Watching();
    M.Human=M.Selected=-1; // The single-player path would suppress Steer on handover.
    const bool Suspended=M.Paused || Paused || M.Phase==EPlay::Final;
    int Previous[FMatch::MaxPlayers];
    for (int I:M.Players())
    {
        Previous[I]=Driver(I);
        M.Script[I]={};
        M.Cpu[I]=true;
    }

    // Reserve every continuing player's pick before assigning a reconnect.
    // SwitchChoice uses this same CPU mask to exclude occupied teammates.
    for (int D:Slots)
    {
        if (D<0) continue;
        auto& Control=Selections[D];
        if (!Devices[D].Connected)
        {
            Control={};
            Control.Disconnected=true;
        }
        else if (Control.Selected>=0) M.Cpu[Control.Selected]=false;
    }
    for (int Side:{0,1})
    {
        const auto Team=M.TeamPlayers(Side);
        int Count=0;
        for (int I:Team)
        {
            const int D=Slots[I];
            if (D<0 || !Devices[D].Connected) continue;
            ++Count;
            int& Pick=Selections[D].Selected;
            if (Pick>=0) continue;
            Devices[D].Sticks={};
            Pick=I;
            if (!M.Cpu[I])
                for (int J:Team)
                    if (M.Cpu[J]) { Pick=J; break; }
            M.Cpu[Pick]=false;
        }
        for (int I:Team)
        {
            const int D=Slots[I];
            if (D<0 || !Devices[D].Connected) continue;
            auto& Dev=Devices[D];
            auto& Control=Selections[D];
            int& Pick=Control.Selected;
            const bool Attack=Side==M.Team;
            // Follow secure possession, never a pass in flight. Co-op partners
            // keep their own players and a free third teammate can receive.
            if (Attack && Count==1 && !Suspended && M.Phase!=EPlay::Pass)
            {
                const int Carrier=M.Phase==EPlay::Inbound ? M.PassReceiver : M.Owner;
                if (M.TeamOf(Carrier)==Side) Pick=Carrier;
            }
            if (Suspended || Control.Disconnected)
            {
                Control.Disconnected=false;
                Dev.Sticks.Cancel(M,Dev.Input.Flick);
                Dev.Input={}; // Consume the menu/reconnect sample, preserving Poll's hardware edge state.
                M.Gestures[Pick]={};
                M.Gestures[Pick].Latched=Dev.Sticks.Blocked;
                M.LateActions[Pick]={};
                continue;
            }

            // A hand already up when we steal must not become a fresh crossover
            // when the carrier changes and ReadStick starts using another slot.
            if (Previous[Pick]!=D && Attack && Dev.Sticks.Blocked)
                M.Gestures[Pick].Latched=true;
            FCommands C=Dev.Input;
            Dev.Sticks.Decode(M,Pick,C,Dt,D==0,View);
            if (!Attack && C.Pass)
            {
                Pick=M.SwitchChoice(Pick,C.Move);
                M.Cpu[Pick]=false; // Also reserve the new pick for simultaneous edges.
            }
            C.Pass&=Attack && Pick==M.Owner;
            if (C.Pass) C.PassTarget=M.CommandReceiver(Pick,C);
            M.Script[Pick]=C;
        }
    }
    for (int I:M.Players())
    {
        const int D=Driver(I);
        M.Cpu[I]=D<0;
        if (D!=Previous[I])
        {
            M.LateActions[I]={};
            if (Previous[I]>=0) M.Gestures[I]={};
        }
    }
}

void FCourtSeats::ClearPresses(FMatch& Match)
{
    for (auto& C:Match.Script)
    {
        C.Pass=C.Shoot=C.Release=C.Reach=C.Jump=C.Pick=C.Special=C.SpecialUp=C.CallScreen=C.Ultimate=false;
        C.Flick={};
        C.Spin=0;
    }
}
