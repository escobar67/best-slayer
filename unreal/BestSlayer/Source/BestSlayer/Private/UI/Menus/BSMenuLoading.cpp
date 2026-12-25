#include "UI/Menus/BSMenuLoading.h"
#include "Core/BSLangue.h"

#include "Hero/Common/BSFlatJson.h"
#include "Enemies/BSBestiaryLines.h"
#include "UI/Menus/BSMenuDraw.h"

namespace BSMenuLoadingDetail
{
	constexpr float CardFadeS = 0.3f;
	constexpr float TipFadeS = 0.35f;
	/** Images dessinées sous le voile plein avant d'ouvrir la carte : l'écran montre bien le noir quand le jeu se bloque. */
	constexpr int32 CoverFrames = 2;
	/** La carte n'a pas pu s'ouvrir : on rend la main au bout de ce temps de jeu. */
	constexpr float LostS = 6.f;
	/** Une astuce de cette longueur se lit d'un coup d'œil. */
	constexpr int32 QuickTipChars = 80;
	/** Un aller de la lumière sur la ligne de chargement (s). */
	constexpr double SweepS = 1.7;

	float Smooth(float T)
	{
		const float K = FMath::Clamp(T, 0.f, 1.f);
		return K * K * (3.f - 2.f * K);
	}
}

void FBSMenuLoadTuning::Load(const FBSFlatJson& Hud)
{
	const auto Read = [&Hud](const TCHAR* Key, float Default) { return Hud.NumberOr(FString(TEXT("loading_screen.")) + Key, Default); };
	MinShowS = Read(TEXT("min_show_s"), MinShowS);
	FadeInS = Read(TEXT("fade_in_s"), FadeInS);
	FadeOutS = Read(TEXT("fade_out_s"), FadeOutS);
	SettleFrames = FMath::RoundToInt(Read(TEXT("settle_frames"), static_cast<float>(SettleFrames)));
	TipSeconds = FMath::Max(Read(TEXT("tip_seconds"), TipSeconds), 1.f);
	TipCount = FMath::RoundToInt(Read(TEXT("tip_count"), static_cast<float>(TipCount)));
	MaxShowS = Read(TEXT("max_show_s"), MaxShowS);
	RevealAfterS = Read(TEXT("reveal_after_s"), RevealAfterS);
}

void FBSMenuPassage::Start(const FBSMenuLoadCard& InCard, double Now)
{
	if (IsLeaving())
	{
		return;
	}
	// Voile encore visible (arrivée à peine découverte) : le fondu repart de là, sans éclair
	const float Seen = Veil(Now);
	float Resume = 0.f;
	while (Resume < 1.f && BSMenuLoadingDetail::Smooth(Resume) < Seen) { Resume += 0.02f; }
	Card = InCard;
	Stage = EStage::Cover;
	StartAt = Now - static_cast<double>(Resume * Tuning.FadeInS);
	LastTick = Now;
	const double Covered = Now + static_cast<double>(Tuning.FadeInS);
	CardAt = Card.bShowNow ? Covered : Covered + static_cast<double>(Tuning.RevealAfterS);
	Frames = 0;
	StageT = 0.f;
}

bool FBSMenuPassage::Tick(double Now)
{
	const float Dt = FMath::Clamp(static_cast<float>(Now - LastTick), 0.f, 0.05f);
	LastTick = Now;
	StageT += Dt;
	switch (Stage)
	{
	case EStage::Idle:
		return false;
	case EStage::Cover:
		if (Veil(Now) < 1.f || ++Frames < BSMenuLoadingDetail::CoverFrames)
		{
			return false;
		}
		Stage = EStage::Load;
		StageT = 0.f;
		return true;
	case EStage::Load:
		if (StageT > BSMenuLoadingDetail::LostS) { Arrive(Now); }
		return false;
	case EStage::Settle:
	{
		// Les images laissées au nouveau monde se comptent quand tout est là : ce sont elles qui préparent les matières
		Frames = bHeld ? 0 : Frames + 1;
		// Arrivé avant que l'écran de chargement n'apparaisse : il ne sert plus, le passage reste un fondu
		if (!bHeld && Now < CardAt) { CardAt = -1.0; }
		const bool bRead = CardAt < 0.0 || Now >= CardAt + static_cast<double>(Tuning.MinShowS);
		if ((Frames >= Tuning.SettleFrames && bRead) || Now - StartAt > static_cast<double>(Tuning.MaxShowS))
		{
			Stage = EStage::Reveal;
			StageT = 0.f;
		}
		return false;
	}
	case EStage::Reveal:
		if (StageT >= Tuning.FadeOutS) { Stage = EStage::Idle; }
		return false;
	}
	return false;
}

void FBSMenuPassage::Arrive(double Now)
{
	if (Stage != EStage::Load)
	{
		return;
	}
	Stage = EStage::Settle;
	Frames = 0;
	StageT = 0.f;
	if (!bHeld && Now < CardAt) { CardAt = -1.0; }
}

float FBSMenuPassage::Veil(double Now) const
{
	switch (Stage)
	{
	case EStage::Idle: return 0.f;
	case EStage::Cover: return BSMenuLoadingDetail::Smooth(static_cast<float>(Now - StartAt) / FMath::Max(Tuning.FadeInS, 0.01f));
	case EStage::Reveal: return 1.f - BSMenuLoadingDetail::Smooth(StageT / FMath::Max(Tuning.FadeOutS, 0.01f));
	default: return 1.f;
	}
}

float FBSMenuPassage::CardAlpha(double Now) const
{
	return CardAt < 0.0 || Stage == EStage::Idle ? 0.f : BSMenuLoadingDetail::Smooth(static_cast<float>(Now - CardAt) / BSMenuLoadingDetail::CardFadeS);
}

int32 FBSMenuPassage::Tip(double Now, float& OutAlpha) const
{
	OutAlpha = 0.f;
	if (Tuning.TipCount <= 0 || CardAt < 0.0)
	{
		return 0;
	}
	const double Age = FMath::Max(Now - CardAt, 0.0) / static_cast<double>(Tuning.TipSeconds);
	const int32 Turn = static_cast<int32>(Age);
	const float In = static_cast<float>(Age - static_cast<double>(Turn)) * Tuning.TipSeconds;
	const float Fade = BSMenuLoadingDetail::TipFadeS;
	OutAlpha = FMath::Min(Turn == 0 ? 1.f : In / Fade, (Tuning.TipSeconds - In) / Fade);
	OutAlpha = FMath::Clamp(OutAlpha, 0.f, 1.f);
	if (Turn == 0 && BSBestiaryLines::Lesson(Card.LastFoe) != nullptr) { return BSMenuLoading::FoeLesson; }
	return (FMath::Max(Card.FirstTip, 1) - 1 + Turn) % Tuning.TipCount + 1;
}

void FBSMenuPassage::Paint(IBSMenuCanvas& C, const FBSMenuTexts& Texts, double Now) const
{
	using namespace BSMenuTint;
	const float W = C.Width();
	const float H = IBSMenuCanvas::Height;
	const float Cover = Veil(Now);
	if (Cover <= 0.f)
	{
		return;
	}
	const FBSMenuLayer Whole(C, Cover);
	C.Box({0.f, 0.f, W, H}, InkGround);
	const float Shown = CardAlpha(Now);
	if (Shown <= 0.f)
	{
		return;
	}
	const FBSMenuLayer Content(C, Shown);
	const float Age = static_cast<float>(FMath::Max(Now - CardAt, 0.0));
	// L'image de la destination avance très lentement : même long, le chargement respire
	const float Push = Card.bReduceMotion ? 0.f : 60.f * (1.f - 1.f / (1.f + Age * 0.05f));
	C.ImageCover(Card.Art, {-Push, -Push * 0.56f, W + 2.f * Push, H + 1.12f * Push}, {0.5f, 0.45f}, FBSMenuColor{0.72f, 0.72f, 0.74f, 1.f});
	C.Gradient({0.f, 0.f, W, 260.f}, false, {{0.f, InkGround.WithA(0.55f)}, {1.f, InkGround.WithA(0.f)}});
	C.Gradient({0.f, 430.f, W, 650.f}, false, {{0.f, InkGround.WithA(0.f)}, {0.55f, InkGround.WithA(0.82f)}, {1.f, InkGround.WithA(0.96f)}});

	const float X = 96.f;
	const float Right = W - 96.f;
	const float ColW = FMath::Min(Right - X, 1120.f);
	C.TextFit(X, 772.f, Right - X, Card.Title, BSMenuDraw::Title(92.f), 52.f);
	C.TextFit(X, 818.f, Right - X, Card.Sub, BSMenuDraw::Body(23.f, Soft));

	// Carte en cours d'ouverture : le moteur ne dit pas où il en est, une lumière parcourt la ligne, aucun faux pourcentage.
	// Ensuite l'avancement est compté (UBSRunPreload) : la ligne se remplit pour de vrai
	const float LineY = 858.f;
	C.Box({X, LineY, Right - X, 2.f}, Steel.WithA(0.2f));
	const bool bReady = Stage == EStage::Reveal;
	if (bReady)
	{
		C.Box({X, LineY, Right - X, 2.f}, SteelLight);
	}
	else
	{
		if (Stage == EStage::Settle && LoadShare >= 0.f) { C.Box({X, LineY, (Right - X) * FMath::Clamp(LoadShare, 0.f, 1.f), 2.f}, SteelLight.WithA(0.75f)); }
		const double Turns = static_cast<double>(Age) / BSMenuLoadingDetail::SweepS;
		const float U = BSMenuLoadingDetail::Smooth(static_cast<float>(Turns - static_cast<double>(static_cast<int64>(Turns))));
		const float Len = (Right - X) * 0.28f;
		const float From = X - Len + (Right - X + Len) * U;
		const float A = FMath::Max(From, X);
		const float B = FMath::Min(From + Len, Right);
		if (B > A)
		{
			C.Gradient({A, LineY - 0.5f, B - A, 3.f}, true, {{0.f, SteelLight.WithA(0.f)}, {0.7f, SteelLight.WithA(0.95f)}, {1.f, SteelLight.WithA(0.f)}});
		}
	}
	const TCHAR* Step = bReady ? TEXT("loading.stage.ready") : (Stage == EStage::Settle ? TEXT("loading.stage.build") : TEXT("loading.title"));
	const FString StepText = Texts.Get(Step);
	C.Text(Right, 892.f, StepText, BSMenuDraw::Body(20.f, Steel).Aligned(EBSMenuAlign::Right));

	float TipAlpha = 0.f;
	const int32 TipNo = Tip(Now, TipAlpha);
	if (TipNo > 0)
	{
		const FBSMenuLayer TipLayer(C, TipAlpha);
		const float TipW = FMath::Min(ColW, Right - X - 260.f);
		const BSBestiaryLines::FLesson* Foe = TipNo == BSMenuLoading::FoeLesson ? BSBestiaryLines::Lesson(Card.LastFoe) : nullptr;
		const FString Told = Foe ? BSLangue::Tr(FString(Foe->Rule)) : BSMenuLoading::TipLine(Texts, TEXT("tip"), TipNo);
		const FString Quip = Foe ? BS_SAY("%s a fini ta dernière partie.", BSLangue::Tr(FString(Foe->Name))) : BSMenuLoading::TipLine(Texts, TEXT("quip"), TipNo);
		const float Next = C.Paragraph(X, 904.f, TipW, Told, BSMenuDraw::Body(23.f, Ink), 31.f, 4);
		if (Next < 1040.f) { C.TextFit(X, Next + 6.f, TipW, Quip, BSMenuDraw::Body(20.f, Dim)); }
	}
}

FBSMenuLoadCard BSMenuLoading::ForLaunch(const FBSMenuCatalog& Catalog, const FBSMenuLaunch& Launch, const FString& HeroId)
{
	FBSMenuLoadCard Out;
	const bool bVersus = !Launch.Mode.IsEmpty() && Launch.Mode == Catalog.Versus.Id;
	const FBSMenuChoice* Map = bVersus ? &Catalog.VersusMap : Catalog.Map(Launch.Map.IsEmpty() ? Catalog.DefaultMap : Launch.Map);
	Out.Art = Map && !Map->Art.IsEmpty() ? Map->Art : FString(TEXT("astral/bg_accueil.jpg"));
	Out.Title = Map ? Map->Label : FString(TEXT("Best Slayer"));
	const auto Add = [&Out](const FString& Part)
	{
		if (!Part.IsEmpty()) { Out.Sub = Out.Sub.IsEmpty() ? Part : Out.Sub + TEXT("  ·  ") + Part; }
	};
	const auto LabelOf = [](const TArray<FBSMenuChoice>& Choices, const FString& Id)
	{
		for (const FBSMenuChoice& Choice : Choices)
		{
			if (Choice.Id == Id) { return Choice.Label; }
		}
		return FString();
	};
	Out.bRun = !bVersus;
	const FBSMenuHero* Hero = Catalog.Hero(HeroId);
	Add(Hero ? Hero->Name : FString());
	Add(bVersus ? Catalog.Versus.Label : LabelOf(Catalog.Modes, Launch.Mode));
	if (!bVersus) { Add(LabelOf(Catalog.Difficulties, Launch.Difficulty)); }
	return Out;
}

FString BSMenuLoading::TipLine(const FBSMenuTexts& Texts, const TCHAR* Kind, int32 No)
{
	if (No == ReboundTip)
	{
		return FString(Kind) == TEXT("tip") ? BS_TR("Frappe au rebond : un seul clic juste après l'impact chauffe ton arme.")
			: BS_TR("Marteler, c'est pour les forgerons pressés.");
	}
	if (No == LockTip)
	{
		return FString(Kind) == TEXT("tip") ? BS_TR("Fixe une cible : la caméra la garde en vue. Sa touche est dans Commandes.")
			: BS_TR("Quitter un boss des yeux, c'est lui faire un cadeau.");
	}
	static const TCHAR* const FoeTips[][2] = {
		{BS_N("L'Arpenteur coupe le tracé de ton esquive : sors de la ligne aussitôt."), BS_N("Il mesure, puis il découpe. Un métier.")},
		{BS_N("Bourdon : tais-toi un instant, ton coup suivant cogne plus fort."), BS_N("Une cloche, ça se respecte. Ou ça se vend au poids.")},
		{BS_N("Tue le Glaneur d'abord, par le dos : ce qui meurt près de lui l'arme."), BS_N("Rien ne se perd. Surtout pas toi.")}};
	if (No >= FoeTip && No <= LastTip)
	{
		return BSLangue::Tr(FString(FoeTips[No - FoeTip][FString(Kind) == TEXT("tip") ? 0 : 1]));
	}
	return Texts.Get(FString(TEXT("loading.")) + Kind + TEXT(".") + FString::FromInt(No));
}

int32 BSMenuLoading::QuickTip(const FBSMenuTexts& Texts, int32 TipCount, int32 Roll)
{
	const int32 Count = FMath::Max(TipCount, 1);
	int32 Best = 1;
	int32 BestLen = 100000;
	for (int32 Turn = 0; Turn < Count; ++Turn)
	{
		const int32 No = (Roll + Turn) % Count + 1;
		const int32 Len = TipLine(Texts, TEXT("tip"), No).Len();
		if (Len <= BSMenuLoadingDetail::QuickTipChars) { return No; }
		if (Len < BestLen)
		{
			Best = No;
			BestLen = Len;
		}
	}
	return Best;
}

FBSMenuLoadCard BSMenuLoading::ForPlace(const FString& Title)
{
	FBSMenuLoadCard Out;
	Out.Art = TEXT("astral/bg_accueil.jpg");
	Out.Title = Title;
	return Out;
}
