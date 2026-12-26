#include "UI/Hud/BSRunHudAnnounce.h"
#include "UI/BSComfort.h"

#include "UI/Menus/BSMenuDraw.h"

void FBSRunHudNewsQueue::Say(const FBSRunHudNews& News)
{
	if (News.Title.IsEmpty()) { return; }
	// La même phrase deux fois de suite n'apprend rien
	if (bShowing && Leaving < 0.f && Now.News.Title == News.Title && Now.News.Sub == News.Sub) { return; }
	for (const FOne& One : Line)
	{
		if (One.News.Title == News.Title && One.News.Sub == News.Sub) { return; }
	}
	FOne New;
	New.News = News;
	int32 At = 0;
	while (At < Line.Num() && static_cast<int32>(Line[At].News.Kind) >= static_cast<int32>(News.Kind)) { ++At; }
	Line.Insert(New, At);
	// Plus important : l'autre s'efface tout de suite
	if (bShowing && Leaving < 0.f && static_cast<int32>(News.Kind) > static_cast<int32>(Now.News.Kind)) { PutOff(); }
}

void FBSRunHudNewsQueue::PutOff()
{
	Leaving = 0.f;
	if (Now.SeenS >= Tuning.ReadS) { return; }
	int32 Place = 0;
	while (Place < Line.Num() && static_cast<int32>(Line[Place].News.Kind) > static_cast<int32>(Now.News.Kind)) { ++Place; }
	Line.Insert(Now, Place);
}

void FBSRunHudNewsQueue::Clear()
{
	Line.Reset();
	bShowing = false;
	Leaving = -1.f;
}

void FBSRunHudNewsQueue::Next(bool bShut)
{
	bShowing = Line.Num() > 0 && (!bShut || Line[0].News.Kind >= EBSAnnounce::Phase);
	Leaving = -1.f;
	Age = 0.f;
	if (!bShowing) { return; }
	Now = Line[0];
	Line.RemoveAt(0);
}

void FBSRunHudNewsQueue::Update(bool bHold, float Dt, bool bAsleep, bool bGrave, bool bBoss)
{
	RestedS = bGrave ? 0.f : FMath::Min(RestedS + Dt, 1.0e6f);
	const bool bShut = bGrave || (bBoss && RestedS < Tuning.RestS);
	for (int32 I = Line.Num() - 1; I >= 0; --I)
	{
		// Des annonces du même rang passent à la suite : attendre sa sœur ne la périme pas
		if (!bAsleep && !bShut && !(bShowing && !bHold && Line[I].News.Kind == Now.News.Kind)) { Line[I].WaitedS += Dt; }
		if (Line[I].WaitedS > Tuning.StaleS) { Line.RemoveAt(I); }
	}
	if (bShowing)
	{
		Age += Dt;
		if (Leaving < 0.f) { Now.SeenS += Dt; }
		if (Leaving >= 0.f) { Leaving += Dt; }
		else if (bGrave && !bHold && Now.News.Kind < EBSAnnounce::Phase) { PutOff(); }
		else if (bAsleep) { PutOff(); }
		else if (bHold || Now.SeenS >= Now.News.LifeS - Tuning.OutS || (Line.Num() > 0 && Now.SeenS >= Tuning.BusyS)) { Leaving = 0.f; }
		if (Leaving >= Tuning.OutS) { bShowing = false; }
	}
	if (!bShowing && !bHold) { Next(bShut); }
}

float FBSRunHudNewsQueue::Alpha() const
{
	if (!bShowing) { return 0.f; }
	return In() * (Leaving >= 0.f ? FMath::Clamp(1.f - Leaving / FMath::Max(Tuning.OutS, 0.01f), 0.f, 1.f) : 1.f);
}

float BSRunHudAnnounce::Paint(IBSMenuCanvas& C, const FBSRunHudNewsQueue& Queue, float Top, bool bSlim, float Alpha, bool bReduceMotion, FBSMenuRect* OutRoom)
{
	if (OutRoom) { *OutRoom = FBSMenuRect{}; }
	const float A = Queue.Alpha() * Alpha;
	if (!Queue.IsShowing() || A <= 0.005f) { return Top; }
	const FBSRunHudNews& N = Queue.Current();
	const FBSMenuLayer Fade(C, A);
	constexpr FBSMenuColor Night{0.03f, 0.045f, 0.07f, 1.f};
	const float Cx = C.Width() * 0.5f;
	const float Grow = bReduceMotion ? 1.f : 1.f + 0.06f * (1.f - Queue.In());
	FBSMenuTextStyle Big;
	Big.Font = EBSMenuFont::Title;
	Big.Px = bSlim ? 32.f : 62.f;
	Big.Color = N.Color;
	Big.Shadow = 3.f;
	FBSMenuTextStyle Small = BSMenuDraw::Strong(bSlim ? 21.f : 23.f, BSMenuTint::Ink);
	Small.Shadow = 2.f;
	const float TitleW = C.TextWidth(N.Title, Big);
	const float SubW = N.Sub.IsEmpty() ? 0.f : C.TextWidth(N.Sub, Small);
	float High = 0.f;
	float Wide = 0.f;
	if (bSlim)
	{
		// En plein combat : une seule ligne, tout près de la ligne de vague
		constexpr float Space = 18.f;
		// La plaque suit la taille de texte choisie : les capitales n'en sortent jamais
		const float More = BSComfort::Grown(Big.Px) - Big.Px;
		const float Foot = 13.f + More * 0.35f; // le jambage d'un 7 ou d'un g reste au-dessus du filet
		High = 46.f + More * 1.35f;
		const float Both = TitleW + (SubW > 0.f ? Space + SubW : 0.f);
		Wide = Both + 150.f;
		C.Gradient({Cx - Wide * 0.5f, Top, Wide, High}, true, {{0.f, Night.WithA(0.f)}, {0.2f, Night.WithA(0.82f)}, {0.8f, Night.WithA(0.82f)}, {1.f, Night.WithA(0.f)}});
		const float X = Cx - Both * 0.5f;
		C.Text(X, Top + High - Foot, N.Title, Big);
		if (SubW > 0.f) { C.Text(X + TitleW + Space, Top + High - Foot, N.Sub, Small); }
	}
	else
	{
		High = SubW > 0.f ? 112.f : 82.f;
		Wide = FMath::Max(TitleW, SubW) + 320.f;
		C.Gradient({Cx - Wide * 0.5f, Top, Wide, High}, true, {{0.f, Night.WithA(0.f)}, {0.25f, Night.WithA(0.82f)}, {0.75f, Night.WithA(0.82f)}, {1.f, Night.WithA(0.f)}});
		C.Text(Cx, Top + 60.f, N.Title, Big.Aligned(EBSMenuAlign::Center), Grow);
		if (SubW > 0.f) { C.Text(Cx, Top + 95.f, N.Sub, Small.Aligned(EBSMenuAlign::Center)); }
	}
	// Le filet se rétracte vers le centre : ce qu'il reste de temps à la lire
	const float Rule = (Wide - 120.f) * Queue.Left();
	C.Gradient({Cx - Rule * 0.5f, Top + High - 1.f, Rule, 2.f}, true, {{0.f, N.Color.WithA(0.f)}, {0.2f, N.Color.WithA(0.85f)}, {0.8f, N.Color.WithA(0.85f)}, {1.f, N.Color.WithA(0.f)}});
	if (OutRoom) { *OutRoom = FBSMenuRect{Cx - Wide * 0.5f, Top, Wide, High}; }
	return Top + High;
}
