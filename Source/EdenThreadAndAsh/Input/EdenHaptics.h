// Centralized tactile controller rumble (force feedback) profiles for Eden: Thread & Ash.
// Uses UE5's native PlayDynamicForceFeedback so Xbox, DualSense, DualShock, and standard gamepads
// get distinct, purposeful feedback for combat impacts, magic releases, and Zig-Zag Blitz without extra assets.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"

enum class EEdenHapticProfile : uint8
{
	BowRelease,
	BowHeavyShot,
	MeleeHitLight,
	MeleeHitHeavy,
	SlashAbility,
	BlitzDash,
	ZigZagChargePulse,
	ZigZagSlowMoEngage,
	ZigZagStepLeft,
	ZigZagStepRight,
	ZigZagFinisher,
	SpellCastLight,
	PerfectTimingPulse,
	HeavyExplosion,
	TakeDamage
};

namespace FEdenHaptics
{
	inline void Play(APlayerController* PC, EEdenHapticProfile Profile, float Scale = 1.0f)
	{
		if (!PC || !PC->IsLocalController()) { return; }

		float Intensity = 0.3f;
		float Duration = 0.10f;
		bool bLL = true, bLS = true, bRL = true, bRS = true;

		switch (Profile)
		{
		case EEdenHapticProfile::BowRelease:
			Intensity = 0.28f; Duration = 0.08f; bLL = false; bLS = false; bRL = false; bRS = true;
			break;
		case EEdenHapticProfile::BowHeavyShot:
			Intensity = 0.62f; Duration = 0.14f; bLL = true; bLS = false; bRL = false; bRS = true;
			break;
		case EEdenHapticProfile::MeleeHitLight:
			Intensity = 0.34f; Duration = 0.08f; bLL = false; bLS = false; bRL = true; bRS = true;
			break;
		case EEdenHapticProfile::MeleeHitHeavy:
			Intensity = 0.56f; Duration = 0.12f; bLL = true; bLS = false; bRL = true; bRS = true;
			break;
		case EEdenHapticProfile::SlashAbility:
			Intensity = 0.72f; Duration = 0.18f; bLL = true; bLS = true; bRL = true; bRS = true;
			break;
		case EEdenHapticProfile::BlitzDash:
			Intensity = 0.36f; Duration = 0.09f; bLL = false; bLS = true; bRL = false; bRS = true;
			break;
		case EEdenHapticProfile::ZigZagChargePulse:
			Intensity = 0.26f; Duration = 0.08f; bLL = false; bLS = true; bRL = false; bRS = false;
			break;
		case EEdenHapticProfile::ZigZagSlowMoEngage:
			Intensity = 0.80f; Duration = 0.22f; bLL = true; bLS = false; bRL = true; bRS = false;
			break;
		case EEdenHapticProfile::ZigZagStepLeft:
			// Directional rumble on the LEFT half of the controller for Left blitz!
			Intensity = 0.56f; Duration = 0.11f; bLL = true; bLS = true; bRL = false; bRS = false;
			break;
		case EEdenHapticProfile::ZigZagStepRight:
			// Directional rumble on the RIGHT half of the controller for Right blitz!
			Intensity = 0.56f; Duration = 0.11f; bLL = false; bLS = false; bRL = true; bRS = true;
			break;
		case EEdenHapticProfile::ZigZagFinisher:
			Intensity = 0.96f; Duration = 0.32f; bLL = true; bLS = true; bRL = true; bRS = true;
			break;
		case EEdenHapticProfile::SpellCastLight:
			Intensity = 0.26f; Duration = 0.08f; bLL = false; bLS = false; bRL = false; bRS = true;
			break;
		case EEdenHapticProfile::PerfectTimingPulse:
			Intensity = 0.44f; Duration = 0.10f; bLL = false; bLS = true; bRL = false; bRS = true;
			break;
		case EEdenHapticProfile::HeavyExplosion:
			Intensity = 1.0f; Duration = 0.36f; bLL = true; bLS = true; bRL = true; bRS = true;
			break;
		case EEdenHapticProfile::TakeDamage:
			Intensity = 0.75f; Duration = 0.20f; bLL = true; bLS = false; bRL = true; bRS = false;
			break;
		}

		Intensity = FMath::Clamp(Intensity * Scale, 0.0f, 1.0f);
		if (Intensity <= 0.01f) { return; }

		PC->PlayDynamicForceFeedback(
			Intensity,
			Duration,
			bLL, bLS, bRL, bRS,
			EDynamicForceFeedbackAction::Start);
	}

	inline void PlayForActor(AActor* Actor, EEdenHapticProfile Profile, float Scale = 1.0f)
	{
		if (APawn* P = Cast<APawn>(Actor))
		{
			if (APlayerController* PC = Cast<APlayerController>(P->GetController()))
			{
				Play(PC, Profile, Scale);
			}
		}
	}
}
