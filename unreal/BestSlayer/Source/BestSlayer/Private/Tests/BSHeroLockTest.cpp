#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS)

#include "BSTunedJsonFixture.h"
#include "Hero/Control/BSHeroLock.h"

#include <cstdio>

// Verrouillage de cible (G10) : prise, changement, perte, suite, et mouvement du regard à 30, 60 et 144 images/s.

namespace
{
	FBSHeroLockConfig LockRules(int32* OutErrors = nullptr)
	{
		FBSFlatJson Json;
		for (const auto& E : BSTunedJsonFixture::Files().at("hero_controller.json"))
		{
			if (!E.Text) { Json.AddNumber(FString(E.Key), E.Number); }
		}
		FBSHeroLockConfig C;
		TArray<FString> Errors;
		C.Load(Json, Errors);
		if (OutErrors) { *OutErrors = Errors.Num(); }
		return C;
	}

	FBSLockFoe LockFoe(int32 Id, float YawDeg, float AwayM, float UpM = 1.f)
	{
		FBSLockFoe F;
		F.Id = Id;
		const float A = FMath::DegreesToRadians(YawDeg);
		F.At = FVector(FMath::Cos(A) * AwayM * 100.f, FMath::Sin(A) * AwayM * 100.f, UpM * 100.f);
		return F;
	}

	/** Une manette, un regard et des cibles : fait passer le temps comme le contrôleur. */
	struct FLockScene
	{
		FBSHeroLockConfig C = LockRules();
		FBSHeroLock Lock;
		FBSLockView View;
		FBSLockHands Hands;
		TArray<FBSLockFoe> Foes;
		int32 Mode = 0;
		bool bNext = true;
		float Fastest = 0.f;
		float FastestTilt = 0.f;
		FBSHeroLock::EEvent Last = FBSHeroLock::EEvent::None;

		FLockScene()
		{
			View.Pivot = FVector(0.0, 0.0, 160.0);
			View.PitchDeg = -10.f;
			View.ShoulderCm = 110.f;
		}
		FBSHeroLock::EEvent Tick(float Dt)
		{
			Last = Lock.Step(C, Mode, bNext, Hands, View, Foes, Dt);
			// Sans prise, la souris tourne la caméra comme d'habitude
			if (!Lock.IsOn()) { View.YawDeg += static_cast<float>(Hands.Mouse.X); }
			if (Lock.IsTurning())
			{
				Fastest = FMath::Max(Fastest, static_cast<float>(FMath::Abs(FMath::UnwindDegrees(Lock.GetYaw() - View.YawDeg))) / Dt);
				FastestTilt = FMath::Max(FastestTilt, FMath::Abs(Lock.GetPitch() - View.PitchDeg) / Dt);
				View.YawDeg = Lock.GetYaw();
				View.PitchDeg = Lock.GetPitch();
			}
			Hands.bPressed = false;
			Hands.Step = 0;
			Hands.Mouse = FVector2D::ZeroVector;
			return Last;
		}
		FBSHeroLock::EEvent Press(float Dt = 1.f / 60.f)
		{
			Hands.bPressed = Hands.bHeld = true;
			return Tick(Dt);
		}
		void Wait(float Seconds, int32 Fps = 60) { for (int32 I = 0; I < FMath::RoundToInt(Seconds * Fps); ++I) { Tick(1.f / Fps); } }
		/** Écart (degrés) entre le centre de l'image et la cible, vu de l'attache décalée à l'épaule. */
		float Miss(int32 I) const
		{
			float Y = 0.f, P = 0.f;
			FBSHeroLock::LookAt(C, View, Foes[I], Y, P);
			return static_cast<float>(FMath::Abs(FMath::UnwindDegrees(Y - View.YawDeg)));
		}
	};
	using ELock = FBSHeroLock::EEvent;
}

BS_TEST(FBSHeroLockTakeTest, "BestSlayer.Camera.Cible.Prise")
{
	int32 Errors = -1;
	BS_TRUE("réglages complets", LockRules(&Errors).bOn && Errors == 0);
	FLockScene S;
	BS_TRUE("personne : pas de prise", S.Press() == ELock::Homing && !S.Lock.IsOn());
	S.Foes = {LockFoe(1, 30.f, 5.f), LockFoe(2, 4.f, 14.f), LockFoe(3, 170.f, 2.f)};
	S.Wait(1.f);
	BS_TRUE("jamais imposé : sans appui, aucune prise", !S.Lock.IsOn());
	S.Press();
	BS_EQ("celle qu'on regarde, pas la plus proche dans le dos", S.Lock.GetTarget(), 2);
	S.Press();
	BS_TRUE("second appui : lâchée", S.Last == ELock::Lost && !S.Lock.IsOn());
	S.Foes[1].bSeen = false;
	S.Press();
	BS_EQ("pas à travers un mur", S.Lock.GetTarget(), 1);
	S.Lock.Release();
	S.Foes = {LockFoe(1, 0.f, 40.f)};
	BS_TRUE("trop loin", S.Press() == ELock::Homing && !S.Lock.IsOn());
	// Boss au milieu de ses renforts : un peu plus de l'axe, il gagne
	S.Foes = {LockFoe(1, 3.f, 8.f), LockFoe(2, 8.f, 8.f)};
	S.Foes[1].bBig = true;
	S.Press();
	BS_EQ("le boss d'abord", S.Lock.GetTarget(), 2);
	S.Lock.Release();
	S.Mode = 2;
	S.Press();
	BS_TRUE("option : jamais", !S.Lock.IsOn());
	S.Mode = 1;
	S.Press();
	S.Wait(0.5f);
	BS_TRUE("option tenir : tenue", S.Lock.IsOn());
	S.Hands.bHeld = false;
	S.Tick(1.f / 60.f);
	BS_TRUE("option tenir : relâchée", !S.Lock.IsOn());
	FBSHeroLockConfig Godot;
	S.C = Godot;
	S.Mode = 0;
	S.Press();
	BS_TRUE("sans la clé des données : aucun verrouillage", !S.Lock.IsOn());
	BS_PASS;
}

BS_TEST(FBSHeroLockSwitchTest, "BestSlayer.Camera.Cible.Changer")
{
	const auto Start = []()
	{
		FLockScene S;
		S.Foes = {LockFoe(1, -30.f, 8.f), LockFoe(2, 0.f, 8.f), LockFoe(3, 25.f, 8.f), LockFoe(4, 50.f, 8.f)};
		S.Press();
		S.Wait(0.6f);
		return S;
	};
	FLockScene S = Start();
	BS_EQ("au centre", S.Lock.GetTarget(), 2);
	S.Hands.Step = 1;
	S.Tick(1.f / 60.f);
	BS_EQ("molette : la voisine de droite, pas la suivante encore", S.Lock.GetTarget(), 3);
	S.Wait(0.5f);
	S.Hands.Step = -1;
	S.Tick(1.f / 60.f);
	BS_EQ("et retour", S.Lock.GetTarget(), 2);
	for (const int32 Fps : {30, 60, 144})
	{
		// Un coup de stick : une seule cible, même tenu un tiers de seconde ; puis un autre
		S = Start();
		S.Hands.Stick = FVector2D(1.0, 0.0);
		S.Wait(0.33f, Fps);
		BS_EQ("un coup de stick, une cible", S.Lock.GetTarget(), 3);
		S.Hands.Stick = FVector2D::ZeroVector;
		S.Wait(0.2f, Fps);
		S.Hands.Stick = FVector2D(1.0, 0.0);
		S.Tick(1.f / Fps);
		BS_EQ("un second", S.Lock.GetTarget(), 4);
		// Un coup de souris de 15° en 0,1 s ; une main qui tremble ne change rien
		S = Start();
		const int32 Frames = FMath::Max(FMath::RoundToInt(0.1f * Fps), 1);
		for (int32 I = 0; I < Frames; ++I) { S.Hands.Mouse.X = -15.0 / Frames; S.Tick(1.f / Fps); }
		BS_EQ("un coup de souris à gauche", S.Lock.GetTarget(), 1);
		S = Start();
		for (int32 I = 0; I < 2 * Fps; ++I) { S.Hands.Mouse.X = 20.0 / Fps * ((I * 4 / Fps) % 2 == 0 ? 1.0 : -1.0); S.Tick(1.f / Fps); }
		BS_EQ("petits gestes sans effet", S.Lock.GetTarget(), 2);
	}
	// Seul face à elle : insister rend la caméra
	S = Start();
	S.Foes = {LockFoe(2, 0.f, 8.f)};
	S.Hands.Stick = FVector2D(1.0, 0.0);
	S.Wait(1.f);
	BS_TRUE("stick tenu : lâchée", !S.Lock.IsOn());
	BS_PASS;
}

BS_TEST(FBSHeroLockFlickTest, "BestSlayer.Camera.Cible.Gestes")
{
	for (const int32 Fps : {30, 60, 144})
	{
		const float Dt = 1.f / Fps;
		const auto Flick = [Fps, Dt](FLockScene& S, float Deg, float Seconds)
		{
			const int32 Frames = FMath::Max(FMath::RoundToInt(Seconds * Fps), 1);
			for (int32 I = 0; I < Frames; ++I)
			{
				// Départ et fin plus doux que le milieu, comme une vraie main
				const float A = static_cast<float>(I) / Frames, B = static_cast<float>(I + 1) / Frames;
				S.Hands.Mouse.X = static_cast<double>(Deg * (B * B * (3.f - 2.f * B) - A * A * (3.f - 2.f * A)));
				S.Tick(Dt);
			}
		};
		for (const float Deg : {30.f, 45.f, 60.f, 75.f, 90.f})
		{
			for (const float Seconds : {0.08f, 0.12f, 0.18f, 0.25f, 0.4f})
			{
				FLockScene One;
				One.Foes = {LockFoe(1, 0.f, 8.f)};
				One.Press(Dt);
				One.Wait(0.4f, Fps);
				Flick(One, Deg, Seconds);
				One.Wait(0.3f, Fps);
				BS_TRUE("une seule cible : un geste, même grand, ne la lâche pas", One.Lock.GetTarget() == 1);
				Flick(One, -Deg, Seconds);
				One.Wait(0.3f, Fps);
				BS_TRUE("ni un aller et retour", One.Lock.GetTarget() == 1);
				One.Wait(1.f, Fps);
				Flick(One, Deg, Seconds);
				One.Wait(0.2f, Fps);
				Flick(One, Deg, Seconds);
				BS_TRUE("deux grands gestes de suite du même côté : lâchée", !One.Lock.IsOn() || Deg < 40.f || (Deg < 60.f && Seconds > 0.3f));

				FLockScene Many;
				Many.Foes = {LockFoe(1, 0.f, 8.f), LockFoe(2, 20.f, 8.f), LockFoe(3, 40.f, 8.f), LockFoe(4, 60.f, 8.f), LockFoe(5, -20.f, 8.f)};
				Many.Press(Dt);
				Many.Wait(0.4f, Fps);
				Flick(Many, Deg, Seconds);
				Many.Wait(0.6f, Fps);
				BS_EQ("cinq cibles : la voisine, une seule, et gardée", Many.Lock.GetTarget(), 2);
				Flick(Many, -Deg, Seconds);
				Many.Wait(0.4f, Fps);
				BS_EQ("puis retour", Many.Lock.GetTarget(), 1);
			}
		}
		// La main change de cible, se repose un instant, puis revient au milieu du tapis : ce retour ne demande rien
		for (const float Pause : {0.f, 0.06f, 0.1f, 0.15f, 0.25f, 0.4f})
		{
			for (const float Seconds : {0.15f, 0.3f, 0.6f})
			{
				FLockScene S;
				S.Foes = {LockFoe(1, -25.f, 8.f), LockFoe(2, 0.f, 8.f), LockFoe(3, 25.f, 8.f)};
				S.Press(Dt);
				S.Wait(0.8f, Fps);
				Flick(S, 40.f, 0.12f);
				S.Wait(Pause, Fps);
				Flick(S, -35.f, Seconds);
				S.Wait(0.2f, Fps);
				BS_EQ("retour de la main : la cible choisie reste", S.Lock.GetTarget(), 3);
				Flick(S, -30.f, 0.12f);
				S.Wait(0.2f, Fps);
				BS_EQ("le geste suivant, lui, compte", S.Lock.GetTarget(), 2);
			}
		}
		// Deux gestes du même côté, main relevée du tapis entre les deux
		for (const float Pause : {0.12f, 0.2f, 0.3f})
		{
			FLockScene S;
			S.Foes = {LockFoe(1, 0.f, 8.f), LockFoe(2, 20.f, 8.f), LockFoe(3, 40.f, 8.f)};
			S.Press(Dt);
			S.Wait(0.8f, Fps);
			Flick(S, 30.f, 0.1f);
			S.Wait(Pause, Fps);
			Flick(S, 30.f, 0.1f);
			S.Wait(0.2f, Fps);
			BS_EQ("deux gestes du même côté : deux cibles plus loin", S.Lock.GetTarget(), 3);
		}
		for (const float DegS : {90.f, 180.f, 300.f})
		{
			// La main tournait déjà à l'appui, et continue une demi-seconde
			FLockScene S;
			S.Foes = {LockFoe(1, 10.f, 8.f), LockFoe(2, 35.f, 8.f)};
			S.Press(Dt);
			const int32 First = S.Lock.GetTarget();
			for (int32 I = 0; I < Fps / 2; ++I) { S.Hands.Mouse.X = static_cast<double>(DegS * Dt); S.Tick(Dt); }
			BS_EQ("appui en pleine rotation : la prise tient", S.Lock.GetTarget(), First);
			FLockScene P;
			P.Foes = {LockFoe(1, 10.f, 8.f)};
			P.Hands.Stick = FVector2D(1.0, 0.0);
			P.Press(Dt);
			P.Wait(3.f, Fps);
			BS_EQ("stick déjà tenu à l'appui : la prise tient", P.Lock.GetTarget(), 1);
			P.Hands.Stick = FVector2D::ZeroVector;
			P.Wait(0.1f, Fps);
			P.Hands.Stick = FVector2D(1.0, 0.0);
			P.Wait(0.5f, Fps);
			BS_TRUE("nouvelle poussée courte : elle tient encore", P.Lock.IsOn());
			P.Wait(0.3f, Fps);
			BS_TRUE("nouvelle poussée tenue : lâchée", !P.Lock.IsOn());
		}
	}
	BS_PASS;
}

BS_TEST(FBSHeroLockHomeTest, "BestSlayer.Camera.Cible.Recentrer")
{
	float Mid[3] = {};
	int32 Which = 0;
	for (const int32 Fps : {30, 60, 144})
	{
		const float Dt = 1.f / Fps;
		FLockScene S;
		S.View.YawDeg = 150.f;
		S.View.PitchDeg = -35.f;
		S.View.FacingDeg = -170.f;
		BS_TRUE("sans cible : la caméra part derrière le héros", S.Press(Dt) == ELock::Homing && S.Lock.IsHoming());
		S.Wait(0.2f, Fps);
		Mid[Which++] = S.View.YawDeg;
		S.Wait(1.2f, Fps);
		BS_TRUE("arrivée, par le plus court, puis rendue", FMath::Abs(FMath::UnwindDegrees(S.View.YawDeg + 170.0)) < 0.5 && FMath::Abs(S.View.PitchDeg + 10.f) < 0.5f && !S.Lock.IsTurning());
		BS_TRUE("vitesse bornée", S.Fastest <= S.C.HomeDegS + 0.5f);
		FLockScene Calm;
		Calm.View.bCalm = true;
		Calm.View.FacingDeg = 179.f;
		Calm.Press(Dt);
		Calm.Wait(1.f, Fps);
		BS_TRUE("animations réduites : plus lent", Calm.Fastest <= Calm.C.CalmDegS + 0.5f);
		FLockScene Hand;
		Hand.View.FacingDeg = 120.f;
		Hand.Press(Dt);
		Hand.Wait(0.1f, Fps);
		Hand.Hands.Mouse.X = -200.0 * static_cast<double>(Dt);
		Hand.Tick(Dt);
		const float Where = Hand.View.YawDeg;
		Hand.Wait(0.5f, Fps);
		BS_TRUE("la main reprend la caméra", !Hand.Lock.IsTurning() && Hand.View.YawDeg == Where);
	}
	BS_TRUE("même mouvement à toute cadence", FMath::Abs(FMath::UnwindDegrees(Mid[0] - Mid[2])) < 4.0);
	BS_PASS;
}

BS_TEST(FBSHeroLockLoseTest, "BestSlayer.Camera.Cible.PerdreEtSuivre")
{
	for (const int32 Fps : {30, 60, 144})
	{
		FLockScene S;
		S.Foes = {LockFoe(1, 0.f, 10.f), LockFoe(2, 40.f, 6.f)};
		S.Press(1.f / Fps);
		S.Wait(0.4f, Fps);
		S.Foes[0].bSeen = false;
		S.Wait(0.9f, Fps);
		BS_TRUE("pilier : elle tient encore, la prise se desserre", S.Lock.GetTarget() == 1 && S.Lock.GetGrip() < 0.4f);
		S.Foes[0].bSeen = true;
		S.Wait(0.3f, Fps);
		BS_TRUE("revue : reprise ferme", S.Lock.GetTarget() == 1 && S.Lock.GetGrip() > 0.9f);
		S.Foes[0].bSeen = false;
		S.Wait(1.3f, Fps);
		BS_TRUE("mur : lâchée", !S.Lock.IsOn());
		S.Foes[0].bSeen = true;
		S.Press(1.f / Fps);
		S.Foes[0] = LockFoe(1, 0.f, 29.f);
		S.Wait(0.2f, Fps);
		BS_TRUE("un peu plus loin que la prise : gardée", S.Lock.IsOn());
		S.Foes[0] = LockFoe(1, 0.f, 31.f);
		S.Tick(1.f / Fps);
		BS_TRUE("trop loin : lâchée", !S.Lock.IsOn());
		// Mort : le regard attend, puis la suivante
		S.Foes = {LockFoe(1, 0.f, 10.f), LockFoe(2, 40.f, 6.f), LockFoe(3, 178.f, 3.f)};
		S.View.YawDeg = 0.f;
		S.Press(1.f / Fps);
		S.Wait(0.4f, Fps);
		S.Foes = {LockFoe(2, 40.f, 6.f), LockFoe(3, 178.f, 3.f)};
		const float Before = S.View.YawDeg;
		S.Wait(0.2f, Fps);
		BS_NEAR("la mort se regarde", S.View.YawDeg, Before, 1e-4);
		S.Wait(0.2f, Fps);
		BS_EQ("puis la suivante, devant", S.Lock.GetTarget(), 2);
		S.Foes = {LockFoe(3, 178.f, 3.f)};
		S.Wait(0.6f, Fps);
		BS_TRUE("personne devant : jamais de demi-tour", !S.Lock.IsOn() && !S.Lock.IsWaiting());
		S.bNext = false;
		S.Foes = {LockFoe(1, 0.f, 10.f), LockFoe(2, 20.f, 6.f)};
		S.View.YawDeg = 0.f;
		S.Press(1.f / Fps);
		S.Foes = {LockFoe(2, 20.f, 6.f)};
		S.Wait(1.f, Fps);
		BS_TRUE("option coupée : la mort libère", !S.Lock.IsOn());
	}
	BS_PASS;
}

BS_TEST(FBSHeroLockMotionTest, "BestSlayer.Camera.Cible.MouvementDuRegard")
{
	float Ends[3][4] = {};
	int32 Which = 0;
	for (const int32 Fps : {30, 60, 144})
	{
		const float Dt = 1.f / Fps;
		// Prise à 45° : rejointe vite, sans dépasser
		FLockScene S;
		S.Foes = {LockFoe(1, 45.f, 9.f)};
		S.Press(Dt);
		float Reach = 0.f;
		float Over = 0.f;
		float WantYaw = 0.f, WantPitch = 0.f;
		FBSHeroLock::LookAt(S.C, S.View, S.Foes[0], WantYaw, WantPitch);
		for (int32 I = 1; I <= Fps; ++I)
		{
			S.Tick(Dt);
			if (I == FMath::RoundToInt(0.2f * Fps)) { Ends[Which][0] = S.View.YawDeg; }
			if (Reach == 0.f && S.Miss(0) < 4.5f) { Reach = I * Dt; }
			Over = FMath::Max(Over, S.View.YawDeg - WantYaw);
		}
		BS_TRUE("90 % du chemin en moins de 0,55 s", Reach > 0.f && Reach < 0.55f);
		BS_TRUE("aucun dépassement", Over < 0.05f);
		BS_TRUE("vitesse bornée", S.Fastest <= S.C.MaxDegS + 0.5f && S.FastestTilt <= S.C.MaxDegS * 0.5f + 0.5f);
		BS_TRUE("au centre à la fin", S.Miss(0) < 0.2f);
		const float Still = S.View.YawDeg;
		S.Wait(1.f, Fps);
		BS_NEAR("cible immobile : regard immobile", S.View.YawDeg, Still, 0.06);

		// Elle tourne autour du héros à 60 deg/s : toujours à l'image, regard sans à-coups
		float Slip = 0.f, Jerk = 0.f, LastRate = 0.f;
		for (int32 I = 0; I < 3 * Fps; ++I)
		{
			S.Foes[0] = LockFoe(1, 45.f + 60.f * static_cast<float>(I) * Dt, 4.f);
			const float Was = S.View.YawDeg;
			S.Tick(Dt);
			const float Rate = static_cast<float>(FMath::UnwindDegrees(S.View.YawDeg - Was)) / Dt;
			if (I > Fps)
			{
				Slip = FMath::Max(Slip, S.Miss(0));
				Jerk = FMath::Max(Jerk, FMath::Abs(Rate - LastRate));
			}
			LastRate = Rate;
		}
		Ends[Which][1] = S.View.YawDeg;
		BS_TRUE("cible qui tourne : gardée près du centre", Slip < 14.f);
		BS_TRUE("sans à-coups", Jerk < 6.f);

		// Dash à travers elle : le regard fait demi-tour, moins vite de près
		FLockScene D;
		D.Foes = {LockFoe(1, 0.f, 1.2f)};
		D.Press(Dt);
		D.Wait(0.5f, Fps);
		D.Fastest = 0.f;
		D.Foes[0] = LockFoe(1, 180.f, 1.2f);
		D.Wait(0.3f, Fps);
		Ends[Which][2] = FMath::Abs(D.View.YawDeg);
		D.Wait(1.8f, Fps);
		BS_TRUE("demi-tour freiné à bout portant", D.Fastest <= D.C.MaxDegS * 0.6f && D.Miss(0) < 1.f);

		// Mouvements réduits, puis joueur adverse : plus lent
		FLockScene Calm;
		Calm.View.bCalm = true;
		Calm.Foes = {LockFoe(1, 45.f, 9.f)};
		Calm.Press(Dt);
		Calm.Wait(1.f, Fps);
		BS_TRUE("animations réduites : regard plus lent", Calm.Fastest <= Calm.C.CalmDegS + 0.5f);
		FLockScene Duel;
		Duel.Foes = {LockFoe(1, 45.f, 9.f)};
		Duel.Foes[0].bRival = true;
		Duel.Press(Dt);
		Duel.Wait(1.f, Fps);
		BS_TRUE("contre un joueur : regard plus lent", Duel.Fastest <= Duel.C.RivalDegS + 0.5f);

		// Le joueur lève les yeux : l'écart est borné, puis s'efface
		FLockScene Up;
		Up.Foes = {LockFoe(1, 0.f, 9.f)};
		Up.Press(Dt);
		Up.Wait(0.5f, Fps);
		const float Level = Up.View.PitchDeg;
		for (int32 I = 0; I < Fps / 2; ++I) { Up.Hands.Mouse.Y = 60.0 / Fps; Up.Tick(Dt); }
		BS_TRUE("le regard suit un peu la main", Up.View.PitchDeg > Level + 4.f && Up.View.PitchDeg <= Level + Up.C.LeanDeg + 0.1f);
		Up.Wait(5.f, Fps);
		BS_NEAR("et revient", Up.View.PitchDeg, Level, 0.2);

		// Tour serré du héros autour de sa cible : 2 m, 6,5 m/s
		FLockScene Tight;
		Tight.Foes = {LockFoe(1, 0.f, 2.f)};
		Tight.Press(Dt);
		Tight.Wait(0.5f, Fps);
		const float TurnDegS = FMath::RadiansToDegrees(6.5f / 2.f);
		float Late = 0.f;
		for (int32 I = 0; I < 2 * Fps; ++I)
		{
			Tight.Foes[0] = LockFoe(1, TurnDegS * static_cast<float>(I) * Dt, 2.f);
			Tight.Tick(Dt);
			Late = FMath::Max(Late, Tight.Miss(0));
		}
		BS_TRUE("tour serré : la cible reste à l'image", Late < 20.f);
		const FBSLockFoe Stopped = Tight.Foes[0];
		float Past = 0.f;
		for (int32 I = 0; I < Fps; ++I)
		{
			Tight.Tick(Dt);
			float Y = 0.f, P = 0.f;
			FBSHeroLock::LookAt(Tight.C, Tight.View, Stopped, Y, P);
			Past = FMath::Max(Past, static_cast<float>(FMath::UnwindDegrees(Tight.View.YawDeg - Y)));
		}
		BS_TRUE("arrêt net : pas de grand dépassement", Past < 3.f);
		BS_TRUE("toujours sous la vitesse au plus", Tight.Fastest <= Tight.C.MaxDegS + 0.5f);
		std::printf("  tour serre a %d images/s : retard %.1f deg, depassement a l'arret %.1f deg\n", Fps, static_cast<double>(Late), static_cast<double>(Past));

		// Boss géant : tangage fixe au contact, son cadrage fait le reste ; plus loin, l'axe reste sur le corps
		for (const float Away : {5.f, 7.f, 10.f, 14.f, 18.f, 25.f})
		{
			FLockScene Axis;
			Axis.Foes = {LockFoe(1, 0.f, Away, 4.9f)};
			Axis.Foes[0].HeightM = 9.4f;
			Axis.Press(Dt);
			Axis.Wait(1.5f, Fps);
			const float Lens = 1.6f - 5.f * FMath::Sin(FMath::DegreesToRadians(Axis.View.PitchDeg));
			const float Hits = Lens + (Away + 5.f) * FMath::Tan(FMath::DegreesToRadians(Axis.View.PitchDeg));
			if (Fps == 60) { std::printf("  boss a %.0f m : tangage %.1f deg, axe a %.1f m du sol\n", static_cast<double>(Away), static_cast<double>(Axis.View.PitchDeg), static_cast<double>(Hits)); }
			BS_TRUE("boss : l'axe touche son corps, pas le sol", Hits > 0.6f && Hits < 6.f);
		}
		FLockScene Big;
		Big.Foes = {LockFoe(1, 0.f, 4.f, 4.7f)};
		Big.Foes[0].HeightM = 9.4f;
		Big.Press(Dt);
		Big.Wait(1.f, Fps);
		BS_NEAR("boss : le cadrage relève l'image, pas le regard", Big.View.PitchDeg, Big.C.BigPitchDeg, 0.1);
		++Which;
	}
	for (int32 K = 0; K < 3; ++K)
	{
		const float Apart = FMath::Max(FMath::Abs(static_cast<float>(FMath::UnwindDegrees(Ends[0][K] - Ends[2][K]))), FMath::Abs(static_cast<float>(FMath::UnwindDegrees(Ends[1][K] - Ends[2][K]))));
		std::printf("  mesure %d : %.1f / %.1f / %.1f deg a 30 / 60 / 144 images/s\n", K, static_cast<double>(Ends[0][K]), static_cast<double>(Ends[1][K]), static_cast<double>(Ends[2][K]));
		BS_TRUE("même mouvement à toute cadence", Apart < 6.f);
	}
	BS_PASS;
}

#endif
