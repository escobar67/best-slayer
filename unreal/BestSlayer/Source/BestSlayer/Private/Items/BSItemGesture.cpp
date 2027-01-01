#include "Items/BSItemGesture.h"

#include "Hero/Common/BSFlatJson.h"
#include "Items/BSItemEffects.h"
#include "BSItemsJson.h"

namespace BSItemGestureDetail
{
	const FVector ChestLift(0.0, 0.0, 0.9);
	/** Retard à partir duquel le geste s'annonce là où il va frapper. */
	constexpr int32 WarnTicks = 15;
	/** Frappes en attente au plus : la plus vieille cède, la foule reste lisible. */
	constexpr int32 MaxPending = 12;
	/** Point derrière la cible d'où part le recul qui l'attire (m), sous la distance où un mur compte. */
	constexpr double PullBehind = 0.3;

	/** Rang du mot dans la liste, dans l'ordre de l'énumération ; −1 s'il est inconnu. */
	template <int32 Num>
	int32 WordAt(const FString& Text, const TCHAR* const (&Words)[Num])
	{
		for (int32 i = 0; i < Num; ++i)
		{
			if (Text == Words[i]) { return i; }
		}
		return -1;
	}

	const TCHAR* const OnWords[] = {TEXT("attack"), TEXT("kit"), TEXT("finisher"), TEXT("skill"), TEXT("dash_start"), TEXT("dash_end"), TEXT("kill"), TEXT("hurt")};
	const TCHAR* const ShapeWords[] = {TEXT("none"), TEXT("burst"), TEXT("line"), TEXT("fan"), TEXT("cross"), TEXT("path"), TEXT("back")};
	const TCHAR* const AtWords[] = {TEXT("hero"), TEXT("blow"), TEXT("front")};

	FVector FlatDir(const FVector& From, const FVector& To, const FVector& Fallback)
	{
		const FVector D(To.X - From.X, To.Y - From.Y, 0.0);
		return D.SizeSquared() < 1e-3 ? Fallback : D.GetSafeNormal();
	}
}

bool FBSItemGesture::LoadAll(const FBSFlatJson& LootItems, TArray<FBSItemGesture>& Out, TArray<FString>& OutErrors)
{
	using namespace BSItemGestureDetail;
	const int32 Before = OutErrors.Num();
	Out.Reset();
	const auto Ticks = [](float Seconds) { return FMath::Max(BSProgressionNum::Round(static_cast<double>(Seconds) * 60.0), 0); };
	for (const FString& Name : BSItemsJson::Children(LootItems, TEXT("gestes")))
	{
		const FString Root = FString(TEXT("gestes.")) + Name + TEXT(".");
		if (!LootItems.Has(Root + TEXT("on"))) { continue; } // texte de documentation
		const auto N = [&](const TCHAR* Key, float Default = 0.f) { return LootItems.NumberOr(Root + Key, Default); };
		FBSItemGesture G;
		G.Id = Name;
		if (!IsGestureTag(Name)) { OutErrors.Add(FString(TEXT("loot_items.json > ")) + Root + TEXT(" : l'id doit commencer par « geste_ »")); }
		const auto Word = [&](const TCHAR* Key, const TCHAR* Default, const auto& Words)
		{
			const FString Text = LootItems.TextOr(Root + Key, Default);
			const int32 Rank = WordAt(Text, Words);
			if (Rank < 0) { OutErrors.Add(FString(TEXT("loot_items.json > ")) + Root + Key + TEXT(" : inconnu « ") + Text + TEXT(" »")); }
			return FMath::Max(Rank, 0);
		};
		G.On = static_cast<EOn>(Word(TEXT("on"), TEXT(""), OnWords));
		G.Shape = static_cast<EShape>(Word(TEXT("shape"), TEXT("none"), ShapeWords));
		G.At = static_cast<EAt>(Word(TEXT("at"), TEXT("hero"), AtWords));
		G.Tags = LootItems.Texts(Root + TEXT("tags"));
		if (G.On == EOn::Kit && G.Tags.IsEmpty()) { OutErrors.Add(FString(TEXT("loot_items.json > ")) + Root + TEXT("tags : liste vide ou absente")); }
		G.Color = LootItems.TextOr(Root + TEXT("color"), G.Color);
		G.Sound = LootItems.TextOr(Root + TEXT("sound"), FString());
		G.Every = FMath::Max(BSProgressionNum::Round(N(TEXT("every"), 1.f)), 1);
		G.CooldownTicks = Ticks(N(TEXT("cooldown")));
		G.AfterDashTicks = Ticks(N(TEXT("after_dash")));
		G.AfterSkillTicks = Ticks(N(TEXT("after_skill")));
		G.BelowHealth = N(TEXT("below_health"));
		G.bFollow = LootItems.BoolOr(Root + TEXT("follow"), false);
		G.Ahead = N(TEXT("ahead"));
		G.Radius = N(TEXT("radius"));
		G.Length = N(TEXT("length"));
		G.HalfWidth = N(TEXT("half_width"));
		G.Count = FMath::Clamp(BSProgressionNum::Round(N(TEXT("count"), 1.f)), 1, 12);
		G.SpreadDeg = N(TEXT("spread_deg"));
		G.Damage = N(TEXT("damage"));
		G.ArmorRatio = N(TEXT("armor_ratio"));
		G.Knockback = N(TEXT("knockback"));
		G.Pull = N(TEXT("pull"));
		G.Stun = N(TEXT("stun"));
		G.AloneMult = N(TEXT("alone_mult"), 1.f);
		G.CrowdAdd = N(TEXT("crowd_add"));
		G.DelayTicks = Ticks(N(TEXT("delay")));
		G.Pulses = FMath::Clamp(BSProgressionNum::Round(N(TEXT("pulses"), 1.f)), 1, 12);
		G.IntervalTicks = FMath::Max(Ticks(N(TEXT("interval"), 0.3f)), 1);
		G.LastMult = N(TEXT("last_mult"), 1.f);
		G.StoreRatio = N(TEXT("store_ratio"));
		G.StoreCap = N(TEXT("store_cap"));
		G.Heal = N(TEXT("heal"));
		G.Ward = N(TEXT("ward"));
		G.WardTicks = Ticks(N(TEXT("ward_time")));
		G.CutSkill = N(TEXT("cut_skill"));
		G.CutDash = N(TEXT("cut_dash"));
		G.DashHero = LootItems.TextOr(Root + TEXT("dash_hero"), FString());
		G.DashFor = N(TEXT("dash_for"));
		G.bResetDash = LootItems.BoolOr(Root + TEXT("reset_dash"), false);
		G.Shake = N(TEXT("shake"));
		G.Stack = N(TEXT("stack"), 1.f);
		const bool bDisc = G.Shape == EShape::Burst;
		const bool bBlade = G.Shape == EShape::Line || G.Shape == EShape::Fan || G.Shape == EShape::Cross;
		if (bDisc && G.Radius <= 0.f) { OutErrors.Add(FString(TEXT("loot_items.json > ")) + Root + TEXT("radius : doit être positif")); }
		if (bBlade && G.Length <= 0.f) { OutErrors.Add(FString(TEXT("loot_items.json > ")) + Root + TEXT("length : doit être positif")); }
		if (G.Shape != EShape::None && !bDisc && G.HalfWidth <= 0.f) { OutErrors.Add(FString(TEXT("loot_items.json > ")) + Root + TEXT("half_width : doit être positif")); }
		Out.Add(G);
	}
	return OutErrors.Num() == Before;
}

// --- Le héros vit, les gestes répondent ------------------------------------------------------------------------------------

void FBSItemEffects::Tick()
{
	if (Moves.Pending.IsEmpty())
	{
		return;
	}
	const int32 Now = Host->ItemTick();
	if (Host->HeroHealth() <= 0.f)
	{
		Moves.Pending.Reset();
		return;
	}
	// Copie : une frappe peut en faire naître d'autres
	TArray<FBSItemGestureState::FPending> Due;
	for (int32 i = Moves.Pending.Num() - 1; i >= 0; --i)
	{
		FBSItemGestureState::FPending& P = Moves.Pending[i];
		if (Now < P.NextTick) { continue; }
		Due.Insert(P, 0);
		--P.Left;
		P.NextTick = Now + Config->Gestures[P.Gesture].IntervalTicks;
		if (P.Left <= 0) { Moves.Pending.RemoveAt(i); }
	}
	for (FBSItemGestureState::FPending& P : Due)
	{
		if (Config->Gestures[P.Gesture].bFollow) { P.Point = Host->HeroFeet(); }
		Pulse(P, P.Left <= 1);
	}
}

bool FBSItemGestureState::Count(int32 Blow)
{
	if (Blow == FBSItemEffects::NotABlow) { return false; }
	if (Blow == 0) { return true; }
	for (const int32 Known : Blows) { if (Known == Blow) { return false; } }
	Blows[NextBlow] = Blow;
	NextBlow = (NextBlow + 1) % BlowMemory;
	return true;
}

void FBSItemEffects::OnKitHit(uint64 TargetId, const FVector& Feet, const FString& Tag)
{
	if (TargetId != 0 && !IsEffectTag(Tag)) { Gesture(FBSItemGesture::EOn::Kit, Feet, Host->HeroFeet(), 1, Tag); }
}

void FBSItemEffects::Gesture(FBSItemGesture::EOn On, const FVector& Point, const FVector& From, int32 Hits, const FString& Tag, int32 Blow)
{
	const TArray<FBSItemGesture>& All = Config->Gestures;
	if (All.IsEmpty() || Hits <= 0)
	{
		return;
	}
	const int32 Now = Host->ItemTick();
	while (Moves.Each.Num() < All.Num()) { Moves.Each.Add(FBSItemGestureState::FOne()); }
	// « Tous les N coups » compte les frappes, pas les ennemis touchés : une foule ne multiplie pas les déclenchements
	bool bNewBlow = true;
	if (On == FBSItemGesture::EOn::Attack)
	{
		bNewBlow = Moves.Count(Blow);
		Hits = 1;
	}
	if (On == FBSItemGesture::EOn::DashStart) { ++Moves.Dashes; }
	if (On == FBSItemGesture::EOn::DashStart || On == FBSItemGesture::EOn::DashEnd) { Moves.DashTick = Now; }
	if (On == FBSItemGesture::EOn::Skill)
	{
		++Moves.Skills;
		Moves.SkillTick = Now;
	}
	for (int32 i = 0; i < All.Num(); ++i)
	{
		const FBSItemGesture& G = All[i];
		if (G.On != On || (On == FBSItemGesture::EOn::Kit && !G.Tags.Contains(Tag)) || Stacks(*G.Id) <= 0) { continue; }
		FBSItemGestureState::FOne& One = Moves.Each[i];
		if (Now < One.ReadyTick || (G.BelowHealth > 0.f && Host->HeroHealth() > Host->HeroMaxHealth() * G.BelowHealth)) { continue; }
		const int32 Window = G.AfterDashTicks > 0 ? Moves.Dashes : G.AfterSkillTicks > 0 ? Moves.Skills : 0;
		if (G.AfterDashTicks > 0 && Now - Moves.DashTick > G.AfterDashTicks) { continue; }
		if (G.AfterSkillTicks > 0 && Now - Moves.SkillTick > G.AfterSkillTicks) { continue; }
		if (Window > 0 && One.SpentWindow == Window) { continue; }
		if (G.Every > 1 && !bNewBlow) { continue; }
		if (BSItemEffectRules::Step(One.Counter, Hits, G.Every) <= 0) { continue; }
		if (G.StoreRatio > 0.f && One.Stored <= 0.f) { continue; } // rien n'a été encaissé : rien à rendre
		One.SpentWindow = Window;
		One.ReadyTick = Now + G.CooldownTicks;
		Launch(i, Point, From);
	}
}

void FBSItemEffects::Launch(int32 Index, const FVector& Point, const FVector& From)
{
	using namespace BSItemGestureDetail;
	const FBSItemGesture& G = Config->Gestures[Index];
	const float Count = G.Power(Stacks(*G.Id));
	const FVector Feet = Host->HeroFeet();
	++Moves.Fired;
	if (G.Heal > 0.f) { Host->HealHero(Host->HeroMaxHealth() * G.Heal * Count); }
	if (G.Ward > 0.f) { GiveWard(G.Ward * Count, G.WardTicks); }
	const bool bDashInstead = !G.DashHero.IsEmpty() && G.DashHero == Host->ItemHero();
	if (bDashInstead) { Host->CutDashCooldown(G.DashFor * Count); }
	else if (G.CutSkill > 0.f) { Host->CutSkillCooldown(G.CutSkill * Count); }
	if (G.CutDash > 0.f) { Host->CutDashCooldown(G.CutDash * Count); }
	if (G.bResetDash) { Host->ResetDashCooldown(); }
	if (G.Heal > 0.f || G.Ward > 0.f || G.CutSkill > 0.f || G.CutDash > 0.f || G.bResetDash) { Cue(*G.Id, EBSItemCue::Pulse, Feet, Feet, 0.f, *G.Sound); }
	if (G.Shape == FBSItemGesture::EShape::None)
	{
		return;
	}
	FBSItemGestureState::FPending P;
	P.Gesture = Index;
	P.From = From;
	const FVector Aim = BSItemEffectRules::FanDirs(Host->HeroAimDir(), 1, 0.f)[0];
	P.Dir = G.At == FBSItemGesture::EAt::Blow ? FlatDir(Feet, Point, Aim) : Aim;
	P.Point = G.At == FBSItemGesture::EAt::Blow ? Point : G.At == FBSItemGesture::EAt::Front ? Feet + P.Dir * G.Ahead : Feet;
	if (G.On == FBSItemGesture::EOn::DashStart && G.At == FBSItemGesture::EAt::Hero) { P.Point = From; }
	if (G.Shape == FBSItemGesture::EShape::Path || G.Shape == FBSItemGesture::EShape::Back) { P.Point = Point; }
	// Un coup reçu se renvoie : les lances partent du héros, vers l'attaquant
	if (G.On == FBSItemGesture::EOn::Hurt && G.Shape == FBSItemGesture::EShape::Fan) { P.Point = Feet; }
	P.Left = G.Pulses;
	P.Bonus = Moves.Each[Index].Stored;
	Moves.Each[Index].Stored = 0.f;
	P.NextTick = Host->ItemTick() + G.DelayTicks;
	if (G.DelayTicks <= 0)
	{
		const bool bLast = P.Left <= 1;
		const FBSItemGestureState::FPending First = P;
		--P.Left;
		P.NextTick += G.IntervalTicks;
		Pulse(First, bLast);
	}
	else if (G.DelayTicks >= WarnTicks)
	{
		Cue(*G.Id, EBSItemCue::Ready, P.Point, P.Point, G.Radius);
	}
	if (P.Left <= 0)
	{
		return;
	}
	if (Moves.Pending.Num() >= MaxPending) { Moves.Pending.RemoveAt(0); }
	Moves.Pending.Add(P);
}

void FBSItemEffects::GestureLine(const FBSItemGesture& G, const FVector& Origin, const FVector& Dir, float Length, float Damage,
	TArray<uint64>& Struck, bool bLoud)
{
	TArray<uint64> Ids;
	Host->ItemWorld().QueryBox(Origin, Dir, Length, G.HalfWidth, Ids);
	Cue(*G.Id, EBSItemCue::Line, Origin + BSItemGestureDetail::ChestLift, Origin + Dir * Length + BSItemGestureDetail::ChestLift, G.HalfWidth,
		bLoud ? *G.Sound : TEXT(""), bLoud ? G.Shake : 0.f);
	for (const uint64 Id : Ids)
	{
		// Des lames qui se croisent ne comptent qu'une fois par cible
		if (Struck.Contains(Id)) { continue; }
		Struck.Add(Id);
		Strike(Id, *G.Id, Damage * G.Reach(Ids.Num()), G.Knockback, Origin, true, G.Stun);
	}
}

void FBSItemEffects::Pulse(const FBSItemGestureState::FPending& Now, bool bLast)
{
	using EShape = FBSItemGesture::EShape;
	const FBSItemGesture& G = Config->Gestures[Now.Gesture];
	const float Count = G.Power(Stacks(*G.Id));
	if (Count <= 0.f)
	{
		return;
	}
	const bool bFinal = bLast && G.Pulses > 1;
	const float Damage = ((G.Damage + Host->HeroArmor() * G.ArmorRatio) * Count + Now.Bonus) * (bLast ? G.LastMult : 1.f)
		* (1.f + Config->GestureGrowth * static_cast<float>(FMath::Max(Host->ItemWave() - 1, 0)));
	if (G.Shape == EShape::Burst)
	{
		const bool bPull = G.Pull > 0.f && !bFinal;
		TArray<uint64> Ids;
		Host->ItemWorld().QueryDisc(Now.Point, G.Radius, Ids);
		Cue(*G.Id, EBSItemCue::Burst, Now.Point, Now.Point, G.Radius, *G.Sound, G.Shake);
		for (const uint64 Id : Ids)
		{
			FVector Feet;
			FVector Away = Now.Point;
			if (bPull && Host->ItemWorld().TargetFeet(Id, Feet))
			{
				// Le recul part de derrière la cible : elle vient vers le centre
				Away = Feet + BSItemGestureDetail::FlatDir(Now.Point, Feet, Now.Dir) * BSItemGestureDetail::PullBehind;
			}
			Strike(Id, *G.Id, Damage * G.Reach(Ids.Num()), bPull ? G.Pull : G.Knockback, Away, true, G.Stun);
		}
		return;
	}
	TArray<uint64> Struck;
	if (G.Shape == EShape::Path || G.Shape == EShape::Back)
	{
		const FVector Start = G.Shape == EShape::Back ? Now.Point : Now.From;
		const FVector End = G.Shape == EShape::Back ? Host->HeroFeet() : Now.Point;
		const float Span = static_cast<float>(FVector(End.X - Start.X, End.Y - Start.Y, 0.0).Size());
		GestureLine(G, Start, BSItemGestureDetail::FlatDir(Start, End, Now.Dir), FMath::Max(Span, 1.f), Damage, Struck, true);
		return;
	}
	if (G.Shape == EShape::Cross)
	{
		const FVector Side(-Now.Dir.Y, Now.Dir.X, 0.0);
		const double Half = static_cast<double>(G.Length) * 0.5;
		GestureLine(G, Now.Point - Now.Dir * Half, Now.Dir, G.Length, Damage, Struck, true);
		GestureLine(G, Now.Point - Side * Half, Side, G.Length, Damage, Struck, false);
		return;
	}
	bool bLoud = true;
	for (const FVector& Dir : BSItemEffectRules::FanDirs(Now.Dir, G.Shape == EShape::Fan ? G.Count : 1, G.SpreadDeg))
	{
		// Partie d'une cible, la lame la prend aussi
		GestureLine(G, Now.Point + Dir * (G.At == FBSItemGesture::EAt::Blow ? 0.3 : 0.5), Dir, G.Length, Damage, Struck, bLoud);
		bLoud = false;
	}
}
