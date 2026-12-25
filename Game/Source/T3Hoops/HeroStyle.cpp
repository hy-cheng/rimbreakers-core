#include "HeroStyle.h"
#include "HiddenRatings.h"

const FHiddenRatings& FHiddenRatings::Get(FName Id)
{
    static const TMap<FName,FHiddenRatings> Ratings={
#include "HiddenRatings.inl"
    };
    static const FHiddenRatings Neutral{};
    const auto* Profile=Ratings.Find(Id);
    return Profile ? *Profile : Neutral;
}

const FHeroStyle& FHeroStyle::Get(FName Id)
{
    //                                       Movement          Ball decisions          Shot choices      Off-ball
    // ID                      Spot   Defense burst stop turn   drive move pass lob    rim  mid  arc    reach cut relocate
    static const FHeroStyle Profiles[]={
        {"val_kovacs",         Rim,   Balanced,1.40f,.92f,1.08f, 1.86f,.74f,.73f,.85f, 2.50f,.60f,.18f, .90f,2.5f,.72f},
        {"ishani_menon",       Top,   Balanced,1.03f,1.17f,1.16f,.82f,1.05f,2.65f,1.75f,.80f,.65f,1.25f, .75f,.55f,1.2f},
        {"mina_takahashi",     Wing,  Press,   1.38f,1.07f,1.29f,1.08f,1.40f,1.35f,1.f, .92f,.76f,.42f,2.30f,1.5f,1.4f},
        {"camille_laurent",    Corner,Balanced,.78f,1.34f,.87f,  .48f,.47f,1.13f,.65f,  .64f,1.16f,2.75f, .54f,.35f,.74f},
        {"sina_taufa",         Block, Hedge,   .93f,.70f,.71f,   1.72f,.48f,.67f,.60f, 2.70f,.64f,.12f, .76f,1.5f,.5f},
        {"amara_okafor",       Block, Drop,    .66f,.78f,.68f,   .83f,.30f,1.7f,.75f,  2.22f,.45f,.12f, .42f,.78f,.45f},
        {"dani_reyes",         Wing,  Deny,    1.23f,1.27f,1.15f,.84f,1.23f,.95f,.82f, .69f,1.55f,2.24f,1.04f,.64f,2.5f},
        {"tala_dizon",         Elbow, Balanced,1.08f,1.45f,1.35f,1.04f,2.10f,.73f,.78f,1.20f,2.65f,.77f, .78f,1.1f,1.25f, Midrange},
        {"freya_lindqvist",    Rim,   Drop,    .75f,.70f,.76f,   .68f,.38f,1.92f,1.2f, 2.08f,.40f,.10f, .40f,1.25f,.50f},
        {"ji_yeon_park",       Top,   Switch,  1.32f,1.36f,1.48f,1.42f,2.85f,1.45f,1.3f,1.12f,1.05f,.64f,1.16f,1.05f,1.3f},
        {"luana_ferraz",       Rim,   Balanced,1.50f,.83f,1.04f, 1.92f,1.25f,.72f,.72f,2.12f,1.20f,.62f, .91f,2.05f,1.05f},
        {"soraia_vance",       Corner,Deny,    1.16f,1.20f,1.22f,.66f,.62f,1.88f,1.18f,.67f,.88f,1.67f, .62f,.52f,1.46f, Quick},
        {"kira",               Top,   Switch,  1.12f,1.08f,1.18f,1.28f,1.70f,.80f,.67f,1.15f,1.84f,2.01f, .68f,1.55f,1.28f},
        {"nour_el_sayed",      Wing,  Switch,  1.21f,1.08f,1.24f,1.62f,1.43f,1.90f,2.65f,1.30f,.86f,.55f,1.12f,1.33f,1.08f},
        {"defne_aksoy",        Elbow, Switch,  1.09f,1.28f,1.29f,.76f,.60f,1.42f,1.15f,1.20f,2.05f,.64f, .96f,.84f,1.44f, Midrange},
        {"roxy",               Wing,  Press,   1.19f,1.26f,1.38f,1.55f,2.43f,.57f,.55f,1.74f,1.87f,.88f,1.45f,1.42f,1.42f},
        {"nadege_pierre_louis",Rim,   Deny,    1.52f,.76f,.89f,  1.58f,.38f,1.02f,.90f,2.36f,.46f,.12f,1.19f,2.85f,.80f},
        {"saran_batbayar",     Block, Hedge,   .94f,.91f,.87f,   1.14f,.45f,1.58f,.72f,1.53f,.71f,.32f,1.72f,1.17f,.62f},
        {"kai",                Wing,  Balanced,1.19f,1.22f,1.26f,1.12f,1.90f,2.15f,2.95f,1.14f,1.36f,.85f, .73f,1.18f,1.50f},
        {"malik",              Block, Drop,    .63f,.69f,.57f,  .74f,.25f,1.30f,.45f,2.5f,.35f,.10f,.33f,.63f,.44f},
        {"dante",              Elbow, Balanced,.91f,1.38f,1.02f,.66f,.96f,.82f,.72f, .78f,2.72f,1.59f,.64f,.58f,1.15f, Midrange},
        {"rio",                Rim,   Switch,  1.47f,1.04f,1.20f,1.69f,1.11f,.88f,1.05f,2.56f,.74f,.30f,.85f,3.f,1.54f},
        {"bo",                 Elbow, Hedge,   .89f,1.18f,.90f, 1.07f,.55f,1.84f,1.10f,1.28f,.64f,.20f,2.12f,.88f,.9f},
        {"kenzo",              Top,   Deny,    1.34f,1.06f,1.19f,.93f,1.31f,2.54f,1.56f,.69f,.91f,.68f,1.38f,.93f,1.28f},
        {"ari",                Elbow, Switch,  1.10f,1.32f,1.41f,1.31f,1.80f,.81f,.67f,1.50f,2.22f,.97f,.69f,1.85f,1.32f, Midrange},
        {"teo",                Rim,   Drop,    .58f,.67f,.63f,  .95f,.32f,1.01f,.47f,2.85f,.58f,.10f,.37f,1.46f,.40f},
        {"zane",               Block, Press,   1.36f,.98f,.93f,1.90f,.72f,.55f,.46f, 2.95f,.43f,.17f,1.21f,2.1f,.75f}
    };
    static const FHeroStyle Neutral{};
    for (const auto& Style:Profiles) if (Style.Id==Id) return Style;
    return Neutral;
}
