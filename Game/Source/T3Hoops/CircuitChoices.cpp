#include "CircuitChoices.h"
#include "CircuitMatch.h"
#include "CircuitData.h"

namespace CircuitChoicesDetail
{
using namespace Circuit;
FString Number(int I){return FString::FromInt(I);}
FString DescribeCard(const FString& Id)
{
    const auto& Card=Row(Id);
    const auto Field=Card.Get("field");
    FString Text=Field=="Signature"?Card.Live().SignatureEffect:Field=="Skill"?Card.Live().SkillEffect:Card.Get("text");
    return Label(Id)+"  /  "+Card.Get("rarity")+"  "+Card.Get("phase")+"  "+Text;
}
FString Profile(const FString& Id,int Tier,int Offset=0)
{
    auto D=Row(Id).Live();
    FCircuitMatch::Rate(D,Tier,Offset);
    return FString::Printf(TEXT("%s  T%d   PAC %d   HND %d   FIN %d   RNG %d   STL %d   BLK %d   PWR %d   /   %s"),*Label(Id),Tier,D.Pace,D.Handle,D.Finish,D.Range,D.Steal,D.Block,D.Power,*D.UltimateName);
}
void Raise(FCircuitRun& R,const FString& Id)
{
    if(++R.Tier[Id]==2)
    {
        FString Trait=Row(Id).Get("trait");
        if(!R.Slots.FindKey(Trait)) {R.Slots.Add(Id+"Trait",Trait); R.Bag.Remove(Trait);}
    }
}
void Receive(FCircuitRun& R,const FString& Id)
{
    if(Row(Id).Get("group")=="modifiers" && R.Mods.Num()<4) R.Mods.AddUnique(Id);
    else R.Bag.AddUnique(Id);
}
FString Preview(const FCircuitRun& R,int At)
{
    FString Text;
    for(auto& Node:R.Map(At))
    {
        Text+="\n"+Node.Describe();
        if(R.Conditions && !Node.Court.IsEmpty()) Text+="  "+Row(Node.Court).Get("condition.text");
    }
    return Text;
}
}
using namespace CircuitChoicesDetail;

void FCircuitChoices::Add(FString LabelText,TFunction<void()> Action)
{
    Labels.Add(MoveTemp(LabelText));
    Actions.Add(MoveTemp(Action));
}

void FCircuitChoices::Build(UCircuitSave& Save)
{
    Labels.Reset(); Actions.Reset();
    auto& R=Save.Run;
    FString Page=R.Page;
    Heading=FString::Printf(TEXT("CIRCUIT %d     /     %s"),Page=="Hub"?Save.Level:R.Level,*Page.ToUpper());
    Detail=FString::Printf(TEXT("Leg %d / 3     Stop %d / 5     %d wins     %d CR     %d stamps     %d packs"),R.Leg(),R.Stop%5+1,R.Wins,R.Credits,Save.Stamps,Save.Queue.Num());
    if(Page=="Continue")
    {
        Detail+="\n"+Profile(R.Roster[0],R.Tier[R.Roster[0]])+"\n"+Profile(R.Roster[1],R.Tier[R.Roster[1]]);
        Add(R.Back=="Scout"?"Continue from tipoff":"Continue at map",[&R]{R.Page=R.Back;});
        Add("Title",[&R]{R.Page="Title";});
    }
    else if(Page=="Hub")
    {
        Detail=FString::Printf(TEXT("%d career wins    %d stamps    %d packs    %d / 80 owned    %d frames\n"),Save.Wins,Save.Stamps,Save.Queue.Num(),Save.Owned.Num(),Save.Frames);
        auto Track=Row("packs").List("trackSequence");
        int Interval=Row("packs").Num("stampsPerPack");
        int Next=Save.Stamps/Interval;
        FString NextCode=Track.IsValidIndex(Next)?Track[Next]:(Next-Track.Num())%3==1?TEXT("A"):TEXT("M");
        Detail+="Next "+FString(NextCode=="M"?"Move":"Athlete")+" pack in "+Number(Interval-Save.Stamps%Interval)+" stamps    /    "+Number(Save.Defeated.Num())+" of 6 champions beaten\n";
        for(int I=1;I<=Save.Level;++I) Detail+=Row("level"+Number(I)).Get("text")+"  ";
        Add("Start run   /   One loss ends the run",[&Save]{Save.Begin(FMath::Rand());});
        if(Save.Highest>1) Add("Change level",[&Save]{ Save.Level=Save.Level%Save.Highest+1; });
        Add("Earned packs and odds",[&R]{R.Page="Packs";});
        Add("Collection and locker",[&R]{R.Page="Collection";});
        Add(R.Conditions?"Court conditions   ON":"Court conditions   OFF",[&R,&Save]{R.Conditions=Save.Conditions=!Save.Conditions;});
        Add("Title",[&R]{R.Page="Title";});
    }
    else if(Page=="Collection")
    {
        int Capacity=Save.Cleared.Num()?1+int(Save.Cleared.Contains("5")):0;
        Detail="Locker   "+Number(Save.Locker.Num())+" / "+Number(Capacity)+"   Common or Rare after first clear";
        Add("Hub",[&R]{R.Page="Hub";});
        for(auto& Id:Save.Owned)
        {
            bool Eligible=Row(Id).Get("group")!="athletes" && Row(Id).Num("budget")<=2;
            Add((Save.Locker.Contains(Id)?TEXT("[Carry]   "):TEXT(""))+DescribeCard(Id),[&Save,Id,Capacity,Eligible]{
                if(!Save.Locker.Remove(Id) && Eligible && Save.Locker.Num()<Capacity) Save.Locker.Add(Id);
            });
        }
    }
    else if(Page=="Packs")
    {
        Detail=Save.Odds()+"\n"+FString::Join(Save.Reveals,TEXT("     "));
        if(Save.Queue.Num())
        {
            FString Code=Save.Queue[0];
            Add(FString("Open earned pack   /   ")+(Code=="A"?"Athlete":Code=="B"?"Boss":Code=="L"?"Legendary":"Move"),[&Save]{Save.OpenPack();});
        }
        Add("Hub",[&R,&Save]{Save.Reveals.Reset(); R.Page="Hub";});
    }
    else if(Page=="Draft")
    {
        Detail=R.Roster.Num()?"Choose Defense to join "+Label(R.Roster[0]):FString("Choose Offense   /   Defense deal");
        if(!R.Roster.Num()) for(int I=3;I<6;++I) Detail+="   "+Label(R.Deal[I]);
        for(int I=0;I<3;++I)
        {
            auto Id=R.Deal[I+3*R.Roster.Num()];
            Add(Profile(Id,0)+"   /   "+Row(Id).Live().SignatureName,[&R,Id]{ R.Sign(Id); if(R.Roster.Num()==2) R.Page="Map"; });
        }
        if(!R.Redraft && Save.Wins>=10 && !R.Roster.Num()) Add("Redeal both piles",[&Save,&R]{R.Redraft=true; Save.Deal();});
    }
    else if(Page=="Map")
    {
        Detail+="\nChampion    "+R.Map(R.Stop/5*5+4)[0].Describe(R.Scouted);
        if(R.Scouted && R.Stop%5==4 && R.Stop<14) Detail+=Preview(R,R.Stop+1);
        auto Nodes=R.Map(R.Stop);
        for(int I=0;I<Nodes.Num();++I) Add(Nodes[I].Describe(R.Scouted),[&Save,I]{ Save.Enter(I); });
        Add("Loadout",[&R]{R.Back="Map"; R.Page="Loadout";});
        Add("View route",[&R]{R.Page="Route";});
        Add("Save and return to title",[&R]{R.Page="Title";});
    }
    else if(Page=="Route")
    {
        for(int At=R.Stop;At<R.Leg()*5;++At)
        {
            TArray<FString> Names;
            for(const auto& Node:R.Map(At)) Names.Add(Node.Kind+(Node.Court.IsEmpty()?FString():"  /  "+Label(Node.Court)));
            Detail+="\n"+Number(At%5+1)+"    "+FString::Join(Names,TEXT("    or    "));
        }
        Add("Map",[&R]{R.Page="Map";});
    }
    else if(Page=="Scout")
    {
        auto Node=R.Current();
        Detail+="\n"+Node.Describe();
        for(auto& Id:Node.Rivals) Detail+="\n"+Profile(Id,Node.Tier,Node.Offset);
        if(R.Conditions) Detail+="\n"+Row(Node.Court).Get("condition.text");
        if(R.Sponsor) Detail+="   Starting turbo 50";
        if(R.Hype) Detail+="   +20 Ultimate";
        if(!R.Practice.IsEmpty()) Detail+="   "+Label(R.Practice)+" +5 "+R.Stat;
        if(R.Callout) Detail+="   Callout / Rare+ modifier";
        Detail+=R.Stop==14?"   Clear +4 stamps":Node.Kind=="Elite"?"   +45 CR / Rare+ / modifier":Node.Kind=="Boss"?"   +60 CR / card / modifier":"   +30 CR / card";
        Add("Tip off    "+Label(R.Roster[0])+"  +  "+Label(R.Roster[1]),[&R]{R.Page="Playing";});
        for(int I=2;I<R.Roster.Num();++I) Add("Start "+Profile(R.Roster[I],R.Tier[R.Roster[I]]),[&R,I]{
            R.Roster.Swap(I,Row(R.Roster[I]).Get("role")=="Offense"?0:1);
        });
        Add("Loadout",[&R]{R.Back="Scout"; R.Page="Loadout";});
        Add("Map",[&R]{R.Page="Map";});
    }
    else if(Page=="Loadout")
    {
        if(!FCircuitMatch::ApplyKit.IsBound()) Detail+="\nSwapped Skills, Traits and some Techniques are preview only. Mixed tiers disable Traits.";
        Add("Back",[&R]{R.Page=R.Back;});
        for(auto& Id:R.Roster)
        {
            Detail+="\n"+Label(Id)+"  T"+Number(R.Tier[Id]);
            for(auto Slot:{"Skill0","Technique0","Skill1","Technique1","Trait"})
            {
                FString Key=Id+Slot;
                if(R.Slots.Contains(Key)) Detail+="   "+Label(R.Slots[Key]);
            }
            for(auto& Item:R.Bag) for(int Side=0;Side<2;++Side)
            {
                FCircuitRun Check=R;
                if(Side && Row(Item).Get("type")=="Trait") continue;
                if(Check.Equip(Id,Item,Side))
                    Add(Label(Id)+"  /  "+(Row(Item).Get("type")=="Trait"?"Trait":Side?"Defense":"Offense")+"   "+DescribeCard(Item),
                        [&R,Id,Item,Side]{R.Equip(Id,Item,Side);});
            }
        }
        for(auto& Id:R.Mods) Add("Remove   "+DescribeCard(Id),[&R,Id]{R.Mods.Remove(Id); R.Bag.Add(Id);});
        if(R.Mods.Num()<4) for(auto& Id:R.Bag) if(Row(Id).Get("group")=="modifiers")
            Add("Equip   "+DescribeCard(Id),[&R,Id]{R.Bag.Remove(Id); R.Mods.Add(Id);});
    }
    else if(Page=="Run Over" || Page=="Cleared")
    {
        Detail+="\n"+R.Result+"     +"+Number(R.Stamps)+" stamps    +"+Number(R.Packs)+" earned packs";
        if(Page=="Run Over") Add("Return to title",[&R]{R.Page="Title";});
        else
        {
            Add("Run it back",[&Save,&R]{Save.Level=R.Level; Save.Begin(FMath::Rand());});
            Add("Hub",[&R]{R=FCircuitRun{};});
        }
    }
    else Between(Save);
}

void FCircuitChoices::Between(UCircuitSave& Save)
{
    auto& R=Save.Run;
    auto Page=R.Page;
    if(Page=="Event") {Event(Save); return;}
    if(Page=="Tier") Detail+="\nWIN   "+R.Result+"    /    Choose a tier upgrade";
    if(Page=="Shop")
    {
        for(auto& Id:R.Offers)
        {
            int Cost=R.Price(Id);
            Add((Cost>R.Credits?TEXT("[Need CR]  "):TEXT(""))+Number(Cost)+" CR    "+DescribeCard(Id),[&R,Cost,Id]{
                if(R.Credits>=Cost && R.Offers.Remove(Id)) { R.Credits-=Cost; Receive(R,Id); }
            });
        }
        for(auto& Id:R.Bag)
        {
            int Refund=FMath::FloorToInt(R.Price(Id)*FCString::Atof(*Row("shopPrices").Get("sellFraction")));
            Add("Trade in "+Label(Id)+"   +"+Number(Refund)+" CR",[&R,Id,Refund]{if(R.Bag.Remove(Id)) {R.Sold.AddUnique(Id); R.Credits+=Refund;}});
        }
        int Fee=R.Price("reroll");
        if(!R.Rerolls) Add("Reroll   "+Number(Fee)+" CR",[&R,&Save,Fee]{if(R.Credits>=Fee){R.Credits-=Fee; ++R.Rerolls; Save.Stock();}});
    }
    if(Page=="Shop" || Page=="Tier" || Page=="Rest")
    {
        if(!R.Upgraded && (Page!="Rest" || R.RestChoice!=2))
            for(auto& Id:R.Roster) if(R.Tier[Id]<3)
            {
                int Cost=Page=="Shop"?R.Price("tierUpgrade"):0;
                Add("Train   "+Label(Id)+"   T"+Number(R.Tier[Id]+1)+(Cost?"   "+Number(Cost)+" CR":FString()),[&Save,&R,Id,Cost,Page]{
                    if(R.Credits<Cost) return;
                    R.Credits-=Cost;
                    Raise(R,Id);
                    if(Page=="Shop") R.Upgraded=true;
                    else if(Page=="Tier") Save.Reward();
                    else R.Advance();
                });
            }
        if(Page=="Rest" && R.RestChoice!=1) Add("Scout   /   Reveal future rivals and rules",[&R]{R.Scouted=true; R.Advance();});
        if(Page=="Shop" || Labels.IsEmpty()) Add("Continue",[&R,&Save,Page]{if(Page=="Tier") Save.Reward(); else R.Advance();});
    }
    if(Page=="Tryout")
    {
        int Tier=FMath::Max(0,FMath::Min(R.Tier[R.Roster[0]],R.Tier[R.Roster[1]])-1);
        for(auto& Id:R.Offers) Add("Sign   "+Profile(Id,Tier),[&R,Id]{R.Sign(Id); R.Advance();});
        Add("Pass   +20 CR",[&R]{R.Credits+=20; R.Advance();});
    }
    if(Page=="Card" || Page=="Modifier")
    {
        for(auto& Id:R.Offers) Add(DescribeCard(Id),[&Save,&R,Id]{Receive(R,Id); Save.Reward();});
        if(Page=="Card") Add("Skip   +15 CR",[&R,&Save]{R.Credits+=15; Save.Reward();});
        else if(!R.Offers.Num()) Add("Continue",[&Save]{Save.Reward();});
    }
}

void FCircuitChoices::Event(UCircuitSave& Save)
{
    auto& R=Save.Run;
    const FString Name=R.Event;
    Detail+="\n"+Name;
    auto Credits=[&](int Amount){ Add(Amount?"+"+Number(Amount)+" CR":FString("Pass"),[&R,Amount]{R.Credits+=Amount; R.Advance();}); };
    if(Name=="Night Practice")
    {
        for(auto& Id:R.Roster) for(FString Stat:{"Pace","Handle","Finish","Range","Steal","Block","Power"})
            Add(Label(Id)+"   +5 "+Stat+" next match",[&R,Id,Stat]{R.Practice=Id; R.Stat=Stat; R.Advance();});
        Credits(15);
    }
    if(Name=="Film Room" || Name=="Fan Mail")
    {
        if(Name=="Film Room") Add("Scout champion and reroll next rivals",[&R]{
            R.Scouted=true; ++R.Revisions.FindOrAdd(Number(R.Stop+1)); R.Advance();
        });
        for(auto& Id:R.Offers) Add(DescribeCard(Id)+(Name=="Fan Mail"?"   +10 CR":""),[&R,Id,Name]{
            Receive(R,Id); if(Name=="Fan Mail") R.Credits+=10; R.Advance();
        });
        if(Labels.IsEmpty()) Credits(10);
    }
    if(Name=="Sponsor Shoot")
    {
        Add("+40 CR   /   Start next match with 50 turbo",[&R]{R.Credits+=40; R.Sponsor=true; R.Advance();});
        Credits(0);
    }
    if(Name=="Rival Callout")
    {
        Add("Rivals +1 tier next match   /   Win for Rare+ modifier",[&R]{R.Callout=true; R.Advance();});
        Credits(0);
    }
    if(Name=="Mentor")
    {
        for(int I=2;I<R.Roster.Num();++I) if(R.Tier[R.Roster[I]]<3)
            Add("Train   "+Label(R.Roster[I]),[&R,I]{Raise(R,R.Roster[I]); R.Advance();});
        Credits(20);
    }
    if(Name=="Hype Reel")
    {
        Add("Both starters +20 Ultimate for two matches",[&R]{R.Hype=2; R.Advance();});
        for(auto& Id:R.Bag) Add("Trade in "+Label(Id)+"   +"+Number(R.Price(Id))+" CR",[&R,Id]{ R.Credits+=R.Price(Id); R.Bag.Remove(Id); R.Advance(); });
    }
    if(Name=="Card Trader")
    {
        for(auto& Id:R.Bag)
        {
            auto& D=Row(Id);
            auto Options=Save.Pool(D.Get("group")=="modifiers");
            Options.RemoveAll([&](const FString& Item){return Row(Item).Get("type")!=D.Get("type") || Row(Item).Num("budget")!=D.Num("budget")+1;});
            if(Options.Num())
            {
                auto Next=Options[R.Random(780+R.Stop).RandRange(0,Options.Num()-1)];
                Add("Trade "+Label(Id)+" for one rarity higher",[&R,Id,Next]{R.Bag.Remove(Id); Receive(R,Next); R.Advance();});
            }
        }
        Credits(0);
    }
    if(Name=="Sneaker Drop")
    {
        auto Options=Save.Pool(false);
        Options.RemoveAll([](const FString& Id){return Row(Id).Get("type")!="Technique";});
        auto Stream=R.Random(810+R.Stop);
        auto& Weights=Row("inRunRarityByLeg");
        FString Prefix=Number(R.Leg())+".";
        int Ticket=Stream.RandRange(1,100);
        int Rank=Ticket<=Weights.Num(Prefix+"Common")?1:Ticket<=Weights.Num(Prefix+"Common")+Weights.Num(Prefix+"Rare")?2:3;
        auto Item=Save.Draw(Stream,Options,Rank);
        if(!Item.IsEmpty()) Add("Technique   /   one rank higher",[&R,Item]{Receive(R,Item); R.Advance();});
        Credits(25);
    }
}
