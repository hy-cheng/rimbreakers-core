#include "CircuitRun.h"
#include "CircuitData.h"
#include "Kismet/GameplayStatics.h"

namespace CircuitRunDetail
{
using namespace Circuit;
using FList=TArray<FString>;
const FList Rarities={"Common","Rare","Epic","Legendary"};
const FList Roles={"Offense","Defense"};

FString Take(FRandomStream& Stream,FList& List)
{
    int Index=Stream.RandRange(0,List.Num()-1);
    FString Value=List[Index];
    List.RemoveAtSwap(Index);
    return Value;
}

int Roll(FRandomStream& Stream,const FCircuitRow& Data,const FString& Prefix,int Floor=0,int Ceiling=3)
{
    int Total=0;
    for(int I=Floor;I<=Ceiling;++I) Total+=Data.Num(Prefix+Rarities[I]);
    int Ticket=Stream.RandRange(1,FMath::Max(Total,1));
    for(int I=Floor;I<=Ceiling;++I)
        if((Ticket-=Data.Num(Prefix+Rarities[I]))<=0) return I;
    return Floor;
}

FList Athletes(const FString& Role,const FList& Exclude)
{
    return Group("athletes").FilterByPredicate([&](const FString& Id){
        return Row(Id).Get("role")==Role && !Exclude.Contains(Id);
    });
}

int Best(const FString& Id)
{
    const auto& D=Row(Id).Live();
    return FMath::Max3(FMath::Max(D.Finish,D.Range),FMath::Max3(D.Power,D.Steal,D.Block),FMath::Max(D.Handle,D.Pace));
}
}
using namespace CircuitRunDetail;

int FCircuitRun::Effect(const FString& Key) const
{
    for(int I=Level;I>=2;--I)
    {
        auto Value=Row("level"+FString::FromInt(I)).Get("effect."+Key);
        if(!Value.IsEmpty()) return Value=="elite_only"?1:FCString::Atoi(*Value);
    }
    return 0;
}

FRandomStream FCircuitRun::Random(int Salt) const
{
    return FRandomStream(int32(HashCombineFast(uint32(Seed),uint32(Salt))));
}

void FCircuitRun::Draft()
{
    auto Stream=Random(1);
    for(int I=1;I<=3;++I)
    {
        auto Candidates=Group("bosses").FilterByPredicate([I](const FString& Id){return Row(Id).Num("leg")==I;});
        Bosses.Add(Take(Stream,Candidates));
    }
}

TArray<FCircuitNode> FCircuitRun::Map(int At) const
{
    const int Col=At%5, Stage=At/5;
    auto Stream=Random(100+At+Revisions.FindRef(FString::FromInt(At))*1000);
    TArray<FCircuitNode> Nodes;
    if(Col%2)
    {
        FList Types=Col==1?FList{"Shop","Event","Tryout"}:FList{"Shop","Event","Rest"};
        if(Roster.Num()==4) Types.Remove("Tryout");
        if(Col==3 && Stage==2) { Nodes.AddDefaulted_GetRef().Kind="Rest"; Types.Remove("Rest"); }
        while(Nodes.Num()<2) Nodes.AddDefaulted_GetRef().Kind=Take(Stream,Types);
        return Nodes;
    }
    auto VenueStream=Random(50+Stage);
    FList Venues=Group("courts").FilterByPredicate([Stage](const FString& Id){
        return Row(Id).Num("leg")==Stage+1 && Row(Id).Get("role").IsEmpty();
    });
    if(Col==2 && Venues.Num()>1) Take(VenueStream,Venues);
    const FString Venue=Take(VenueStream,Venues);
    const auto& Difficulty=Row("match"+FString::FromInt(Stage*3+Col/2+1));
    for(int B=0;B<(Col==4?1:2);++B)
    {
        const bool Elite=Col==2 && (B || Effect("column3"));
        const FString Prefix=Elite?"elite.":"";
        FCircuitNode& N=Nodes.AddDefaulted_GetRef();
        N.Kind=Col==4?"Boss":Elite?"Elite":"Match";
        N.Court=Venue;
        N.Tier=FMath::Min(3,Difficulty.Num(Prefix+"tier")+Effect("rivalTier")+int(Callout && At==Stop));
        N.Offset=Difficulty.Num(Prefix+"ratingOffset")+Effect("rivalRatingOffset");
        N.Budget=Difficulty.Num(Prefix+"budget")+Effect("rivalCardBudget");
        N.Mods=Difficulty.Num(Prefix+"modifiers")+Effect("rivalModifiers");
        if(Col==4)
        {
            N.Boss=Bosses[Stage];
            const auto& BossRow=Row(N.Boss);
            N.Court=BossRow.Get("court");
            N.Cards=BossRow.List("cards");
            N.Relics=BossRow.List("modifiers");
            N.Rules.Add(N.Boss);
            FList Others=Group("bosses");
            for(auto& Id:Bosses) Others.Remove(Id);
            if(Stage==2)
            {
                FList Earlier=Others.FilterByPredicate([](const FString& Id){return Row(Id).Num("leg")<3;});
                N.Rules.Add(Take(Stream,Earlier));
                Others.Remove(N.Rules.Last());
            }
            if(Effect("bossRules")) N.Rules.Add(Take(Stream,Others));
        }
        for(const FString& Role:Roles)
        {
            auto Available=Athletes(Role,Roster);
            if(B && Role=="Offense") Available.Remove(Nodes[0].Rivals[0]);
            FString Pick;
            if(Col==4)
            {
                for(auto& Id:Row(N.Boss).List(Role.ToLower()))
                    if(Available.Contains(Id)) {Pick=Id; break;}
                if(Pick.IsEmpty())
                {
                    Available.Sort([](const FString& L,const FString& R){return Best(L)>Best(R);});
                    Pick=Available[0];
                }
            }
            else Pick=Take(Stream,Available);
            N.Rivals.Add(Pick);
        }
        int Remaining=N.Budget;
        for(auto& Id:N.Cards) Remaining-=Row(Id).Num("budget");
        auto Moves=Group("moves").FilterByPredicate([](const FString& Id){return Row(Id).Get("type")=="Technique";});
        // Seeded fit breaks ties in loadouts only, never in AI decisions.
        TMap<FString,int> Fit;
        for(const auto& Id:Moves)
        {
            const auto& D=Row(N.Rivals[Row(Id).Get("phase")=="offense"?0:1]).Live();
            const auto KeyStat=Row(Id).Get("keyStat");
            int Skill=KeyStat=="finish"?D.Finish:KeyStat=="range"?D.Range:KeyStat=="block"?D.Block:(KeyStat=="steal" || KeyStat=="guard")?D.Steal:
                KeyStat=="handle"?D.Handle:KeyStat=="power"?D.Power:D.Pace;
            Fit.Add(Id,Skill+Stream.RandRange(0,25));
        }
        Moves.StableSort([&](const FString& L,const FString& R){return Fit[L]<Fit[R];});
        while(Remaining>0 && Moves.Num())
        {
            FString Id=Moves.Pop();
            auto& Card=Row(Id);
            if(Card.Num("budget")>Remaining || N.Cards.Contains(Id)) continue;
            int Same=0;
            for(auto& Equipped:N.Cards) Same+=Row(Equipped).Get("phase")==Card.Get("phase");
            if(Same>=(N.Tier?2:1)) continue;
            N.Cards.Add(Id);
            Remaining-=Card.Num("budget");
        }
        auto Items=Group("modifiers");
        while(N.Relics.Num()<N.Mods && Items.Num()) N.Relics.AddUnique(Take(Stream,Items));
    }
    return Nodes;
}

FString FCircuitNode::Describe(bool Extra) const
{
    if(Court.IsEmpty()) return Kind;
    FString Summary=(Boss.IsEmpty()?Kind:Label(Boss))+"  /  "+Label(Court);
    for(auto& Id:Rivals) Summary+="   "+Label(Id);
    Summary+=FString::Printf(TEXT("   T%d   %+d"),Tier,Offset);
    for(auto& Id:Cards) Summary+="   "+Label(Id);
    for(auto& Id:Relics) Summary+="   "+Label(Id);
    for(auto& Id:Rules) { Summary+="\n"+Row(Id).Get("rule.text"); if(!Extra) break; }
    return Summary;
}

void FCircuitRun::Sign(const FString& Id)
{
    int StartTier=Roster.Num()<2?0:FMath::Max(0,FMath::Min(Tier[Roster[0]],Tier[Roster[1]])-1);
    Roster.Add(Id);
    Tier.Add(Id,StartTier);
    const auto& D=Row(Id);
    const FString Slot=Id+(D.Get("role")=="Offense"?"Skill0":"Skill1");
    if(!Slots.FindKey(D.Get("skill"))) {Slots.Add(Slot,D.Get("skill")); Bag.Remove(D.Get("skill"));}
    if(StartTier>=2 && !Slots.FindKey(D.Get("trait"))) {Slots.Add(Id+"Trait",D.Get("trait")); Bag.Remove(D.Get("trait"));}
}

bool FCircuitRun::Equip(const FString& Who,const FString& Card,int Side)
{
    if(!Roster.Contains(Who) || !Bag.Contains(Card) || Slots.FindKey(Card) || Side<0 || Side>1) return false;
    const auto& Value=Row(Card);
    const FString Type=Value.Get("type"), Phase=Value.Get("phase");
    if(Type=="Trait") { if(Tier[Who]<2) return false; }
    else
    {
        if(Type!="Skill" && Type!="Technique") return false;
        if(Phase!="flex" && Phase!=Roles[Side].ToLower()) return false;
        if(Row(Who).Get("role")!=Roles[Side] && Tier[Who]<(Type=="Skill"?3:1)) return false;
        if(Type=="Technique")
        {
            auto Other=Slots.FindRef(Who+Type+FString::FromInt(1-Side));
            if(!Other.IsEmpty() && Row(Other).Get("replaces")==Value.Get("replaces")) return false;
        }
    }
    FString& Slot=Slots.FindOrAdd(Who+Type+(Type=="Trait"?FString():FString::FromInt(Side)));
    if(!Slot.IsEmpty()) Bag.AddUnique(Slot);
    Slot=Card;
    Bag.Remove(Card);
    return true;
}

void FCircuitRun::Advance()
{
    if(Stop%5==4) Scouted=false;
    ++Stop;
    Page="Map";
    Offers.Reset();
    Sold.Reset();
    Rerolls=0;
    Upgraded=false;
    Branch=0;
}

int FCircuitRun::Price(const FString& Id) const
{
    auto& Prices=Row("shopPrices");
    FString Key=Id;
    if(Id!="tierUpgrade" && Id!="reroll")
        Key=(Row(Id).Get("group")=="modifiers"?TEXT("modifier."):TEXT("move."))+Row(Id).Get("rarity");
    float Scale=1;
    for(int I=2;I<=Level;++I)
    {
        auto Value=Row("level"+FString::FromInt(I)).Get("effect.shopPriceMultiplier");
        if(!Value.IsEmpty()) Scale=FCString::Atof(*Value);
    }
    return FMath::RoundToInt(Prices.Num(Key)*Scale);
}

UCircuitSave* UCircuitSave::Read()
{
    auto* Save=Cast<UCircuitSave>(UGameplayStatics::LoadGameFromSlot(TEXT("CircuitV1"),0));
    if(!Save) { Save=NewObject<UCircuitSave>(); Save->Initialize(); }
    return Save;
}

bool UCircuitSave::Write()
{
    return UGameplayStatics::SaveGameToSlot(this,TEXT("CircuitV1"),0);
}

void UCircuitSave::Initialize()
{
    for(auto GroupName:{"athletes","moves","modifiers"})
        for(auto& Id:Group(GroupName)) if(Row(Id).Get("unlock")=="start") Grant(Id);
}

void UCircuitSave::Grant(const FString& Id)
{
    Owned.AddUnique(Id);
    if(Row(Id).Get("group")=="athletes")
    {
        Owned.AddUnique(Row(Id).Get("skill"));
        Owned.AddUnique(Row(Id).Get("trait"));
    }
}

void UCircuitSave::Begin(int Seed)
{
    Run=FCircuitRun{};
    Run.Level=FMath::Clamp(Level,1,Highest);
    Run.Conditions=Conditions;
    Run.Seed=Seed;
    Run.Draft();
    Run.Page="Draft";
    Run.Bag=Locker;
    Deal();
}

void UCircuitSave::Deal()
{
    auto Stream=Run.Random(Run.Redraft?3:2);
    Run.Deal.Reset();
    for(auto& Role:Roles)
    {
        auto Choices=Athletes(Role,{}).FilterByPredicate([this](const FString& Id){return Owned.Contains(Id);});
        for(int I=0;I<3;++I) Run.Deal.Add(Take(Stream,Choices));
    }
}

FString UCircuitSave::Draw(FRandomStream& Stream,FList Candidates,int Rank) const
{
    if(Candidates.IsEmpty()) return {};
    for(int Step=0;Step<4;++Step)
    {
        int Wanted=Step+Rank<=3?Step+Rank:3-Step;
        auto Matches=Candidates.FilterByPredicate([&](const FString& Id){return Row(Id).Get("rarity")==Rarities[Wanted];});
        if(Matches.Num()) return Take(Stream,Matches);
    }
    return Take(Stream,Candidates);
}

FString UCircuitSave::Odds() const
{
    const auto& Packs=Row("packs");
    FString Text;
    for(const FString& Prefix:FList{"move.oddsSlots1to2","move.oddsSlot3","athlete.odds"})
    {
        Text+=Prefix=="athlete.odds"?"\nAthlete":Prefix=="move.oddsSlot3"?"\nMove 3 / Rare+":"Move 1-2";
        for(auto& R:Rarities)
        {
            int Chance=Packs.Num(Prefix+"."+R);
            if(Chance) Text+=FString::Printf(TEXT("   %s %d%%"),*R,Chance);
        }
    }
    if(Guarantees.Num()) Text+="\nNext Athlete guarantee   "+Label(Guarantees[0]);
    return Text+FString::Printf(TEXT("\nLegendary pack: 1 Legendary + 2 Rare+   |   Boss: 3 Rare+\nLegendary by Move pack %d/%d. Unowned only, exhausted ranks step up then down."),Dry+1,Packs.Num("move.pityLegendaryAt"));
}

void UCircuitSave::OpenPack()
{
    if(Queue.IsEmpty()) return;
    const FString Kind=Queue[0];
    Queue.RemoveAt(0);
    Reveals.Reset();
    auto Stream=FRandomStream(int32(HashCombineFast(++Opened,Stamps)));
    const auto& Packs=Row("packs");
    bool Move=Kind=="M" || Kind=="B", Hit=false;
    int Count=Packs.Num(Kind=="A"?"athlete.cards":Move?"move.cards":"legendary.cards");
    for(int I=0;I<Count;++I)
    {
        FList Options;
        for(auto Name:{"athletes","moves","modifiers"})
            for(auto& Id:Group(Name))
                if(!Owned.Contains(Id) && Row(Id).Get("unlock")!="athlete") Options.Add(Id);
        auto Filtered=Options.FilterByPredicate([&](const FString& Id){
            return Kind=="L" || (Row(Id).Get("group")=="athletes")==(Kind=="A");
        });
        FString Chosen;
        if(Kind=="A")
        {
            while(Guarantees.Num() && Chosen.IsEmpty())
            {
                auto Id=Guarantees[0];
                Guarantees.RemoveAt(0);
                if(!Owned.Contains(Id)) Chosen=Id;
            }
        }
        bool Guaranteed=(Kind=="L" && !I) || (Move && Dry+1>=Packs.Num("move.pityLegendaryAt") && I==Count-1 && !Hit);
        int Rank=Guaranteed?3:Roll(Stream,Packs,Kind=="A"?"athlete.odds.":Kind=="M" && I<2?"move.oddsSlots1to2.":"move.oddsSlot3.");
        if(Chosen.IsEmpty()) Chosen=Draw(Stream,Filtered.Num()?Filtered:Options,Rank);
        if(Chosen.IsEmpty()) { Reveals.Add("Frame "+FString::FromInt(++Frames)); continue; }
        Grant(Chosen);
        Hit|=Row(Chosen).Get("rarity")=="Legendary";
        Reveals.Add(Row(Chosen).Get("rarity")+"   "+Label(Chosen));
    }
    if(Move) Dry=Hit?0:FMath::Min(Dry+1,Packs.Num("move.pityLegendaryAt")-1);
}

FList UCircuitSave::Pool(bool Mods) const
{
    return Owned.FilterByPredicate([&](const FString& Id){
        return Row(Id).Get("group")==(Mods?"modifiers":"moves") && !Run.Bag.Contains(Id)
            && !Run.Slots.FindKey(Id) && !Run.Mods.Contains(Id) && !Run.Offers.Contains(Id) && !Run.Sold.Contains(Id);
    });
}

void UCircuitSave::Picks(int Count,int Minimum,bool Mods)
{
    auto Stream=Run.Random(300+Run.Stop+30*Run.Rerolls+60*int(Mods));
    bool EarlyShop=Run.Page=="Shop" && Run.Leg()<3;
    for(int I=0;I<Count;++I)
    {
        auto Choices=Pool(Mods);
        if(EarlyShop) Choices.RemoveAll([](const FString& Id){return Row(Id).Get("rarity")=="Legendary";});
        int Rank=Roll(Stream,Row("inRunRarityByLeg"),FString::FromInt(Run.Leg())+".",Minimum,EarlyShop?2:3);
        auto Item=Draw(Stream,Choices,Rank);
        if(Item.IsEmpty()) break;
        Run.Offers.Add(Item);
    }
}

void UCircuitSave::Stock()
{
    Run.Offers.Reset();
    Picks(3+Run.Effect("shopMoveCards"),0,false);
    Picks(2,0,true);
}

void UCircuitSave::Enter(int Branch)
{
    if(Run.Page!="Map" || !Run.Map(Run.Stop).IsValidIndex(Branch)) return;
    Run.Branch=Branch;
    Run.Offers.Reset();
    auto N=Run.Current();
    Run.Page=N.Court.IsEmpty()?N.Kind:"Scout";
    auto Stream=Run.Random(600+Run.Stop);
    if(Run.Page=="Shop") Stock();
    if(Run.Page=="Tryout")
    {
        for(auto& Role:Roles)
        {
            int Space=2;
            for(auto& Id:Run.Roster) Space-=Row(Id).Get("role")==Role;
            if(!Space) continue;
            auto Available=Athletes(Role,Run.Roster);
            Available.RemoveAll([&](const FString& Id){return !Owned.Contains(Id);});
            int Count=Run.Roster.Num()==2?1:2;
            while(Count-- && Available.Num()) Run.Offers.Add(Take(Stream,Available));
        }
    }
    if(Run.Page=="Rest") Run.RestChoice=Run.Effect("restOptions")?Stream.RandRange(1,2):0;
    if(Run.Page=="Event")
    {
        FList Events={"Night Practice","Film Room","Sneaker Drop","Sponsor Shoot","Rival Callout","Fan Mail","Hype Reel"};
        if(Run.Bag.Num()) Events.Add("Card Trader");
        if(Run.Roster.Num()>2) Events.Add("Mentor");
        Run.Event=Take(Stream,Events);
        if(Run.Event=="Film Room") Picks(2,0,false);
        if(Run.Event=="Fan Mail")
        {
            auto Options=Pool(false);
            for(int I=0;I<2 && Options.Num();++I)
            {
                auto Pick=Draw(Stream,Options,0);
                Options.Remove(Pick);
                Run.Offers.Add(Pick);
            }
        }
    }
}

void UCircuitSave::Reward()
{
    auto Kind=Run.Current().Kind;
    Run.Offers.Reset();
    if(Run.Page=="Tier")
    {
        Run.Page="Card";
        Picks(3,Kind=="Match"?0:Kind=="Boss" && Run.Leg()>1?2:1,false);
    }
    else if(Run.Page=="Card" && (Kind!="Match" || Run.Callout))
    {
        Run.Page="Modifier";
        Picks(2,Run.Callout?1:0,true);
        Run.Callout=false;
    }
    else Run.Advance();
}

void UCircuitSave::Finish(int Home,int Away)
{
    if(Run.Page!="Playing" || Home==Away) return;
    Run.Result=FString::Printf(TEXT("%d - %d"),Home,Away);
    if(Home<Away) { Run.Page="Run Over"; return; }
    FCircuitNode Node=Run.Current();
    ++Wins;
    ++Run.Wins;
    Run.Hype=FMath::Max(0,Run.Hype-1);
    Run.Practice.Empty();
    Run.Sponsor=false;
    bool Final=Run.Stop==14;
    int Award=Final?4:Node.Kind=="Boss"?2:1;
    const auto& Packs=Row("packs");
    auto Track=Packs.List("trackSequence");
    int Before=Queue.Num();
    for(int I=0;I<Award;++I)
    {
        ++Run.Stamps;
        if(++Stamps%Packs.Num("stampsPerPack")==0)
        {
            int Index=Stamps/Packs.Num("stampsPerPack")-1;
            Queue.Add(Track.IsValidIndex(Index)?Track[Index]:(Index-Track.Num())%3==1?TEXT("A"):TEXT("M"));
        }
    }
    if(Node.Kind=="Boss" && !Defeated.Contains(Node.Boss))
    {
        Defeated.Add(Node.Boss);
        Queue.Add("B");
        auto Missing=Node.Rivals.FilterByPredicate([&](const FString& Id){return !Owned.Contains(Id) && !Guarantees.Contains(Id);});
        if(Missing.Num()) Guarantees.Add(Missing[0]);
        else
        {
            auto Stream=Run.Random(900+Run.Stop);
            auto Items=Group("moves");
            Items.Append(Group("modifiers"));
            Items.RemoveAll([&](const FString& Id){return Owned.Contains(Id) || Row(Id).Get("unlock")=="athlete";});
            auto Top=Items.FilterByPredicate([](const FString& Id){return Row(Id).Get("group")=="moves" && Row(Id).Get("rarity")=="Legendary";});
            auto Item=Draw(Stream,Top.Num()?Top:Items,3);
            if(Item.IsEmpty()) ++Frames;
            else { Grant(Item); Run.Result+="   + "+Label(Item); }
        }
    }
    if(Final)
    {
        FString Key=FString::FromInt(Run.Level);
        if(!Cleared.Contains(Key)) { Cleared.Add(Key); Queue.Add("L"); ++Frames; }
        Highest=FMath::Max(Highest,FMath::Min(10,Run.Level+1));
        Run.Page="Cleared";
    }
    else
    {
        Run.Credits+=Node.Kind=="Boss"?60:Node.Kind=="Elite"?45:30;
        Run.Page="Tier";
    }
    Run.Packs+=Queue.Num()-Before;
}
