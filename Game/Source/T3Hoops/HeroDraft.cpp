#include "Hoops.h"
#include "FrontAudio.h"
#include "CourtGlyphDraw.h"
#include "DraftProfile.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Styling/CoreStyle.h"

void ACourtHUD::TickTeamSelect(float Dt)
{
    using Cue=FrontAudio::ECue;
    auto& DraftState=Selection;
    for (int& FocusIndex:DraftState.Focus)
        if (FocusIndex==INDEX_NONE || !FTeamSelect::Visible(Heroes[FocusIndex].Row))
            FocusIndex=FTeamSelect::NextVisible(Heroes,FocusIndex,1);
    if (DraftState.AwayPad>0 && !Seats.Devices[DraftState.AwayPad].Connected)
    {
        DraftState.AwayPad=INDEX_NONE;
        DraftState.Both=true;
        DraftState.SoloSide=1;
    }
    if (DraftState.HomePad>0 && !Seats.Devices[DraftState.HomePad].Connected)
        DraftState.HomePad=0;
    const auto& HomeKeys=Seats.MenuInput[DraftState.HomePad];
    if (DraftState.AwayPad<0 && HomeKeys.Y)
    {
        // Down takes over the away cursor. Up returns to home or delegates away to CPU.
        DraftState.Both=HomeKeys.Y>0 || DraftState.SoloSide==1;
        DraftState.SoloSide=HomeKeys.Y>0 ? 1 : 0;
        if (DraftState.SoloSide) DraftState.Ready[1]=false;
    }
    DraftState.BrowseCPU(Picks,Heroes,Dt);
    for (int Team=0;Team<2;++Team)
    {
        if (DraftState.AwayPad<0 && Team!=DraftState.SoloSide) continue;
        const auto& Keys=Seats.MenuInput[DraftState.Picker(Team)];
        if (!(Keys.X || Keys.Pick || Keys.Random || Keys.Undo || Keys.Ready)) continue;
        DraftError.Reset();
        auto& Error=DraftState.Error[Team];
        Error.Reset();
        auto& Index=DraftState.Focus[Team];
        Cue Sound=Cue::Move;
        if (Keys.Undo)
        {
            Sound=Cue::Back;
            if (!DraftState.Undo(Team) && !Team)
            {
                OpenFront(IsExhibition() ? EFront::Home : EFront::Controllers);
                return;
            }
        }
        else if (DraftState.Ready[Team]) continue;
        else if (Keys.Ready)
        {
            DraftState.Confirm(Team);
            if (!DraftState.Ready[Team]) Error=TEXT("PICK THREE TO CONFIRM");
            else if (DraftState.Both) DraftState.SoloSide=1-Team;
        }
        else if (Keys.X)
        {
            Index=FTeamSelect::NextVisible(Heroes,Index,Keys.X);
        }
        else if (!DraftState.Pick(Picks,Heroes,Team,Keys.Random))
            Error=DraftState.Count[Team]==M.TeamSize ? TEXT("CONFIRM OR UNDO") :
                DraftState.Contains(Picks,Team,Index) ? TEXT("ALREADY PICKED") : TEXT("NEED OFFENSE AND DEFENSE");
        else Sound=Keys.Random ? Cue::Shuffle : Cue::Select;
        FrontAudio::Play(this,Error.IsEmpty() ? Sound : Cue::Back);
        if (DraftState.AwayPad<0) break;
    }
    if (DraftState.Ready[0] && DraftState.Ready[1])
    {
        DraftError=DraftIssue();
        if (!DraftError.IsEmpty()) { DraftState.Ready[0]=false; return; }
        FrontAudio::Play(this,Cue::Equip);
        if (IsExhibition()) TravelToCourt();
        else OpenFront(EFront::CourtSelect);
    }
}

void ACourtHUD::DrawHeroDraft()
{
    auto Glyphs=ActiveGlyphs();
    const bool Trio=M.TeamSize==3;
    const auto& Bindings=FCourtBindings::Get(M.TeamSize);
    auto IsAuto=[&](const FAthleteRow& Row){ return Trio ? FMatch::AutoForPerson(Row) : Row.Trigger=="Auto"; };
    auto UltimateLabel=[&](const FAthleteRow& Row)
    {
        if (!Trio) return IsAuto(Row) ? FString(TEXT("AUTO \u00B7 ULTIMATE")) : Glyphs.Prompt(TEXT("{LB} ULTIMATE"));
        return IsAuto(Row) ? FString(TEXT("AUTO \u00B7 ULTIMATE")) : Bindings.Ultimate.Label(Glyphs)+TEXT(" ULTIMATE");
    };
    const FString Automatic=TEXT("Fires automatically when ready");
    float S=FMath::Min(Canvas->SizeX/1920.f,Canvas->SizeY/1080.f);
    V2 Origin((Canvas->SizeX-1920*S)*.5,(Canvas->SizeY-1080*S)*.5);
    const float ScreenScale=S;
    const V2 ScreenOrigin=Origin;
    auto At=[&](double X,double Y){return Origin+V2(X,Y)*S;};
    using Color=FLinearColor;
    const Color Paper(FColor(247,249,252)), InkBlue(FColor(11,17,28)), Panel(FColor(20,29,46)),
        CaptionColor(FColor(162,183,211)), Track(FColor(48,63,88)), Amber(FColor(253,209,2)),
        Rare(FColor(90,139,255)), Epic(FColor(181,117,255)), Ruby(FColor(224,15,59)), Wine(FColor(85,4,21)),
        Metal(FColor(255,222,128)), Bronze(FColor(176,110,23));
    auto Box=[&](float X,float Y,float W,float H,Color C){
        DrawRect(C,Origin.X+X*S,Origin.Y+Y*S,W*S,H*S);
    };
    auto Label=[&](FString Str,float X,float Y,float Size,Color C,float Width,bool Center=false,bool Shadow=false){
        auto Font=FCoreStyle::GetDefaultFontStyle("Bold",FMath::Max(8.f,Size*S*.56f));
        Font.FontObject=GEngine->GetLargeFont();
        FCourtPromptItem Item(At(X,Y),FText::FromString(Str),Font,C);
        Item.bCentreY=true;
        Item.bCentreX=Center;
        Item.Scale.X=FMath::Min(1.,Width*S/FMath::Max(1.,double(Item.GetTextSize(1).X)));
        if (Shadow) Item.EnableShadow(FLinearColor::Black,V2(2,2)*S);
        Item.Paint(Canvas);
    };
    auto Quad=[&](float X,float Y,float W,float H,float Tilt,Color A,Color B){
        const V2 P[]={At(X+Tilt,Y),At(X+W,Y),At(X+W-Tilt,Y+H),At(X,Y+H)};
        TArray<FCanvasUVTri> Tris;
        for (int K=1;K<=2;++K)
        {
            auto& T=Tris.AddDefaulted_GetRef();
            T.V0_Pos=P[0]; T.V1_Pos=P[K]; T.V2_Pos=P[K+1];
            T.V0_Color=A; T.V1_Color=B; T.V2_Color=K==1?B:A;
        }
        Canvas->K2_DrawTriangle(nullptr,MoveTemp(Tris));
    };
    auto Jewel=[&](float X,float Y,float R,Color C,bool Star){
        const int N=Star?10:4;
        auto P=[&](int J){
            const float Theta=J*2*PI/N;
            return At(X,Y)+V2(FMath::Sin(Theta),-FMath::Cos(Theta))*R*S*(Star && J%2?.45:1.);
        };
        TArray<FCanvasUVTri> Tris;
        for (int K=0;K<N;++K)
        {
            auto& T=Tris.AddDefaulted_GetRef();
            T.V0_Pos=At(X,Y); T.V1_Pos=P(K); T.V2_Pos=P(K+1);
            T.V0_Color=Star?C:Color(1,.23f,.26f);
            T.V1_Color=T.V2_Color=Star?C:(K<2?Ruby:Wine);
        }
        Canvas->K2_DrawTriangle(nullptr,MoveTemp(Tris));
    };
    DrawRect(InkBlue,0,0,Canvas->SizeX,Canvas->SizeY);
    const auto& Cards=DraftLayout();
    const bool Compact=Cards.CompactCards;
    auto Paragraph=[&](const FString& Value,float X,float Y,float Width,float Height,float FontSize,Color Ink)
    {
        TArray<FString> Words,Lines;
        Value.ParseIntoArrayWS(Words);
        const int Limit=FMath::Max(1,int(Width/(FontSize*.47f)));
        FString Row;
        for (const auto& Word:Words)
        {
            if (!Row.IsEmpty() && Row.Len()+Word.Len()+1>Limit) { Lines.Add(Row); Row.Reset(); }
            if (!Row.IsEmpty()) Row+=TEXT(" ");
            Row+=Word;
        }
        if (!Row.IsEmpty()) Lines.Add(Row);
        const float Step=FMath::Min(FontSize*1.12f,Height/FMath::Max(1,Lines.Num()));
        for (const auto& Str:Lines)
        {
            Label(Str,X,Y+Step*.5f,FMath::Min(FontSize,Step),Ink,Width);
            Y+=Step;
        }
    };
    constexpr float CardWidth=426, DualScale=.91f;
    // Both rows share a centre, mirrored about the divider.
    auto CardCenter=[](int Team){ return 960.f+(Team ? 1.f : -1.f)*(48.f+CardWidth*DualScale*.5f); };
    if (Compact)
    {
        Label(TEXT("TEAM SELECT"),48,47,42,Paper,570);
        Label(FTrioFront::ModeLabel(Watching()),960,47,26,CaptionColor,600,true);
        Box(959,95,2,878,Track);
        for (int Team=0;Team<2;++Team)
        {
            const float X=48+950*Team;
            const Color Accent(RingTheme.TeamPalette(Team));
            const bool CPU=Team && Selection.CPU();
            Box(X,84,874,4,Accent);
            Label(Team ? TEXT("AWAY") : TEXT("HOME"),X,119,35,Accent,135);
            Label(CPU ? TEXT("CPU") : Team && Selection.AwayPad>=0 ? TEXT("P2") : TEXT("P1"),X+142,119,24,Paper,110);
            Label(FString::Printf(TEXT("%d / %d"),Selection.Count[Team],M.TeamSize),X+817,119,29,Accent,108,true);
            for (int K=0;K<M.TeamSize;++K)
            {
                const float U=CardCenter(Team)+(K-(M.TeamSize-1)*.5f)*124-52;
                const bool Filled=K<Selection.Count[Team];
                Box(U,149,104,104,Filled ? Accent : Track);
                Box(U+3,152,98,98,Panel);
                if (Filled)
                {
                    const int Id=Picks[M.First(Team)+K];
                    if (FacePool[Id]) DrawTexture(FacePool[Id],At(U+3,152).X,At(U+3,152).Y,98*S,80*S,0,.06f,1,.82f);
                    Box(U,231,104,22,Accent);
                    Label(TEXT("LOCKED"),U+52,242,17,InkBlue,98,true);
                    Box(U+3,152,34,19,InkBlue);
                    Label(TEXT("#")+Heroes[Id].Row->JerseyNumber,U+20,162,15,Paper,32,true);
                }
                else Label(FString::FromInt(K+1),U+52,201,32,CaptionColor,90,true);
            }
        }
    }
    else
    {
        const auto& Header=Cards.Header;
        const FString Mode=IsExhibition() ? FString(TEXT("3v3 Exhibition (Test)")) :
            Compact ? FTrioFront::ModeLabel(Watching()) : FString(Watching()?TEXT("WATCH"):TEXT("QUICK PLAY"));
        Label(Mode,Header.ModeX,Header.TitleY,Header.ModeSize,Paper,Header.ModeWidth);
        Label(TEXT("CHOOSE ATHLETES"),960,Header.TitleY,36,Paper,640,true);
        const int Seconds=!Compact && MatchLength>0 ? MatchLength :
            FMath::RoundToInt(FMatch::RegulationSeconds(M.TeamSize,M.T.Regulation));
        Label(FString::Printf(TEXT("%d:%02d"),Seconds/60,Seconds%60),Header.ClockX,Header.TitleY,Header.ClockSize,Amber,110,true);
        for (int Team=0;Team<2;++Team)
        {
            const Color Accent(RingTheme.TeamPalette(Team));
            const float X=Header.Left+Header.Step*Team;
            Box(X,Header.Top,Header.Width,Header.Height,Panel);
            Box(X,Header.Top,Header.Width,Header.Edge,Accent);
            FString Caption=Team ? TEXT("AWAY") : TEXT("HOME");
            if (!Compact)
                for (int K=0;K<M.TeamSize;++K)
                    Caption+=(K ? FString(TEXT("   +   ")) : FString(TEXT("     /     ")))+
                        Seats.Label(Seats.DeviceAt(M.First(Team)+K));
            Label(Caption,X+Header.Width/2,Header.CaptionY,Header.CaptionSize,Accent,Header.CaptionWidth,true);
        }
    }
    const int Active=FMath::Clamp(Cursor-1,0,M.PlayerCount()-1);
    // One hero card painter for the focused hero and the original multi-card layout.
    const int VisibleCards=Compact ? 2 : M.PlayerCount();
    for (int I=0;I<VisibleCards;++I)
    {
        if (Compact) Glyphs=FCourtGlyphs::ForDevice(Selection.Picker(I));
        const int Pick=Compact ? Selection.Focus[I] : Picks[I];
        if (Compact && (Pick==INDEX_NONE || !FTeamSelect::Visible(Heroes[Pick].Row))) continue;
        const FHeroInfo& H=Heroes[Pick];
        if (!H.Row) continue;
        const auto& D=*H.Row;
        const FDraftProfile DraftBio(D,H.Body,M.TeamSize,Glyphs);
        auto MoveRows=[&](float Left,float Top,float Width,float Height,float Size)
        {
            const float Step=FMath::Min(Size*1.35f,Height/FMath::Max(1,DraftBio.Moves.Num()));
            for (const FString& Move:DraftBio.Moves)
            {
                Label(Move,Left,Top+Step*.5f,FMath::Min(Size,Step),Paper,Width);
                Top+=Step;
            }
        };
        const bool Legend=H.Rarity==5;
        const Color Edge=Legend?Metal:H.Rarity==4?Epic:Rare;
        const Color Tint=H.Tint;
        const float X=Compact ? CardCenter(I)-CardWidth*DualScale*.5f : 62+444*I+(I>=2?40:0);
        const float Y=Compact ? 271 : 115, W=CardWidth, Height=752;
        if (Compact)
        {
            Origin.Y+=76*S;
            const float U=I ? 1448 : 54, Span=418;
            const Color Accent(RingTheme.TeamPalette(I));
            auto Section=[&](float Top,const FString& Title,const FString& Name)
            {
                Box(U,Top,Span,2,Track);
                Label(Title,U,Top+24,20,Accent,Span);
                Label(Name.ToUpper(),U,Top+60,31,Paper,Span);
            };
            const float InfoX=I ? U+95 : U;
            const float InfoWidth=Span-95;
            Box(InfoX,142,InfoWidth,2,Track);
            if (DraftBio.PlaystyleOnly)
                Paragraph(DraftBio.Playstyle,InfoX,194,InfoWidth,130,27,Paper);
            else if (!DraftBio.LegacySkill)
            {
                Label(TEXT("POSITION  /  ARCHETYPE"),InfoX,166,20,Accent,InfoWidth);
                Label(DraftBio.Heading,InfoX,202,29,Paper,InfoWidth);
                Box(U,245,Span,2,Track);
                Label(TEXT("PLAYSTYLE"),U,269,20,Accent,Span);
                Paragraph(DraftBio.Playstyle,U,294,Span,130,27,Paper);
                Box(U,445,Span,2,Track);
                Label(TEXT("SIGNATURE MOVES"),U,469,20,Accent,Span);
                MoveRows(U,493,Span,121,26);
                Label(TEXT("Uses Turbo"),U,630,20,CaptionColor,Span);
                Section(664,UltimateLabel(D),D.UltimateName);
                Paragraph(D.UltimateCopy.ShortDesc,U,741,Span,70,22,Paper);
                Paragraph(D.UltimateCopy.UseWhen,U,813,Span,48,20,Amber);
            }
            else
            {
                Label(TEXT("POSITION"),InfoX,166,20,Accent,122);
                Label(H.Body,InfoX,202,29,Paper,130);
                Label(TEXT("STAR ARCHETYPE"),InfoX+145,166,20,Accent,176);
                Label(D.StarArchetype.ToString().ToUpper(),InfoX+145,202,29,Paper,176);
                Paragraph(H.PositionHint,U,220,Span,68,23,CaptionColor);
                Section(294,TEXT("TRAIT"),D.SkillName);
                Paragraph(D.TraitDesc,U,372,Span,84,22,CaptionColor);
                Section(463,Glyphs.Prompt(TEXT("SKILL ({RB})")),D.SignatureName);
                Paragraph(D.SignatureCopy.ShortDesc,U,540,Span,70,22,Paper);
                Paragraph(TEXT("Use: ")+D.SignatureCopy.UseWhen,U,612,Span,48,20,Accent);
                Section(664,TEXT("ULTIMATE"),D.UltimateName);
                Paragraph(D.UltimateCopy.ShortDesc,U,741,Span,70,22,Paper);
                const FString Prefix=D.Trigger=="Auto" ? FString(TEXT("AUTO \u00b7 ")) : Glyphs.Ultimate()+TEXT(" \u00b7 ");
                Paragraph(Prefix+D.UltimateCopy.UseWhen,U,813,Span,48,20,Amber);
            }
            // Keep the original card coordinates and scale the entire painter as a unit.
            S=ScreenScale*DualScale;
            Origin=ScreenOrigin+V2(X,Y)*(ScreenScale-S);
        }
        if (!Compact && I==Active)
        {
            const Color Highlight=FLinearColor(1,.80,.23);
            Box(X-8,Y-8,W+16,Height+16,Highlight);
            Box(X-5,Y-5,W+10,Height+10,InkBlue);
            const float Badge=X+(I%2?266:20);
            Quad(Badge,64,140,32,6,Amber,Amber);
            Label(TEXT("EDITING"),Badge+70,80,22,InkBlue,112,true);
        }
        if (Legend)
        {
            for (int J=4;J>0;--J)
                Box(X-3*J,Y-3*J,W+6*J,Height+6*J,Color(1,.5,.04,.035));
            Quad(X,Y,W*.5f,Height,0,Bronze,Metal);
            Quad(X+W*.5f,Y,W*.5f,Height,0,Metal,Bronze);
            Box(X+5,Y+5,W-10,Height-10,Ruby);
        }
        else Box(X,Y,W,Height,Edge);
        const float Border=Legend?7:4;
        Box(X+Border,Y+Border,W-2*Border,Height-2*Border,Panel);
        {
            if (!HeroArt[Pick])
            {
                const FString AssetKey=D.Id.ToString();
                HeroArt[Pick]=LoadObject<UTexture2D>(nullptr,*(TEXT("/Game/Hoops/Results/")+AssetKey+TEXT(".")+AssetKey));
            }
            DrawHeroArt(HeroArt[Pick],D,At(X+15,Y+15),V2(396,320)*S,0,Edge);
            // Fade the art behind the name while keeping the role silhouette.
            for (int K=0;K<20;++K)
            {
                const float T=(K+.5f)/20;
                const float Inset=396*(D.Archetype=="Defense"?.08f*T:.09f*(1-T)*.5f);
                const float Right=D.Archetype=="Defense"?Inset:396*.09f*(.5f+.5f*T);
                Box(X+15+Inset,Y+175+8*K,396-Inset-Right,8,Color(Panel.R,Panel.G,Panel.B,T*T));
            }
            Quad(X+42,Y+32,123,28,6,Tint,Tint);
            Label(D.Archetype.ToString().ToUpper(),X+103,Y+46,21,Tint.GetLuminance()>.33?InkBlue:Paper,106,true);
            Quad(X+39,Y+65,123,26,6,InkBlue,InkBlue);
            Label(DraftBio.Position,X+100,Y+78,20,Paper,106,true);
            if (Compact)
            {
                Quad(X+251,Y+32,137,30,6,InkBlue,InkBlue);
                Label(FString(TEXT("#"))+D.JerseyNumber,
                    X+320,Y+47,22,Paper,125,true);
            }
            Label(HeroUI::DisplayName(*H.Row),X+37,Y+275,71,Paper,346,false,true);
            // Use the strip between the portrait and ratings, clear of both.
            if (!Compact && D.StarBadge)
            {
                const V2 P=At(X+22,Y+335);
                DrawTexture(D.StarBadge,P.X,P.Y,46*S,46*S,0,0,1,1);
                Label(D.StarArchetype.ToString().ToUpper(),X+72,Y+357,21,Paper,158);
            }
            for(int K=0;K<5;++K)
                Jewel(X+(Compact ? W*.5f : 319)+(K-2)*27,Y+355,12,K<H.Rarity?(Legend?Ruby:Edge):Track,true);
            const TCHAR* Stats[]={TEXT("PACE"),TEXT("HANDLE"),TEXT("FINISH"),TEXT("RANGE"),TEXT("STEAL"),TEXT("BLOCK"),TEXT("POWER")};
            const int Values[]={D.Pace,FTeamSelect::CardHandle(D),D.Finish,D.Range,D.Steal,D.Block,D.Power};
            for (int K=0;K<int(UE_ARRAY_COUNT(Values));++K)
            {
                const float Row=Y+386+K*19.5f;
                Label(Stats[K],X+26,Row,17,CaptionColor,80);
                Box(X+111,Row-5,245,10,Track);
                Box(X+112,Row-4,243,8,InkBlue);
                Box(X+112,Row-4,243*Values[K]/100.f,8,Tint);
                Label(FString::FromInt(Values[K]),X+383,Row,20,Values[K]>=80?Amber:Paper,39,true);
            }
            if (DraftBio.PlaystyleOnly)
                Label(DraftBio.Playstyle,X+39,Y+565,27,Paper,354);
            else
            {
                if (!DraftBio.LegacySkill)
                {
                    Box(X+26,Y+525,4,115,Tint);
                    Label(TEXT("SIGNATURE MOVES"),X+39,Y+540,20,CaptionColor,330);
                    MoveRows(X+39,Y+558,360,82,24);
                }
                else
                {
                    Box(X+26,Y+525,4,80,Tint);
                    Label(Glyphs.Prompt(TEXT("SKILL  \u00B7  {RB}")),X+39,Y+536,18,CaptionColor,330);
                    Label(D.SignatureName.ToUpper(),X+39,Y+563,31,Paper,355);
                    Label(D.SignatureCopy.ShortDesc,X+39,Y+591,21,Paper,360);
                    Box(X+26,Y+615,4,30,Tint);
                    Label(TEXT("TRAIT"),X+39,Y+630,18,CaptionColor,66);
                    Label(D.SkillName.ToUpper(),X+116,Y+630,25,Paper,282);
                }
                Box(X+26,Y+655,374,78,Amber);
                Quad(X+28,Y+657,370,74,0,Color(FColor(64,49,23)),Panel);
                Label(UltimateLabel(D),X+39,Y+669,17,Amber,132);
                if (IsAuto(D)) Label(Automatic,X+187,Y+669,15,Amber,204);
                Label(D.UltimateName.ToUpper(),X+39,Y+692,28,Amber,351);
                Label(D.UltimateCopy.ShortDesc,X+39,Y+717,20,Paper,354);
            }
        }
        if (Legend)
        {
            if (!ReducedMotion)
            {
                // Travel at constant speed around the perimeter, with the light confined to the edge.
                const float L=2*(W+Height);
                const float Phase=FMath::Fmod(FrontTime,6.f)/6.f;
                for (int J=0;J<48;++J)
                {
                    float P=FMath::Fmod(Phase*L+L-J*4,L);
                    float U=P<W?P:P<W+Height?W-4:P<2*W+Height?2*W+Height-P:0;
                    float V=P<W?0:P<W+Height?P-W:P<2*W+Height?Height-4:L-P;
                    Box(X+FMath::Min(U,W-4),Y+FMath::Min(V,Height-4),4,4,Color(1,.96,.62,.9*(1-J/48.f)));
                }
                const float Head=FMath::Fmod(FrontTime,7.f)/2.7f*(W+460)-170;
                // Canvas lines discard alpha. Layer translucent tiles, clipped to the
                // interior of the card, so even the peak of the sheen stays below 7%.
                if (Head>-108 && Head<W+Height/3+108)
                    for (float V=8;V<Height-8;V+=8)
                    {
                        const float U=Head-V/3;
                        for (int K=1;K<=7;++K)
                        {
                            const float A=FMath::Max(8.f,U-15*K), B=FMath::Min(W-8,U+15*K);
                            if (B>A) Box(X+A,Y+V,B-A,8,Color(1,.74,.17,.009));
                        }
                    }
            }
            for(float U:{X+10,X+W-10}) for(float V:{Y+10,Y+Height-10})
            {
                Jewel(U,V,13,Ruby,false);
                Box(U-3,V-5,4,3,Paper);
            }
        }
        const float Tab=Legend?246:188, Center=X+W*.5f;
        Quad(Center-Tab*.5f,Y+Height-11,Tab,33,7,Legend?Bronze:Edge,Edge);
        const Color Dark=Legend?Wine:InkBlue;
        for (int K=0;K<H.Rarity;++K)
            Jewel(Center-Tab*.5f+25+K*17,Y+Height+5,8,Dark,true);
        Label(Legend?TEXT("LEGENDARY"):H.Rarity==4?TEXT("EPIC"):TEXT("RARE"),
              Center+H.Rarity*8,Y+Height+5,23,Dark,Tab-H.Rarity*17-32,true);
        if (Compact)
        {
            const Color Accent(RingTheme.TeamPalette(I));
            if (Selection.Count[I]==M.TeamSize)
            {
                const bool Confirmed=Selection.Ready[I];
                Box(X,Y,W,Height,Color(0,0,0,.67f));
                Box(X+5,Y+332,W-10,86,Color(0,0,0,.55f));
                const FString Press=Glyphs.IsPad() ? Glyphs.Prompt(TEXT("PRESS {START}")) : FString(TEXT("PRESS P"));
                Label(Confirmed ? FString(TEXT("READY")) : Press,Center-(Confirmed ? 22 : 0),Y+375,51,Accent,378,true,true);
                if (Confirmed)
                {
                    for (int N=0;N<12;++N) Box(Center+78+N,Y+374+N,7,7,Accent);
                    for (int N=0;N<25;++N) Box(Center+90+N,Y+385-N,7,7,Accent);
                }
            }
            S=ScreenScale;
            Origin=ScreenOrigin;
            // Native 128px at 1080p, tucked into the outer corner above the portrait.
            if (D.StarBadge)
            {
                const V2 P=At(I ? X+W*DualScale-12 : X-116,Y-102);
                DrawTexture(D.StarBadge,P.X,P.Y,128*S,128*S,0,0,1,1);
            }
        }
    }
    if (Compact)
    {
        for (int Team=0;Team<2;++Team)
        {
            const auto Keys=FCourtGlyphs::ForDevice(Selection.Picker(Team));
            const float Mid=Team ? 1657 : 263;
            const Color Accent(RingTheme.TeamPalette(Team));
            const FString Help=Keys.IsPad() ? Keys.Prompt(TEXT("{A} PICK \u00b7 {B} UNDO \u00b7 {X} RANDOM \u00b7 {START} CONFIRM")) :
                FString(TEXT("ENTER PICK \u00b7 ESC UNDO \u00b7 X RANDOM \u00b7 P CONFIRM"));
            Label(Help,Mid,960,21,Selection.Ready[Team] ? CaptionColor : Accent,425,true);
            if (!Selection.Error[Team].IsEmpty()) Label(Selection.Error[Team],Mid,181,20,Color(RingTheme.Alert),415,true);
            else if (Selection.AwayPad<0) Label(Team ? TEXT("DOWN   TAKE OVER AWAY") : TEXT("UP   HOME  /  UP AGAIN FOR CPU"),
                Mid,181,18,CaptionColor,415,true);
        }
        if (!DraftError.IsEmpty()) Label(DraftError,960,892,22,Color(RingTheme.Alert),1500,true);
    }
    else
    {
        const auto& Footer=Cards.Footer;
        const FString Error=DraftIssue();
        const Color Invalid(RingTheme.Alert);
        Label(Error.IsEmpty()?FString(Footer.Requirement):Error,960,Footer.IssueY,Footer.IssueSize,
            Error.IsEmpty()?CaptionColor:Invalid,Footer.IssueWidth,true);
        Label(Cards.Help(Glyphs,ShuffleMask()!=0,IsExhibition()),960,Footer.HelpY,Footer.HelpSize,Paper,Footer.HelpWidth,true);

    }
    if (Compact) Origin.Y+=77*S;
    // Only the display position is compacted. J still addresses the loaded roster.
    int PortraitSlot=0;
    const int CardCount=Compact ? int(UE_ARRAY_COUNT(Heroes)) : 16;
    for (int J=0;J<CardCount;++J)
    {
        if (Compact && !FTeamSelect::Visible(Heroes[J].Row)) continue;
        int Slot=INDEX_NONE;
        for (int K=0;K<M.PlayerCount();++K) if (!Compact && Picks[K]==J) Slot=K;
        const float X=62+112*PortraitSlot+(PortraitSlot>=8?16:0);
        ++PortraitSlot;
        const auto& H=Heroes[J];
        Box(X,909,103,83,Slot==Active?Amber:Slot<0?Track:Color(RingTheme.TeamPalette(M.TeamOf(Slot))));
        Box(X+3,912,97,77,Panel);
        if (FacePool[J]) DrawTexture(FacePool[J],At(X+4,913).X,At(X+4,913).Y,95*S,53*S,0,.105f,1,.69f);
        if (Compact)
            for (int Team=0;Team<2;++Team)
            {
                const Color Accent(RingTheme.TeamPalette(Team));
                if (Selection.Focus[Team]==J)
                {
                    const bool Shared=Selection.Focus[1-Team]==J;
                    if (!Shared || !Team) Box(X,909,103,5,Accent);
                    if (!Shared || Team) Box(X,987,103,5,Accent);
                    if (!Shared || !Team) Box(X,909,5,83,Accent);
                    if (!Shared || Team) Box(X+98,909,5,83,Accent);
                }
                if (Selection.Contains(Picks,Team,J))
                {
                    const float U=X+6+Team*69;
                    Box(U,915,22,20,InkBlue);
                    for (int N=0;N<6;++N) Box(U+2+N,922+N,4,4,Accent);
                    for (int N=0;N<10;++N) Box(U+8+N,927-N,4,4,Accent);
                }
            }
        if (H.Row->StarBadge)
        {
            const V2 P=At(X+6,966);
            DrawTexture(H.Row->StarBadge,P.X,P.Y,21*S,21*S,0,0,1,1);
        }
        Label(HeroUI::DisplayName(*H.Row),X+62,977,18,Slot==Active?Amber:Paper,68,true);
    }
}
