#pragma once

// Banc commun aux quatre héros : les mêmes appuis, le même monde, les données du jeu ou celles réglées pour Unreal.

#include "BSCombatTestUtil.h"
#include "BSFakeHeroWorld.h"
#include "BSHeroTestData.h"
#include "BSTunedJsonFixture.h"
#include "Combat/BSFantassinKit.h"
#include "Hero/Breche/BSBrecheKit.h"
#include "Hero/Common/BSHeroStepRule.h"
#include "Hero/Demain9/BSDemain9Config.h"
#include "Hero/Demain9/BSDemain9Kit.h"
#include "Hero/Severe/BSSevereKit.h"
#include "Net/BSNetInput.h"
#include <map>
#include <memory>
#include <string>

namespace BSReflexRig
{
	/** Un fichier de réglages, lu une seule fois : le banc construit des milliers de héros. */
	inline const FBSFlatJson& File(const char* Name, bool bTuned)
	{
		static std::map<std::string, FBSFlatJson> Known[2];
		const auto It = Known[bTuned ? 1 : 0].find(Name);
		if (It != Known[bTuned ? 1 : 0].end()) { return It->second; }
		FBSFlatJson& Out = Known[bTuned ? 1 : 0][Name];
		if (bTuned)
		{
			for (const auto& E : BSTunedJsonFixture::Files().at(Name))
			{
				if (E.Text) { Out.AddText(E.Key, E.Text); } else { Out.AddNumber(E.Key, E.Number); }
			}
			return Out;
		}
		BSHeroTestData::Load(Name, Out);
		return Out;
	}

	struct FKeys
	{
		bool bAttack = false;
		bool bDash = false;
		bool bJump = false;
		bool bSkill = false;
		bool bUlt = false;
	};

	/** Un héros sur sol plat, face à +X. Mur en WallX et bord du vide en HoleX, facultatifs. */
	class FHero
	{
	public:
		explicit FHero(const char* InId, bool bInTuned) : Id(InId), bTuned(bInTuned), Feedback(File("feedback.json", bInTuned)) {}
		virtual ~FHero() {}

		const char* Id;
		bool bTuned;
		FBSFlatJson Feedback;
		FKeys Keys;
		bool bHeld = false;
		FVector MoveDir = FVector(0, 0, 0);
		/** Visée à plat, en degrés ; 0 : vers +X. */
		float AimDeg = 0.f;
		/** L'Aller-retour déplace vraiment le héros ; faux : le test le remet à zéro à chaque image. */
		bool bWalks = false;
		FVector Pos = FVector(0, 0, 0);
		FVector Vel = FVector(0, 0, 0);
		bool bGrounded = true;
		double WallX = 1e9;
		double HoleX = 1e9;
		static constexpr float BodyRadius = 0.35f;
		TArray<FBSStepHazard> Hazards;
		/** Place mesurée par ce poste à ce tick, et celle que la trame de l'autre lui impose. */
		float Asked = -1.f;
		bool bGiven = false;
		float Given = -1.f;
		/** Poste invité : il joue la place telle que sa trame la porte (arrondie), celle que l'hôte recevra. */
		bool bSends = false;
		int32 Tick = 0;
		/** Arrêts demandés à ce tick (ms), et annonces des réflexes depuis le début. */
		TArray<int32> Freezes;
		TArray<FBSHeroReflexEvent> Said;

		virtual FBSHeroReflex& Reflex() = 0;
		virtual bool IsAttacking() const = 0;
		virtual bool IsDashing() const = 0;
		virtual bool IsLunging() const = 0;
		virtual bool IsInvulnerable() const = 0;
		virtual bool IsStaggered() const = 0;
		virtual bool IsFinisher() const = 0;
		virtual bool SkillSpent() const = 0;
		/** La seconde pression de la compétence paie plus tard : une main qui joue bien attend. */
		virtual bool ShouldWaitSkill() const { return false; }
		virtual bool UltStarted() const = 0;
		virtual void FillUlt() = 0;
		virtual int32 DashCooldown() const = 0;
		virtual int32 Combo() const = 0;
		/** Coup d'un ennemi posé devant ; vrai s'il a fait mal. */
		virtual bool Hurt(float Damage) = 0;
		virtual uint64 AddTarget(const FVector& At, float Radius) = 0;
		virtual void MoveTarget(uint64 Target, double X) = 0;
		virtual void PlaceTarget(uint64 Target, const FVector& Feet) = 0;
		virtual double Dealt() const = 0;
		/** Dégâts reçus par une cible depuis la ligne From du journal ; From avance jusqu'à la fin. */
		virtual void Collect(int32& From, std::map<uint64, double>& Into) const = 0;
		/** Dégâts du combo et des ruées, puis ceux de la compétence et de l'ultime. */
		virtual void Split(double& OutMelee, double& OutSkill) const = 0;
		/** Dégâts par étiquette de coup, pour savoir d'où vient la puissance. */
		virtual std::map<std::string, double> ByTag() const = 0;
		virtual int32 HitsTagged(const char* Tag) const = 0;
		/** Numéro de frappe et cible de chaque touche du combo ou de la ruée (FBSKitHit::Blow), dans l'ordre. */
		struct FBlowHit { int32 Blow = 0; uint64 Target = 0; };
		virtual TArray<FBlowHit> Blows() const = 0;

		void Step()
		{
			Freezes.Reset();
			Advance();
			for (const FBSHeroReflexEvent& E : Reflex().TakeEvents()) { Said.Add(E); }
			Keys = FKeys();
			++Tick;
		}
		void Run(int32 N) { for (int32 I = 0; I < N; ++I) { Step(); } }
		int32 CountSaid(EBSHeroReflexKind Kind) const
		{
			int32 N = 0;
			for (const FBSHeroReflexEvent& E : Said) { N += E.Kind == Kind ? 1 : 0; }
			return N;
		}

	protected:
		virtual void Advance() = 0;

		/** Comme les composants du jeu : cible devant (ou place donnée par la trame), puis BSHeroStepRule::Clip, la règle du jeu. */
		template <typename TWorld>
		float Room(const TWorld& World)
		{
			const FBSHeroReflexConfig& C = Reflex().Config;
			if (!C.HasStep() || !bGrounded) { return -1.f; }
			TArray<FVector> Points;
			TArray<float> Radii;
			for (const auto& T : World.Targets) { Points.Add(T.Feet); Radii.Add(T.Radius); }
			const auto Scenery = [this](const FVector& From, const FVector& To, double& OutPart)
			{
				if (To.X == From.X) { return From.X <= HoleX; } // vers le bas : le sol, sauf au-dessus du vide
				if (To.X < WallX) { return false; }
				OutPart = FMath::Max((WallX - From.X) / (To.X - From.X), 0.0);
				return true;
			};
			const auto Measure = [&](float Free) { return BSHeroStepRule::Clip(Pos, BSHitGeometry::DirFromYaw(AimDeg), Free, BodyRadius, Hazards, Scenery); };
			Asked = Measure(BSHitGeometry::StepRoom(Pos, BSHitGeometry::DirFromYaw(AimDeg), Points, Radii, C.StepConeDeg, C.StepSeekM, C.StepGapM));
			if (bSends)
			{
				FBSNetInputFrame Frame;
				Frame.StepRoomM = Asked;
				Given = static_cast<float>(BSNetInputCodec::AsReceived(Frame).StepRoomM);
			}
			return bGiven || bSends ? Measure(Given) : Asked;
		}
		void Move(const FVector& V, bool bOwnZ)
		{
			Vel = V;
			if (!bOwnZ) { Vel.Z = bGrounded ? 0.0 : Vel.Z - 9.8 * 2.2 / 60.0; }
			Pos = Pos + Vel * (1.0 / 60.0);
			Pos.X = FMath::Min(Pos.X, WallX - 0.35);
			bGrounded = Pos.Z <= 0.0 && Vel.Z <= 0.0;
			if (bGrounded) { Pos.Z = 0.0; Vel.Z = 0.0; }
		}
		template <typename TIn>
		void Fill(TIn& In)
		{
			In.bAttackPressed = Keys.bAttack;
			In.bAttackHeld = bHeld;
			In.bDashPressed = Keys.bDash;
			In.bJumpPressed = Keys.bJump;
			In.MoveDir = MoveDir;
			In.bGrounded = bGrounded;
			In.Position = Pos;
			In.Velocity = Vel;
			In.AimYawDeg = AimDeg;
		}
		template <typename TWorld>
		static double SumOf(const TWorld& World)
		{
			double Sum = 0.0;
			for (const auto& L : World.Log) { Sum += L.Hit.Damage; }
			return Sum;
		}
		template <typename TWorld>
		static std::map<std::string, double> TagsOf(const TWorld& World)
		{
			std::map<std::string, double> Out;
			for (const auto& L : World.Log) { Out[std::string(*L.Hit.Tag)] += L.Hit.Damage; }
			return Out;
		}
		template <typename TWorld>
		static void SplitOf(const TWorld& World, double& OutMelee, double& OutSkill)
		{
			for (const auto& L : World.Log) { (L.Hit.bSkill ? OutSkill : OutMelee) += L.Hit.Damage; }
		}
		template <typename TWorld>
		static TArray<FBlowHit> BlowsOf(const TWorld& World)
		{
			TArray<FBlowHit> Out;
			for (const auto& L : World.Log)
			{
				if (L.Hit.Blow != 0) { Out.Add(FBlowHit{L.Hit.Blow, L.Target}); }
			}
			return Out;
		}
		static FBSHeroIncomingHit Blow(const FVector& At, float Damage)
		{
			FBSHeroIncomingHit H;
			H.Damage = Damage;
			H.Knockback = 0.f;
			H.From = At + FVector(1, 0, 0);
			H.HeroPosition = At;
			H.bInterrupts = true;
			H.SourceId = 1;
			return H;
		}
	};

	class FFantassin : public FHero
	{
	public:
		FBSHeroCombat Combat;
		FBSFantassinKit Kit;
		FBSFakeHeroWorld World;
		TSet<uint64> Struck;

		explicit FFantassin(bool bInTuned) : FHero("fantassin", bInTuned)
		{
			FBSCombatConfig C = BSCombatTestUtil::FantassinConfig();
			const FBSFlatJson& Hero = File("heroes/fantassin.json", bTuned);
			const FBSFlatJson& Controller = File("hero_controller.json", bTuned);
			for (int32 I = 0; I < 3; ++I) { C.ComboDamage[I] = Hero.NumberOr(FString("attack.combo_damage.") + std::to_string(I).c_str(), 0.f); }
			C.HitstopHitMs = Feedback.IntOr("hitstop_ms.hit", 0);
			C.HitstopHeavyMs = Feedback.IntOr("hitstop_ms.heavy", 0);
			C.HitstopCritMs = Feedback.IntOr("hitstop_ms.crit", 0);
			C.HitstopHeavyCritMs = Feedback.IntOr("hitstop_ms.heavy_crit", C.HitstopCritMs);
			C.HitstopFinisherMs = Feedback.IntOr("hitstop_ms.finisher", 0);
			C.HitstopTemperMs = Feedback.IntOr("hitstop_ms.temper", C.HitstopFinisherMs);
			C.Reflex.Read([&](const TCHAR* Path, float D) { return Controller.NumberOr(Path, D); }, [&](const TCHAR* Path, float D) { return Hero.NumberOr(Path, D); });
			Combat.Configure(C);
			static const auto Read = [](bool bT)
			{
				FBSFantassinConfig Out;
				TArray<FString> Errors;
				FBSFantassinConfig::Load(File("heroes/fantassin.json", bT), File("feedback.json", bT), File("loot_items.json", bT), Out, Errors);
				return Out;
			};
			static const FBSFantassinConfig Before = Read(false), After = Read(true);
			Kit.Configure(bTuned ? After : Before);
		}
		virtual FBSHeroReflex& Reflex() override { return Combat.GetReflex(); }
		virtual bool IsAttacking() const override { return Combat.IsAttacking(); }
		virtual bool IsDashing() const override { return Combat.IsDashing(); }
		virtual bool IsLunging() const override { return Combat.IsLunging(); }
		virtual bool IsInvulnerable() const override { return Combat.IsInvulnerable(); }
		virtual bool IsStaggered() const override { return Combat.IsStaggered(); }
		virtual bool IsFinisher() const override { return Combat.IsFinisher(); }
		virtual bool SkillSpent() const override { return bThrown; }
		virtual bool UltStarted() const override { return Combat.IsUltimateWindingUp(); }
		virtual void FillUlt() override { Kit.GetGauge().SetCharge(Kit.GetConfig().ChargeMax); }
		virtual int32 DashCooldown() const override { return Combat.GetDash().CooldownTicksLeft; }
		virtual int32 Combo() const override { return Combat.ComboStep(); }
		virtual bool Hurt(float Damage) override { return Combat.ReceiveHit(Blow(Pos, Damage)).Taken > 0; }
		virtual uint64 AddTarget(const FVector& At, float Radius) override { const uint64 T = World.AddTarget(At, 1e9f); World.Find(T)->Radius = Radius; return T; }
		virtual void MoveTarget(uint64 Target, double X) override { World.Find(Target)->Feet.X = X; }
		virtual void PlaceTarget(uint64 Target, const FVector& Feet) override { World.Find(Target)->Feet = Feet; }
		virtual double Dealt() const override { return SumOf(World); }
		virtual void Collect(int32& From, std::map<uint64, double>& Into) const override { for (; From < World.Log.Num(); ++From) { Into[World.Log[From].Target] += World.Log[From].Hit.Damage; } }
		virtual void Split(double& OutMelee, double& OutSkill) const override { SplitOf(World, OutMelee, OutSkill); }
		virtual std::map<std::string, double> ByTag() const override { return TagsOf(World); }
		virtual int32 HitsTagged(const char* Tag) const override { return World.CountTag(Tag); }
		virtual TArray<FBlowHit> Blows() const override { return BlowsOf(World); }

	protected:
		bool bThrown = false;

		virtual void Advance() override
		{
			FBSCombatTickInput In;
			Fill(In);
			In.StepRoomM = Room(World);
			const FVector From = Pos;
			Kit.PreTick(Pos, Combat, World);
			Combat.BeginTick(In);
			Kit.Act(In, Keys.bSkill, Keys.bUlt, Combat, World);
			Combat.EndTick(In);
			for (const FBSCombatEventData& E : Combat.GetEvents()) { Strike(E, From); }
			Kit.TickBlades(Pos, Combat, World);
			for (const FBSFantassinEventData& E : Kit.GetEvents()) { bThrown |= E.Type == EBSFantassinEvent::BladeThrow; }
			Kit.ClearEvents();
			Move(Combat.GetMove().Velocity, Combat.GetMove().bOverrideZ);
		}
		void Strike(const FBSCombatEventData& E, const FVector& From)
		{
			if (E.Type == EBSCombatEvent::SwingStart || E.Type == EBSCombatEvent::LungeStart) { Struck.Reset(); }
			const bool bSwing = E.Type == EBSCombatEvent::SwingActive;
			if (!bSwing && E.Type != EBSCombatEvent::LungeSweep) { return; }
			const FBSHitSpec Spec = Combat.CurrentHit();
			TArray<uint64> Now;
			for (const auto& T : World.Targets)
			{
				const bool bTouch = bSwing
					? (E.bDisc ? BSHitGeometry::DiscHits(From, E.Reach, 2.4f, T.Feet, T.Radius, T.Height)
						: BSHitGeometry::WedgeHits(From, E.Dir, E.Reach, E.HalfAngleDeg, -0.4f, 2.2f, T.Feet, T.Radius, T.Height))
					: BSHitGeometry::SweepHits(E.From, E.To, E.Reach, T.Feet, T.Radius, T.Height);
				if (!bTouch || Struck.Contains(T.Id)) { continue; }
				Struck.Add(T.Id);
				Now.Add(T.Id);
				FBSKitHit Hit;
				Hit.Damage = Spec.Damage * Combat.EmpoweredDamageFactor();
				Hit.Blow = Spec.Blow;
				Hit.Tag = Spec.Tag == EBSHitTag::Finisher ? TEXT("finisher") : bSwing ? TEXT("combo") : TEXT("dash");
				World.ApplyHit(T.Id, Hit);
			}
			if (Now.Num() > 0)
			{
				Freezes.Add(Combat.ReportHits(bSwing ? EBSHitSource::Swing : EBSHitSource::Lunge, Now.Num(), false).HitstopMs);
				for (const uint64 T : Now) { Kit.OnMeleeLanded(T, Spec.Tag, Combat, World); }
			}
		}
	};

	/** Trois héros du roster : même corps, donc mêmes lectures. */
	template <typename TKit, typename TWorld>
	class TRoster : public FHero
	{
	public:
		TKit Kit;
		TWorld World;

		using FHero::FHero;
		virtual FBSHeroReflex& Reflex() override { return Kit.GetBody().Reflex; }
		virtual bool IsAttacking() const override { return Kit.IsAttacking(); }
		virtual bool IsDashing() const override { return Kit.GetBody().IsDashing(); }
		virtual bool IsStaggered() const override { return Kit.GetBody().IsStaggered(); }
		virtual bool SkillSpent() const override { return Kit.GetBody().SkillCooldownRatio() > 0.f; }
		virtual int32 DashCooldown() const override { return Kit.GetBody().GetDash().CooldownTicksLeft; }
		virtual void FillUlt() override { Kit.GetGauge().SetCharge(100000.f); }
		virtual bool Hurt(float Damage) override { return Kit.ReceiveHit(Blow(Pos, Damage)).Taken > 0; }
		virtual uint64 AddTarget(const FVector& At, float Radius) override { const uint64 T = World.AddTarget(At, 1e9f); World.Find(T)->Radius = Radius; return T; }
		virtual void MoveTarget(uint64 Target, double X) override { World.Find(Target)->Feet.X = X; }
		virtual void PlaceTarget(uint64 Target, const FVector& Feet) override { World.Find(Target)->Feet = Feet; }
		virtual double Dealt() const override { return SumOf(World); }
		virtual void Collect(int32& From, std::map<uint64, double>& Into) const override { for (; From < World.Log.Num(); ++From) { Into[World.Log[From].Target] += World.Log[From].Hit.Damage; } }
		virtual void Split(double& OutMelee, double& OutSkill) const override { SplitOf(World, OutMelee, OutSkill); }
		virtual std::map<std::string, double> ByTag() const override { return TagsOf(World); }
		virtual int32 HitsTagged(const char* Tag) const override { return World.CountTag(Tag); }
		virtual TArray<FBlowHit> Blows() const override { return BlowsOf(World); }
	};

	class FDemain9 : public TRoster<FBSDemain9Kit, FBSFakeHeroWorld>
	{
	public:
		explicit FDemain9(bool bInTuned) : TRoster("demain_9", bInTuned)
		{
			static const auto Read = [](bool bT)
			{
				std::pair<FBSDemain9Config, FBSHeroStats> Out;
				TArray<FString> Errors;
				Out.second.LoadCatalog(File("stats.json", bT));
				FBSDemain9Config::Load(File("heroes/demain_9.json", bT), File("hero_controller.json", bT), File("feedback.json", bT), File("loot_items.json", bT), Out.first, Errors);
				return Out;
			};
			static const auto Before = Read(false), After = Read(true);
			Kit.Stats = (bTuned ? After : Before).second;
			Kit.Configure((bTuned ? After : Before).first);
		}
		virtual bool IsLunging() const override { return Kit.IsLunging(); }
		virtual bool IsInvulnerable() const override { return Kit.IsInvulnerable(); }
		virtual bool IsFinisher() const override { return Kit.IsFinisher(); }
		virtual bool UltStarted() const override { return Kit.IsUltimateWindup(); }
		virtual int32 Combo() const override { return Kit.ComboStep(); }
		virtual bool ShouldWaitSkill() const override { return Kit.HasRecast() && Kit.GetConfig().SweetFrom > 0.f && !Kit.IsEchoRipe(); }

	protected:
		virtual void Advance() override
		{
			FBSDemain9Input In;
			Fill(In);
			In.bSkillPressed = Keys.bSkill;
			In.bUltimatePressed = Keys.bUlt;
			In.StepRoomM = Room(World);
			World.bHeroWalks = bWalks;
			World.HeroAt = Pos;
			Kit.Tick(In, World);
			if (bWalks) { Pos = World.HeroAt; }
			if (Kit.GetFeedback().HitstopMs > 0) { Freezes.Add(Kit.GetFeedback().HitstopMs); }
			const FBSDemain9Move& M = Kit.GetMove();
			if (M.bTeleport) { Pos = M.TeleportTo; }
			Move(M.Velocity, M.bOverrideZ);
		}
	};

	class FSevere : public TRoster<FBSSevereKit, FBSFakeHeroWorld>
	{
	public:
		explicit FSevere(bool bInTuned) : TRoster("severe", bInTuned)
		{
			static const auto Read = [](bool bT)
			{
				std::pair<FBSSevereConfig, FBSHeroStats> Out;
				TArray<FString> Errors;
				Out.second.LoadCatalog(File("stats.json", bT));
				FBSSevereConfig::Load(File("heroes/severe.json", bT), File("hero_controller.json", bT), File("feedback.json", bT), File("stats.json", bT), File("loot_items.json", bT), Out.first, Errors);
				return Out;
			};
			static const auto Before = Read(false), After = Read(true);
			Kit.Configure((bTuned ? After : Before).first, (bTuned ? After : Before).second);
		}
		virtual bool IsLunging() const override { return Kit.IsLunging(); }
		virtual bool IsInvulnerable() const override { return Kit.IsInvulnerable(); }
		virtual bool IsFinisher() const override { return Kit.IsAttacking() && Kit.ComboStep() == 2; }
		virtual bool UltStarted() const override { return Kit.IsUltimateWindup(); }
		virtual int32 Combo() const override { return Kit.ComboStep(); }

	protected:
		virtual void Advance() override
		{
			FBSSevereTickInput In;
			Fill(In);
			In.bSkillPressed = Keys.bSkill;
			In.bUltimatePressed = Keys.bUlt;
			Kit.Tick(In, World);
			for (const FBSSevereEventData& E : Kit.GetEvents())
			{
				if (E.Type == EBSSevereEvent::Feel) { Freezes.Add(Feedback.IntOr(FString("hitstop_ms.") + E.Name, 0)); }
			}
			Kit.ClearEvents();
			Move(Kit.GetMove().Velocity, true);
		}
	};

	class FBreche : public TRoster<FBSBrecheKit, TBSFakeHeroWorld<IBSBrecheWorld>>
	{
	public:
		explicit FBreche(bool bInTuned) : TRoster("breche", bInTuned)
		{
			static const auto Read = [](bool bT)
			{
				FBSBrecheConfig Out;
				TArray<FString> Errors;
				FBSBrecheConfig::Parse(File("heroes/breche.json", bT), File("hero_controller.json", bT), File("feedback.json", bT), File("loot_items.json", bT), Out, Errors);
				return Out;
			};
			static const FBSBrecheConfig Before = Read(false), After = Read(true);
			Kit.Configure(bTuned ? After : Before, File("stats.json", bTuned), &World);
		}
		virtual bool IsLunging() const override { return false; } // sa ruée est un bélier : pas de percée
		virtual bool IsInvulnerable() const override { return Kit.GetBody().IsInvulnerable(); }
		virtual bool IsFinisher() const override { return Kit.IsAttacking() && Kit.ComboStep() == 2; }
		virtual bool UltStarted() const override { return Kit.IsCastingUltimate(); }
		virtual int32 Combo() const override { return Kit.ComboStep(); }

	protected:
		virtual void Advance() override
		{
			FBSBrecheTickInput In;
			Fill(In);
			In.bSkillPressed = Keys.bSkill;
			In.bUltimatePressed = Keys.bUlt;
			In.StepRoomM = Room(World);
			Kit.Tick(In);
			if (Kit.GetFeedback().HitstopMs > 0) { Freezes.Add(Kit.GetFeedback().HitstopMs); }
			Move(Kit.GetMove().Velocity, Kit.GetMove().bOverrideZ);
		}
	};

	constexpr int32 HeroCount = 4;
	/** 0 Fantassin, 1 Sévère, 2 Demain-9, 3 Brèche. */
	inline std::unique_ptr<FHero> Make(int32 Which, bool bTuned)
	{
		switch (Which)
		{
		case 0: return std::make_unique<FFantassin>(bTuned);
		case 1: return std::make_unique<FSevere>(bTuned);
		case 2: return std::make_unique<FDemain9>(bTuned);
		default: return std::make_unique<FBreche>(bTuned);
		}
	}
}
