#pragma once
#include "CourtControls.h"

// The focused card and its side panel share the same rows and device prompts.
struct FDraftProfile
{
    const FAthleteRow* LegacySkill=nullptr;
    bool PlaystyleOnly=false;
    FString Position,Heading,Playstyle;
    TArray<FString> Moves;

    static FString Sentence(FName Type,bool Guard)
    {
        if (Type=="Highflyer") return Guard ?
            TEXT("Explosive perimeter slasher who blows past defenders to finish above the rim.") :
            TEXT("Athletic paint finisher who skies for lob dunks, posters, and putbacks.");
        if (Type=="Playmaker") return Guard ?
            TEXT("Crafty floor general who breaks down defenses and threads passes to open teammates.") :
            TEXT("Point-forward creator who runs the offense from the wing and punishes switches.");
        if (Type=="Scorer") return Guard ?
            TEXT("Relentless three-level bucket-getter who creates space off the dribble anywhere on the court.") :
            TEXT("Versatile inside-out scorer who bullies mismatches in the mid-range and around the rim.");
        if (Type=="Sharpshooter") return Guard ?
            TEXT("Quick-trigger perimeter sniper who stretches the floor and punishes any daylight from deep.") :
            TEXT("Floor-spacing stretch forward who pulls bigs out of the paint and drains catch-and-shoot threes.");
        if (Type=="Rim Protector") return Guard ?
            TEXT("Fearless shot-challenging guard who smothers jumpers and erases attempts at the rim.") :
            TEXT("Physical paint anchor who walls off drives, erases shots at the rim, and owns the glass.");
        if (Type=="Lockdown") return Guard ?
            TEXT("Pesky perimeter lockdown who hounds ball handlers, jumps passing lanes, and forces turnovers.") :
            TEXT("Lengthy defensive disruptor who clamps wings, pokes balls loose, and sparks fast breaks.");
        return {};
    }

    FDraftProfile(const FAthleteRow& Hero,const FString& Body,int TeamSize,const FCourtGlyphs& Glyphs)
    {
        if (TeamSize!=3)
        {
            LegacySkill=&Hero;
            Position=Body;
            return;
        }
        const bool Guard=Body.Equals(TEXT("Guard"),ESearchCase::IgnoreCase);
        Position=Guard ? TEXT("GUARD") : TEXT("FORWARD");
        if (Hero.Id=="james")
        {
            PlaystyleOnly=true;
            Playstyle=Hero.Playstyle;
            return;
        }
        Heading=Position+TEXT(" \u00B7 ")+Hero.StarArchetype.ToString().ToUpper();
        Playstyle=Sentence(Hero.StarArchetype,Guard);
        // Keep each button chord and its move on the same line.
        FCourtBindings::Get(TeamSize).SigHint(Hero.Id,Glyphs).ParseIntoArray(Moves,TEXT("  /  "),true);
    }
};
