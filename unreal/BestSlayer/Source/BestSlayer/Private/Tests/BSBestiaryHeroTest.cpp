// Le Bourdon devant les quatre vrais kits : un geste ne sonne qu'une fois, et il répond avant de mourir aux vagues 3, 10, 15 et 20.
// Cloud seulement : bash unreal/tools/cloud-tests/run.sh bestiaire_heros.

#include "BSTestMacros.h"

#ifdef BS_CLOUD_TESTS

#include "BSBestiaryRig.h"
#include "BSHeroReflexRig.h"

namespace BSBestiaryHeroTest
{
	using namespace BSBestiaryTest;

	const char* const Names[] = {"Fantassin", "Sévère", "Demain-9", "Brèche"};

	/** Même lecture que ABSBourdon::HearBlow. Le banc du Fantassin nomme sa ruée « dash », le jeu « dash_attack ». */
	inline EBSBellGesture GestureOf(const FBSKitHit& Hit)
	{
		const std::string Tag = Hit.Tag == TEXT("dash") ? "dash_attack" : *Hit.Tag;
		return static_cast<EBSBellGesture>(FMath::RoundToInt(Foes().NumberOr(("types.bourdon.moves.gauge.gestures." + Tag).c_str(), 0.f)));
	}

	/** Le banc commun ne déplace pas le héros sur un pas éclair : ici, si. Sans quoi Demain-9 ne traverse jamais la cloche. */
	struct FStepWorld : FBSFakeHeroWorld
	{
		FVector HeroPos = FVector(0, 0, 0);
		virtual FVector MoveHero(const FVector& Delta) override { HeroPos = HeroPos + Delta; return HeroPos; }
		/** Le vrai monde ajoute à la liste ; le banc la vide, et l'ultime, qui empile des disques, perdait sa cible. */
		virtual void QueryDisc(const FVector& CenterFeet, float Radius, TArray<uint64>& Out) const override
		{
			TArray<uint64> Here;
			FBSFakeHeroWorld::QueryDisc(CenterFeet, Radius, Here);
			for (const uint64 Id : Here) { Out.Add(Id); }
		}
	};
	class FStepper : public BSReflexRig::TRoster<FBSDemain9Kit, FStepWorld>
	{
	public:
		FStepper() : TRoster("demain_9", true)
		{
			FBSDemain9Config C;
			TArray<FString> Errors;
			Kit.Stats.LoadCatalog(BSReflexRig::File("stats.json", bTuned));
			FBSDemain9Config::Load(BSReflexRig::File("heroes/demain_9.json", bTuned), BSReflexRig::File("hero_controller.json", bTuned), Feedback, BSReflexRig::File("loot_items.json", bTuned), C, Errors);
			Kit.Configure(C);
		}
		virtual bool IsLunging() const override { return Kit.IsLunging(); }
		virtual bool IsInvulnerable() const override { return Kit.IsInvulnerable(); }
		virtual bool IsFinisher() const override { return Kit.IsFinisher(); }
		virtual bool UltStarted() const override { return Kit.IsUltimateWindup(); }
		virtual int32 Combo() const override { return Kit.ComboStep(); }

	protected:
		virtual void Advance() override
		{
			FBSDemain9Input In;
			Fill(In);
			In.bSkillPressed = Keys.bSkill;
			In.bUltimatePressed = Keys.bUlt;
			In.StepRoomM = Room(World);
			World.HeroPos = Pos;
			Kit.Tick(In, World);
			Pos = World.HeroPos;
			const FBSDemain9Move& M = Kit.GetMove();
			if (M.bTeleport) { Pos = M.TeleportTo; }
			Move(M.Velocity, M.bOverrideZ);
		}
	};

	/** Un héros devant la cloche. Heavy : multiplicateur posé sur ses dégâts pour lui donner sa puissance de la vague. */
	struct FDuel
	{
		std::unique_ptr<BSReflexRig::FHero> Hero;
		FBody<FBSBourdonBrain> Bell = Bourdon();
		uint64 Target = 0;
		float Health = 1e9f, Full = 1e9f, Heavy = 0.f;
		/** Puissance de la vague, sans que la cible suive le héros. */
		float Power = 0.f;
		int32 Read = 0;
		/** Faux : la cloche ne bouge pas, le héros la traverse (aller et retour de Demain-9). */
		bool bFollows = true;
		int32 Notes = 0;
		int32 Rings = 0;
		int32 Hits = 0;
		/** Dégâts des gestes (sans échos ni zones), avant et après la réponse de la cloche. */
		float Raw = 0.f, Dealt = 0.f;
		std::set<std::string> Tags;

		explicit FDuel(int32 Which) : Hero(Which == 2 ? std::unique_ptr<BSReflexRig::FHero>(std::make_unique<FStepper>()) : BSReflexRig::Make(Which, true))
		{ Target = Hero->AddTarget(FVector(1.5, 0, 0), 0.75f); }

		/** Un pas de jeu ; la cible reste au contact. bAnswers faux : la cloche écoute, sans jouer ses coups. */
		void Step(bool bAnswers)
		{
			if (bAnswers || Heavy > 0.f || bFollows) { Hero->MoveTarget(Target, Hero->Pos.X + 1.5); }
			Hero->Step();
			Bell.Brain.Gauge.Step(Bell.Brain.T, Dt);
			if (bAnswers && Health > 0.f && Bell.Step() && Bell.Struck.back() == EBSBestiaryAttack::Overload) { ++Notes; }
			const auto& Log = LogOf();
			for (; Read < Log.Num(); ++Read)
			{
				const FBSKitHit& Hit = Log[Read].Hit;
				FBSBellBlow In = Blow(1, GestureOf(Hit), FMath::Max(Heavy, Power) * Hit.Damage / Full);
				In.Number = Hit.Blow; // comme ABSBourdon::HearBlow
				const FBSBellAnswer Answer = Bell.Brain.Gauge.Strike(Bell.Brain.T, In);
				Health -= Heavy * Hit.Damage * Answer.Mult;
				if (In.Gesture != EBSBellGesture::Silent) { Raw += Hit.Damage; Dealt += Hit.Damage * Answer.Mult; }
				Rings += Answer.bRang ? 1 : 0;
				++Hits;
				Tags.insert(*Hit.Tag);
			}
		}
		const TArray<FBSFakeHeroWorld::FLog>& LogOf() const;
	};

	/** Les mondes factices ont chacun leur type de journal : on les relit dans un seul. */
	thread_local TArray<FBSFakeHeroWorld::FLog> Shared;
	template <typename TWorld>
	const TArray<FBSFakeHeroWorld::FLog>& Copy(const TWorld& World)
	{
		for (int32 I = Shared.Num(); I < World.Log.Num(); ++I)
		{
			FBSFakeHeroWorld::FLog L;
			L.Target = World.Log[I].Target;
			L.Hit = World.Log[I].Hit;
			Shared.Add(L);
		}
		return Shared;
	}
	const TArray<FBSFakeHeroWorld::FLog>& FDuel::LogOf() const
	{
		if (Read == 0) { Shared.Reset(); }
		if (const auto* F = dynamic_cast<const BSReflexRig::FFantassin*>(Hero.get())) { return Copy(F->World); }
		if (const auto* S = dynamic_cast<const BSReflexRig::FSevere*>(Hero.get())) { return Copy(S->World); }
		if (const auto* D = dynamic_cast<const FStepper*>(Hero.get())) { return Copy(D->World); }
		return Copy(static_cast<const BSReflexRig::FBreche&>(*Hero).World);
	}

	/** Dégâts par seconde du combo seul, sans objets : 10 s à marteler. */
	float BareDps(int32 Which)
	{
		FDuel D(Which);
		for (int32 I = 0; I < 600; ++I) { D.Hero->Keys.bAttack = I % 6 == 0; D.Step(false); }
		return static_cast<float>(D.Hero->Dealt() / 10.0);
	}
}

using namespace BSBestiaryHeroTest;

BS_TEST(FBSBestiaryBellKits, "BestSlayer.Bestiary.BellAnswersTheRealKits")
{
	for (int32 H = 0; H < 4; ++H)
	{
		const float Bare = BareDps(H);
		BS_TRUE("le combo touche", Bare > 5.f);
		for (const int32 W : {3, 10, 15, 20})
		{
			FDuel D(H);
			D.Full = D.Health = BellHealth(W);
			D.Heavy = HeroDps(H, W) / Bare;
			int32 I = 0;
			for (; I < 60 * 20 && D.Health > 0.f; ++I) { D.Hero->Keys.bAttack = I % 6 == 0; D.Step(true); }
			std::printf("  vague %d, %s : %.0f PV, %.0f/s ; %d note(s), mort en %.1f s\n", W, Names[H], D.Full, HeroDps(H, W), D.Notes, static_cast<float>(I) * Dt);
			BS_TRUE("sa note part avant sa mort", D.Notes >= 1);
			BS_TRUE("il finit par tomber", D.Health <= 0.f);
		}
	}
	BS_PASS;
}

BS_TEST(FBSBestiaryOneGesture, "BestSlayer.Bestiary.OneGestureRingsOnce")
{
	for (int32 H = 0; H < 4; ++H)
	{
		const auto Press = [&](const char* What, bool bAttack, bool bSkill, bool bUlt, int32 Again = 0)
		{
			FDuel D(H);
			D.bFollows = false;
			if (bUlt) { D.Hero->FillUlt(); }
			D.Hero->Keys.bAttack = bAttack;
			D.Hero->Keys.bSkill = bSkill;
			D.Hero->Keys.bUlt = bUlt;
			for (int32 I = 0; I < 60 * 7; ++I)
			{
				if (Again > 0 && I == Again) { D.Hero->Keys.bSkill = true; }
				D.Step(false);
			}
			std::string Seen;
			for (const std::string& T : D.Tags) { Seen += " " + T; }
			std::printf("  %s, %s : %d touche(s), %d note(s) ;%s\n", Names[H], What, D.Hits, D.Rings, Seen.c_str());
			return D;
		};
		const FDuel Click = Press("un clic", true, false, false), Skill = Press("sa compétence", false, true, false, 40), Ult = Press("son ultime", false, false, true);
		BS_EQ("un clic sonne une fois", Click.Rings, 1);
		BS_TRUE("la compétence, aller, retour et relance : une fois au plus", Skill.Hits > 0 && Skill.Rings <= 1);
		BS_TRUE("l'ultime, une fois au plus", Ult.Hits > 0 && Ult.Rings == 1);
	}
	BS_PASS;
}

BS_TEST(FBSBestiarySilenceGain, "BestSlayer.Bestiary.AGestureBornInSilenceKeepsItsBonus")
{
	for (int32 H = 0; H < 4; ++H)
	{
		const float Bare = BareDps(H);
		for (int32 Kind = 0; Kind < 3; ++Kind)
		{
			FDuel D(H);
			D.Full = D.Health = BellHealth(10);
			D.bFollows = false;
			if (Kind == 2) { D.Hero->FillUlt(); }
			D.Hero->Keys.bAttack = Kind == 0;
			D.Hero->Keys.bSkill = Kind == 1;
			D.Hero->Keys.bUlt = Kind == 2;
			const float Power = HeroDps(H, 10) / Bare;
			for (int32 I = 0; I < 60 * 4; ++I)
			{
				if (Kind == 1 && I == 40) { D.Hero->Keys.bSkill = true; }
				D.Power = Power;
				D.Step(false);
			}
			const float Gain = D.Raw > 0.f ? D.Dealt / D.Raw : 0.f;
			std::printf("  %s, %s dans le silence : x%.2f sur %d touche(s)\n", Names[H], Kind == 0 ? "clic" : Kind == 1 ? "compétence" : "ultime", Gain, D.Hits);
			// Le Sceau de la Sévère est une zone posée : elle ne sonne pas, donc sans bonus
			if (H == 1 && Kind == 1) { BS_TRUE("le Sceau use sans sonner", D.Hits > 0 && D.Rings == 0); continue; }
			BS_TRUE("au moins moitié plus fort", Gain >= 1.5f);
		}
	}
	BS_PASS;
}

BS_TEST(FBSBestiarySilencePays, "BestSlayer.Bestiary.KeepingSilentIsNotSlower")
{
	// Marteler, ou frapper par salves en laissant la cloche se taire : le second ne reçoit jamais la note et ne coûte pas plus de 25 % de temps
	for (int32 H = 0; H < 4; ++H)
	{
		const float Bare = BareDps(H);
		for (const int32 W : {3, 10, 15, 20})
		{
			const auto Fight = [&](int32 Burst, int32& OutNotes)
			{
				FDuel D(H);
				D.Full = D.Health = BellHealth(W);
				D.Heavy = HeroDps(H, W) / Bare;
				int32 I = 0, Rung = 0, Pressed = 0, Since = 0;
				bool bRest = false;
				for (; I < 60 * 20 && D.Health > 0.f; ++I)
				{
					if (D.Rings - Rung >= Burst) { Rung = D.Rings; bRest = true; }
					if (bRest && D.Bell.Brain.Gauge.IsSilent(D.Bell.Brain.T)) { bRest = false; }
					// Ses derniers PV tiennent sous la note de trop : on l'achève sans attendre
					const FBSBourdonTuning& T = D.Bell.Brain.T;
					if (D.Health / D.Full < T.NoteShare * (1.f - static_cast<float>(D.Bell.Brain.Gauge.GetRung(T)) / static_cast<float>(D.Bell.Brain.Gauge.Limit(T)))) { bRest = false; }
					// Qui se tait appuie une fois, voit son coup porter, puis décide ; qui martèle appuie sans cesse
					const bool bPress = Burst >= 1000 ? I % 6 == 0 : !bRest && (D.Rings == Pressed || I - Since > 40);
					if (bPress) { Pressed = D.Rings + 1; Since = I; }
					D.Hero->Keys.bAttack = bPress;
					D.Step(true);
				}
				OutNotes = D.Notes;
				return static_cast<float>(I) * Dt;
			};
			int32 MashNotes = 0, Best = 0;
			const float Mash = Fight(1000, MashNotes);
			float Calm = 1.e6f;
			for (int32 Burst = 1; Burst <= 4; ++Burst)
			{
				int32 Notes = 0;
				const float S = Fight(Burst, Notes);
				if (Notes == 0 && S < Calm) { Calm = S; Best = Burst; }
			}
			std::printf("  vague %d, %s : marteler %.1f s et %d note(s) ; se taire %.1f s, 0 note, salves de %d (%+.0f %%)\n", W, Names[H], Mash, MashNotes, Calm, Best, 100.f * (Calm / Mash - 1.f));
			BS_TRUE("se taire paie", Calm <= 1.25f * Mash);
		}
	}
	BS_PASS;
}

#endif // BS_CLOUD_TESTS
