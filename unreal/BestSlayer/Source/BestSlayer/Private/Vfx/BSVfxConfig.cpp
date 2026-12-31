#include "Vfx/BSVfxConfig.h"

namespace BSVfxConfigDetail
{
	/** Lecture d'une clé obligatoire : l'erreur nomme le fichier et la clé. */
	struct FReader
	{
		const FBSFlatJson& J;
		FString File;
		TArray<FString>& Errors;

		float Num(const FString& Key) const
		{
			float V = 0.f;
			if (!J.Number(Key, V))
			{
				Errors.Add(File + TEXT(" > ") + Key);
			}
			return V;
		}
		FString Text(const FString& Key) const
		{
			FString V;
			if (!J.Text(Key, V))
			{
				Errors.Add(File + TEXT(" > ") + Key);
			}
			return V;
		}
		FLinearColor Color(const FString& Key) const
		{
			FBSRgb C;
			const FString Hex = Text(Key);
			if (!BSVfxMath::ParseHex(Hex, C))
			{
				Errors.Add(File + TEXT(" > ") + Key + TEXT(" : couleur illisible"));
			}
			return BSVfxMath::ToLinear(C);
		}
		/** Couleur de danger, passée par la palette du joueur. */
		FLinearColor Danger(const FString& Key, const FBSDangerPalette* Palette, EBSColorblindMode Mode) const
		{
			FBSRgb C;
			if (!BSVfxMath::ParseHex(Text(Key), C))
			{
				Errors.Add(File + TEXT(" > ") + Key + TEXT(" : couleur illisible"));
			}
			return BSVfxMath::ToLinear(Palette != nullptr ? Palette->Adapt(C, Mode) : C);
		}
		void Pair(const FString& Key, float& A, float& B, float Scale = 1.f) const
		{
			A = Num(Key + TEXT(".0")) * Scale;
			B = Num(Key + TEXT(".1")) * Scale;
		}
		void PairOr(const FString& Key, float& A, float& B) const
		{
			A = J.NumberOr(Key + TEXT(".0"), A);
			B = J.NumberOr(Key + TEXT(".1"), B);
		}
	};

	FBSVfxBurst ReadBurst(const FReader& R, const FString& Name)
	{
		const FString K = FString(TEXT("bursts.")) + Name + TEXT(".");
		FBSVfxBurst B;
		const FString Kind = R.Text(K + TEXT("kind"));
		B.Kind = Kind == TEXT("spark") ? EBSVfxPart::Spark : Kind == TEXT("ember") ? EBSVfxPart::Ember : Kind == TEXT("dust") ? EBSVfxPart::Dust
			: Kind == TEXT("flare") ? EBSVfxPart::Flare : EBSVfxPart::Chunk;
		B.Amount = FMath::RoundToInt(R.Num(K + TEXT("amount")));
		B.Life = R.Num(K + TEXT("life"));
		R.Pair(K + TEXT("speed"), B.Speed0, B.Speed1, 100.f);
		B.Gravity = R.Num(K + TEXT("gravity")) * 100.f;
		B.SpreadDeg = R.Num(K + TEXT("spread"));
		R.Pair(K + TEXT("size"), B.Size0, B.Size1, 100.f);
		B.Damp = R.Num(K + TEXT("damp"));
		R.Pair(K + TEXT("grow"), B.Grow0, B.Grow1);
		B.Alpha = R.Num(K + TEXT("alpha"));
		return B;
	}

	FBSVfxRamp ReadRamp(const FReader& R, const FString& Hero)
	{
		const FString K = FString(TEXT("colors.")) + Hero + TEXT(".");
		FBSVfxRamp Out;
		Out.Core = R.Color(K + TEXT("core"));
		Out.Body = R.Color(K + TEXT("body"));
		Out.Deep = R.Color(K + TEXT("deep"));
		Out.Dust = R.Color(K + TEXT("dust"));
		return Out;
	}

	FBSVfxSignature ReadSignature(const FReader& R, const FString& Name)
	{
		const FString K = FString(TEXT("boss_impacts.signatures.")) + Name + TEXT(".");
		FBSVfxSignature S;
		S.Stone = R.Color(K + TEXT("stone"));
		S.Rim = R.Color(K + TEXT("rim"));
		S.Ember = R.Color(K + TEXT("ember"));
		S.DebrisColor = R.Color(K + TEXT("debris_color"));
		S.Dust = R.Color(K + TEXT("dust"));
		S.Flash = R.Color(K + TEXT("flash"));
		S.Light = R.Color(K + TEXT("light"));
		S.EmberEnergy = R.Num(K + TEXT("ember_energy"));
		S.LightEnergy = R.Num(K + TEXT("light_energy"));
		S.HeightMult = R.J.NumberOr(K + TEXT("height_mult"), 1.f);
		S.Sparks = R.J.NumberOr(K + TEXT("sparks"), 0.f);
		S.Molten = R.J.NumberOr(K + TEXT("molten"), 0.f);
		S.Debris = R.Text(K + TEXT("debris"));
		S.Sound = R.Text(K + TEXT("sound"));
		return S;
	}

	FBSVfxZoneKind ReadZone(const FReader& R, const FString& Name, const FString& Role, const FBSDangerPalette* Palette, EBSColorblindMode Mode)
	{
		const FString K = FString(TEXT("zones.kinds.")) + Name + TEXT(".");
		FBSVfxZoneKind Z;
		Z.Color = R.Danger(FString(TEXT("colorblind.base.")) + Role, Palette, Mode);
		Z.Hot = R.Color(K + TEXT("hot"));
		Z.BirthS = R.Num(K + TEXT("birth_s"));
		Z.DeathS = R.Num(K + TEXT("death_s"));
		Z.LightEnergy = R.Num(K + TEXT("light.energy"));
		Z.LightRangeMult = R.Num(K + TEXT("light.range_mult"));
		Z.LightHeightM = R.Num(K + TEXT("light.height"));
		Z.Flicker = R.Num(K + TEXT("light.flicker"));
		Z.FlickerHz = R.Num(K + TEXT("light.flicker_hz"));
		const int32 Num = R.J.ArrayNum(K + TEXT("layers"));
		if (Num == 0)
		{
			R.Errors.Add(R.File + TEXT(" > ") + K + TEXT("layers"));
		}
		for (int32 I = 0; I < Num; ++I)
		{
			const FString L = K + TEXT("layers.") + FString::FromInt(I) + TEXT(".");
			FBSVfxZoneLayer Y;
			Y.Mode = R.Text(L + TEXT("mode"));
			Y.PerM2 = R.Num(L + TEXT("per_m2"));
			Y.Min = FMath::RoundToInt(R.Num(L + TEXT("min")));
			Y.Max = FMath::RoundToInt(R.Num(L + TEXT("max")));
			R.Pair(L + TEXT("life_s"), Y.Life0, Y.Life1);
			R.Pair(L + TEXT("size"), Y.Size0, Y.Size1);
			R.Pair(L + TEXT("ring"), Y.Ring0, Y.Ring1);
			R.Pair(L + TEXT("speed"), Y.Speed0, Y.Speed1);
			R.PairOr(L + TEXT("grow"), Y.Grow0, Y.Grow1);
			Y.SpreadDeg = R.Num(L + TEXT("spread"));
			Y.Gravity = R.J.NumberOr(L + TEXT("gravity"), 0.f);
			Y.Damp = R.J.NumberOr(L + TEXT("damping"), 0.f);
			Y.Up = R.J.NumberOr(L + TEXT("up"), 0.f);
			Y.Energy = R.J.NumberOr(L + TEXT("energy"), 1.f);
			Y.Tall = R.J.NumberOr(L + TEXT("tall"), 1.5f);
			Y.bOnBurst = R.J.BoolOr(L + TEXT("on_burst"), false);
			const bool bSmoke = Y.Mode == TEXT("smoke");
			Y.Alpha = R.J.NumberOr(L + (bSmoke ? TEXT("max_alpha") : TEXT("alpha")), 1.f);
			Y.Hot = BSVfxMath::HexToLinear(R.J.TextOr(L + TEXT("hot"), FString()), Z.Hot);
			Y.Edge = BSVfxMath::HexToLinear(R.J.TextOr(L + (bSmoke ? TEXT("smoke") : TEXT("edge")), FString()), Z.Color);
			Z.Layers.Add(Y);
		}
		return Z;
	}

	/** Nom du premier segment d'une clé sous Head (« Head.nom.reste ») ; vide si la clé n'est pas dessous. */
	FString Segment(const FString& Key, const FString& Head, const FString& Tail)
	{
		// Tail vide : EndsWith("") est faux dans Unreal
		if (!Key.StartsWith(Head) || (!Tail.IsEmpty() && !Key.EndsWith(Tail)) || Key.Len() <= Head.Len() + Tail.Len())
		{
			return FString();
		}
		return Key.Mid(Head.Len(), Key.Len() - Head.Len() - Tail.Len());
	}
}

float FBSVfxNearShake::At(float DistanceM) const
{
	const float K = FMath::Clamp(1.f - DistanceM / FMath::Max(RadiusM, 0.01f), 0.f, 1.f);
	return Trauma * K * K;
}

float FBSVfxConfig::FeltTrauma(float Trauma, float RadiusM, float DistanceM, float MinShare)
{
	const float K = FMath::Clamp(1.f - DistanceM / FMath::Max(RadiusM, 0.01f), 0.f, 1.f);
	return Trauma * FMath::Max(K * K, MinShare);
}

float FBSVfxConfig::FeltKick(float KickM, float RadiusM, float DistanceM)
{
	return KickM * FMath::Clamp(1.f - DistanceM / FMath::Max(RadiusM, 0.01f), 0.f, 1.f);
}

bool FBSVfxConfig::Load(const FBSVfxSources& Src, TArray<FString>& OutErrors, const FBSDangerPalette* Palette, EBSColorblindMode Mode)
{
	using namespace BSVfxConfigDetail;
	const int32 Before = OutErrors.Num();
	const FReader V{Src.Vfx, TEXT("vfx.json"), OutErrors};
	const FReader F{Src.Feedback, TEXT("feedback.json"), OutErrors};

	Bursts.Sparks = ReadBurst(V, TEXT("sparks"));
	Bursts.Embers = ReadBurst(V, TEXT("embers"));
	Bursts.Smoke = ReadBurst(V, TEXT("smoke"));
	Bursts.Flare = ReadBurst(V, TEXT("flare"));
	Bursts.Debris = ReadBurst(V, TEXT("debris"));
	Bursts.Rock = ReadBurst(V, TEXT("rock"));
	Bursts.Scrap = ReadBurst(V, TEXT("scrap"));
	FantassinRamp = ReadRamp(V, TEXT("fantassin"));
	SevereRamp = ReadRamp(V, TEXT("severe"));
	BrecheRamp = ReadRamp(V, TEXT("breche"));
	DemainRamp = ReadRamp(V, TEXT("demain_9"));
	DemainSilk.Reset();
	for (const FString& Hex : V.J.Texts(TEXT("colors.demain_9.silk"))) { DemainSilk.Add(BSVfxMath::HexToLinear(Hex, DemainRamp.Body)); }
	Soot = V.Color(TEXT("colors.severe.soot"));
	Gem = V.Color(TEXT("colors.breche.gem"));
	Stone = V.Color(TEXT("colors.stone"));
	Metal = V.Color(TEXT("colors.metal"));
	SlabGain = V.J.NumberOr(TEXT("broken_ground.gain"), SlabGain);
	Places.Reset();
	for (const TCHAR* Place : {TEXT("fonderie"), TEXT("cour_nuit"), TEXT("cour_jour"), TEXT("radome")})
	{
		const FString Head = FString(TEXT("broken_ground.")) + Place;
		FPlace& P = Places.AddDefaulted_GetRef();
		P.Name = Place;
		P.Stone.Stone = V.Color(Head + TEXT(".stone"));
		P.Stone.Day = FMath::Clamp(V.J.NumberOr(Head + TEXT(".day"), 0.f), 0.f, 1.f);
		P.Stone.Early = FMath::Clamp(V.J.NumberOr(Head + TEXT(".early"), 0.f), 0.f, 0.6f);
	}

	Remains.Reset();
	const struct { const TCHAR* Name; EBSVfxPiece Shape; } Shapes[] = {{TEXT("bone"), EBSVfxPiece::Bone}, {TEXT("cloth"), EBSVfxPiece::Cloth}, {TEXT("plate"), EBSVfxPiece::Plate}, {TEXT("glass"), EBSVfxPiece::Glass},
		{TEXT("ring"), EBSVfxPiece::Ring}, {TEXT("rod"), EBSVfxPiece::Rod}, {TEXT("stud"), EBSVfxPiece::Stud}};
	for (const FString& Id : V.J.Texts(TEXT("remains.ids")))
	{
		const FString Head = FString(TEXT("remains.")) + Id;
		FBSVfxRemains& R = Remains.AddDefaulted_GetRef();
		R.Id = Id;
		R.Spill = V.Color(Head + TEXT(".spill"));
		for (const auto& One : Shapes)
		{
			const FString Key = Head + TEXT(".") + One.Name;
			if (!V.J.Has(Key + TEXT(".color"))) { continue; }
			FBSVfxPieceLook& Look = R.Pieces.AddDefaulted_GetRef();
			Look.Shape = One.Shape;
			Look.Color = V.Color(Key + TEXT(".color"));
			Look.Count = FMath::RoundToInt(V.Num(Key + TEXT(".count")));
			Look.Size0 = V.Num(Key + TEXT(".size_0")) * BSVfxMath::CmPerM;
			Look.Size1 = V.Num(Key + TEXT(".size_1")) * BSVfxMath::CmPerM;
		}
	}

	Budget.Particles = FMath::RoundToInt(V.Num(TEXT("budget.particles")));
	Budget.Tongues = FMath::RoundToInt(V.Num(TEXT("budget.tongues")));
	Budget.Blades = FMath::RoundToInt(V.Num(TEXT("budget.blades")));
	Budget.Spears = FMath::RoundToInt(V.Num(TEXT("budget.spears")));
	Budget.Spikes = FMath::RoundToInt(V.Num(TEXT("budget.spikes")));
	Budget.Lights = FMath::RoundToInt(V.Num(TEXT("budget.lights")));
	Budget.EnergyRef = V.Num(TEXT("budget.energy_ref"));
	Budget.QuietShare = FMath::Clamp(V.J.NumberOr(TEXT("hierarchy.quiet_share"), 1.f), 0.f, 1.f); // clé absente : règle éteinte
	Budget.QuietCm = V.J.NumberOr(TEXT("hierarchy.quiet_m"), 4.f) * BSVfxMath::CmPerM;
	const auto Heavy = [&V](const TCHAR* Who)
	{
		const FString Head = FString(TEXT("heavy.")) + Who;
		FBSVfxHeavy H;
		H.Girth = V.J.NumberOr(Head + TEXT(".girth"), H.Girth);
		H.Body = V.J.NumberOr(Head + TEXT(".body"), H.Body);
		H.Ultimate = V.J.NumberOr(Head + TEXT(".ultimate"), H.Ultimate);
		return H;
	};
	FantassinHeavy = Heavy(TEXT("fantassin"));
	SevereHeavy = Heavy(TEXT("severe"));
	BrecheHeavy = Heavy(TEXT("breche"));
	DemainHeavy = Heavy(TEXT("demain_9"));
	const FString D = TEXT("ultimate_draw.");
	FBSVfxDrawLook Draw;
	Draw.Count = FMath::Clamp(FMath::RoundToInt(V.Num(D + TEXT("count"))), 0, 32);
	Draw.Radius0 = V.Num(D + TEXT("radius_min")) * BSVfxMath::CmPerM;
	Draw.Radius1 = V.Num(D + TEXT("radius_max")) * BSVfxMath::CmPerM;
	Draw.SwirlRad = V.Num(D + TEXT("swirl_rad"));
	Draw.LengthS = V.Num(D + TEXT("length_s"));
	Draw.WidthCm = V.Num(D + TEXT("width_m")) * BSVfxMath::CmPerM;
	Draw.Energy = V.Num(D + TEXT("energy"));
	Draw.Sparks = FMath::RoundToInt(V.Num(D + TEXT("sparks")));
	Draw.NearCm = V.Num(D + TEXT("near_m")) * BSVfxMath::CmPerM;
	Draw.Glow = V.Num(D + TEXT("glow"));
	const TCHAR* const Drawn[] = {TEXT("fantassin"), TEXT("severe"), TEXT("demain_9"), TEXT("breche")};
	for (int32 I = 0; I < 4; ++I)
	{
		const FString H = D + TEXT("heroes.") + Drawn[I] + TEXT(".");
		FBSVfxDrawLook& Own = Draws[I];
		Own = Draw;
		Own.Count = FMath::Clamp(FMath::RoundToInt(static_cast<float>(Draw.Count) * V.Num(H + TEXT("count"))), 0, 32);
		Own.SwirlRad *= V.Num(H + TEXT("swirl"));
		Own.WidthCm *= V.Num(H + TEXT("width"));
		Own.Rise0 = V.Num(H + TEXT("rise_min")) * BSVfxMath::CmPerM;
		Own.Rise1 = V.Num(H + TEXT("rise_max")) * BSVfxMath::CmPerM;
		Own.Pulse = FMath::RoundToInt(V.Num(H + TEXT("pulse")));
	}
	CandelaPerEnergy = V.Num(TEXT("budget.candela_per_energy"));
	Gain = V.Num(TEXT("budget.gain"));
	FarM = V.Num(TEXT("budget.far_m"));

	const FString B = TEXT("boss_impacts.");
	Boss.FlashShare = F.Num(B + TEXT("flash_share"));
	Boss.LightRangeShare = F.Num(B + TEXT("light_range_share"));
	Boss.LightS = F.Num(B + TEXT("light_s"));
	Boss.MinShare = F.Num(B + TEXT("min_share"));
	Boss.SectorStepM = F.Num(B + TEXT("sector_step_m"));
	Boss.RectStepM = F.Num(B + TEXT("rect_step_m"));
	Boss.CrushS = F.Num(B + TEXT("crush_s"));
	Boss.WallHeightM = F.Num(B + TEXT("wall_height_m"));
	Boss.WaveFadeOutS = F.Num(B + TEXT("wave.fade_out_s"));
	Boss.WaveDebris = F.Num(B + TEXT("wave.debris_amount"));
	Boss.WaveDust = F.Num(B + TEXT("wave.dust_amount"));
	Boss.CraterLife = F.Num(B + TEXT("crater.life_s"));
	Boss.CraterAlpha = F.Num(B + TEXT("crater.alpha"));
	Boss.CraterMax = FMath::RoundToInt(F.Num(B + TEXT("crater.max")));
	Boss.CraterColor = F.Color(B + TEXT("crater.color"));
	Corpse.Dust = F.Color(TEXT("boss_death.dust_color"));
	Corpse.Reward = F.Color(TEXT("boss_death.reward_color"));
	Corpse.WaveM = F.Num(TEXT("boss_death.dust_wave_m"));
	Corpse.WaveS = F.Num(TEXT("boss_death.dust_wave_s"));
	Budget.Craters = FMath::Min(Boss.CraterMax, FMath::RoundToInt(V.Num(TEXT("budget.craters"))));

	Signatures.Reset();
	BossLooks.Reset();
	Attacks.Reset();
	for (const FBSFlatJson::FEntry& E : Src.Feedback.Entries)
	{
		const FString Sig = Segment(E.Key, B + TEXT("signatures."), TEXT(".stone"));
		if (!Sig.IsEmpty())
		{
			FNamed N;
			N.Name = Sig;
			N.Look = ReadSignature(F, Sig);
			Signatures.Add(N);
		}
		const FString Id = Segment(E.Key, B + TEXT("bosses."), FString());
		if (!Id.IsEmpty())
		{
			FBossLook L;
			L.Boss = Id;
			L.Signature = E.Text;
			BossLooks.Add(L);
		}
		// Les clés « contremaitre.pilon » portent un point : l'aplatissement les garde telles quelles
		const FString Attack = Segment(E.Key, B + TEXT("attacks."), TEXT(".trauma"));
		if (!Attack.IsEmpty())
		{
			const FString K = B + TEXT("attacks.") + Attack + TEXT(".");
			FBSVfxBossAttack A;
			A.Key = Attack;
			A.Trauma = E.Number;
			A.RadiusM = F.Num(K + TEXT("radius_m"));
			A.KickM = Src.Feedback.NumberOr(K + TEXT("kick_m"), 0.f);
			A.bCrater = Src.Feedback.BoolOr(K + TEXT("crater"), false);
			A.bOwnSound = Src.Feedback.Text(K + TEXT("sound"), A.Sound);
			Src.Feedback.Text(K + TEXT("signature"), A.Signature);
			Attacks.Add(A);
		}
	}
	if (const FBSVfxSignature* Forge = SignatureNamed(TEXT("forge")))
	{
		Default = *Forge;
	}
	else
	{
		OutErrors.Add(TEXT("feedback.json > boss_impacts.signatures.forge"));
	}
	PetardShake.Trauma = F.Num(TEXT("shake_near.petard_explosion.trauma"));
	PetardShake.RadiusM = F.Num(TEXT("shake_near.petard_explosion.radius_m"));
	TankShake.Trauma = F.Num(TEXT("shake_near.tank_slam.trauma"));
	TankShake.RadiusM = F.Num(TEXT("shake_near.tank_slam.radius_m"));
	MarksMaxPx = F.Num(TEXT("hero_readability.marks_max_height_px"));

	Orb.Enemy.Body = F.Danger(TEXT("enemy_orb.body_color"), Palette, Mode);
	Orb.Enemy.Core = F.Danger(TEXT("enemy_orb.core_color"), Palette, Mode);
	Orb.Enemy.Deep = BSVfxMath::Mix(Orb.Enemy.Body, FLinearColor(0.f, 0.f, 0.f), 0.6f);
	Orb.Reflected.Body = F.Color(TEXT("enemy_orb.reflected_color"));
	Orb.Reflected.Core = BSVfxMath::Mix(Orb.Reflected.Body, FLinearColor(1.f, 1.f, 1.f), 0.5f);
	Orb.Reflected.Deep = BSVfxMath::Mix(Orb.Reflected.Body, FLinearColor(0.f, 0.f, 0.f), 0.6f);

	Fire = ReadZone(F, TEXT("fire"), TEXT("fire"), Palette, Mode);
	Lightning = ReadZone(F, TEXT("lightning"), TEXT("lightning"), Palette, Mode);
	Acid = ReadZone(F, TEXT("acid"), TEXT("ranged"), Palette, Mode);

	Fantassin.Take(Src.Fantassin, TEXT("vfx"), TEXT("fantassin.json > vfx"));
	Severe.Take(Src.Severe, TEXT("vfx"), TEXT("severe.json > vfx"));
	Demain9.Take(Src.Demain9, TEXT("vfx"), TEXT("demain_9.json > vfx"));
	Breche.Take(Src.Breche, TEXT("vfx"), TEXT("breche.json > vfx"));
	Petard.Take(Src.Vfx, TEXT("petard"), TEXT("vfx.json > petard"));
	OrbSheet.Take(Src.Vfx, TEXT("orb"), TEXT("vfx.json > orb"));
	TankSlam.Take(Src.Vfx, TEXT("tank_slam"), TEXT("vfx.json > tank_slam"));
	RamStart.Take(Src.Vfx, TEXT("ram_start"), TEXT("vfx.json > ram_start"));
	WallCrash.Take(Src.Vfx, TEXT("wall_crash"), TEXT("vfx.json > wall_crash"));
	MatchRift.Take(Src.Vfx, TEXT("match_rift"), TEXT("vfx.json > match_rift"));
	SevereCharge.Take(Src.Vfx, TEXT("severe_charge"), TEXT("vfx.json > severe_charge"));
	BrecheMoves.Take(Src.Vfx, TEXT("breche_moves"), TEXT("vfx.json > breche_moves"));
	Items.Take(Src.Vfx, TEXT("items"), TEXT("vfx.json > items"));
	DemainHeld.Take(Src.Vfx, TEXT("demain_9"), TEXT("vfx.json > demain_9"));
	for (const FBSVfxSheet* S : {&Fantassin, &Severe, &Demain9, &Breche, &Petard, &OrbSheet, &TankSlam, &RamStart, &WallCrash, &Items, &DemainHeld, &SevereCharge, &MatchRift, &BrecheMoves})
	{
		if (S->Json.Entries.Num() == 0)
		{
			OutErrors.Add(S->Name);
		}
	}
	return OutErrors.Num() == Before;
}

const FBSVfxSignature* FBSVfxConfig::SignatureNamed(const FString& Name) const
{
	for (const FNamed& N : Signatures)
	{
		if (N.Name == Name)
		{
			return &N.Look;
		}
	}
	return nullptr;
}

FBSGroundStone FBSVfxConfig::GroundStone(const FString& Place) const
{
	for (const FPlace& P : Places)
	{
		if (P.Name == Place) { return P.Stone; }
	}
	return Places.Num() > 0 ? Places[0].Stone : FBSGroundStone();
}

FBSVfxRamp FBSVfxConfig::DemainAt(int32 I) const
{
	FBSVfxRamp R = DemainRamp;
	const int32 N = DemainSilk.Num();
	if (N > 0)
	{
		R.Body = DemainSilk[FMath::Abs(I) % N];
		R.Core = BSVfxMath::Mix(DemainRamp.Core, DemainSilk[(FMath::Abs(I) + 1) % N], 0.45f);
	}
	return R;
}

const FBSVfxRemains* FBSVfxConfig::RemainsOf(const FString& EnemyId) const
{
	for (const FBSVfxRemains& R : Remains) { if (R.Id == EnemyId) { return &R; } }
	return nullptr;
}

const FBSVfxSignature& FBSVfxConfig::SignatureOf(const FString& BossId) const
{
	for (const FBossLook& L : BossLooks)
	{
		if (L.Boss == BossId)
		{
			if (const FBSVfxSignature* S = SignatureNamed(L.Signature))
			{
				return *S;
			}
		}
	}
	return Default;
}

const FBSVfxSignature& FBSVfxConfig::SignatureFor(const FString& BossId, const FString& Feel) const
{
	if (Feel == TEXT("meltdown_wave") || Feel == TEXT("furnace"))
	{
		if (const FBSVfxSignature* Melt = SignatureNamed(TEXT("fonte")))
		{
			return *Melt;
		}
	}
	const FBSVfxBossAttack* Attack = AttackOf(BossId, Feel);
	const FBSVfxSignature* Own = Attack && !Attack->Signature.IsEmpty() ? SignatureNamed(Attack->Signature) : nullptr;
	return Own ? *Own : SignatureOf(BossId);
}

FString FBSVfxConfig::SoundFor(const FString& BossId, const FString& Feel) const
{
	const FBSVfxBossAttack* Attack = AttackOf(BossId, Feel);
	if (Attack && Attack->bOwnSound)
	{
		return Attack->Sound;
	}
	const FBSVfxSignature* Own = Attack && !Attack->Signature.IsEmpty() ? SignatureNamed(Attack->Signature) : nullptr;
	return Own ? Own->Sound : SignatureOf(BossId).Sound;
}

const FBSVfxBossAttack* FBSVfxConfig::AttackOf(const FString& BossId, const FString& Feel) const
{
	const FString Key = BossId + TEXT(".") + Feel;
	for (const FBSVfxBossAttack& A : Attacks)
	{
		if (A.Key == Key)
		{
			return &A;
		}
	}
	return nullptr;
}
