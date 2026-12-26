#include "Match/BSHudWords.h"

#include "Core/BSLangue.h"
#include "Match/BSMatchPlay.h"
#include "UI/Menus/BSMenuTexts.h"

FString BSHudWords::Wave(const FBSWaveLine& Line, bool bBoss, const FString& Special)
{
	const bool bSoon = Line.Seconds >= 0;
	switch (Line.Kind)
	{
	case EBSWaveLineKind::Prepare: return bSoon ? BS_LIVE("Prépare-toi : %d", Line.Seconds) : BS_TR("Prépare-toi");
	case EBSWaveLineKind::Wave: return BSMatchPlay::WaveText(Line.Wave, Line.Total, Special);
	case EBSWaveLineKind::BreakNext:
	case EBSWaveLineKind::BreakFinal:
		if (bBoss) { return bSoon ? BS_LIVE("Boss dans %d s", Line.Seconds) : BS_TR("Boss"); }
		return bSoon ? BS_LIVE("Vague suivante dans %d s", Line.Seconds) : BS_TR("Vague suivante");
	default: return FString();
	}
}

FString BSHudWords::Foes(int32 Alive, const FString& Remain)
{
	FString Said = BSLangue::IsOne(Alive) ? BS_LIVE("%d ennemi", Alive) : BS_LIVE("%d ennemis", Alive);
	if (!Remain.IsEmpty()) { Said += FString(TEXT("  ·  ")) + Remain; }
	return Said;
}

FString BSHudWords::Escort(bool bNear, int32 Percent)
{
	return bNear ? BS_LIVE("Escorte : %d %%", Percent) : BS_TR("Convoi arrêté : reste près de lui pour l'escorter");
}

FString BSHudWords::Patter(const FString& Pitch)
{
	return Pitch.IsEmpty() ? BS_TR("« Plus rien à vendre. »") : BS_SAY("« %s »", BSLangue::ShowKept(Pitch));
}

FString BSHudWords::Curse(const FString& Words) { return BS_SAY("Maudit : %s", BSLangue::ShowKept(Words)); }

FString BSHudWords::Price(bool bSold, int32 Gold, int32 Short)
{
	if (bSold) { return BS_TR("Vendu"); }
	FString Said = BS_SAY("%s or", BSMenuFormat::GroupDigits(Gold));
	if (Short > 0) { Said += FString(TEXT("  ·  ")) + BS_SAY("il manque %s", BSMenuFormat::GroupDigits(Short)); }
	return Said;
}

FString BSHudWords::GuestRefusal(const FString& Code)
{
	if (Code == TEXT("maxed")) { return BS_TR("Tu en as déjà le maximum : choisis une autre carte"); }
	if (Code == TEXT("no_rerolls")) { return BS_TR("Plus de relance"); }
	if (Code == TEXT("stale")) { return BS_TR("Les cartes viennent de changer : choisis de nouveau"); }
	if (Code == TEXT("stale_stall")) { return BS_TR("L'étal vient de changer"); }
	if (Code == TEXT("match_over") || Code == TEXT("no_hero") || Code == TEXT("unknown_offer")) { return FString(); }
	if (Code == TEXT("host_only")) { return BS_TR("Réservé à l'hôte pour l'instant"); }
	return BSMatchPlay::RefusalText(Code); // marchand, autel et portail : les mots de la partie seule
}

FString BSHudWords::Plate(const FString& Name, bool bDown, int32 FarM) { return bDown ? BS_SAY("%s, à relever · %d m", Name, FarM) : Name; }

TArray<BSHudWords::FKeySaid> BSHudWords::Choice(EChoice At)
{
	switch (At)
	{
	case EChoice::ConfirmQuit: return {{BS_TR("encore une fois pour quitter le jeu"), true, false}};
	case EChoice::ConfirmNew: return {{BS_TR("encore une fois pour abandonner cette partie"), false, true}};
	case EChoice::Start: return {{BS_TR("jouer"), false, false}, {BS_TR("quitter"), true, false}};
	case EChoice::Pause: return {{BS_TR("reprendre"), false, false}, {BS_TR("nouvelle partie"), false, true}, {BS_TR("quitter"), true, false}};
	default: return {{BS_TR("rejouer"), false, false}, {BS_TR("quitter"), true, false}};
	}
}

FString BSHudWords::Beaten(const FString& Boss) { return BS_SAY("%s : vaincu", Boss); }
FString BSHudWords::Phase(const FString& Boss, int32 Number) { return BS_SAY("%s : phase %d", Boss, Number); }
FString BSHudWords::FieldFull(int32 Max) { return BS_SAY("%d ennemis au plus. Tue-en un, ou vide le terrain.", Max); }
