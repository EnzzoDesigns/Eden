#include "Magic/EnzzoRuneRecognizer.h"

FEnzzoRuneRecognizer::FEnzzoRuneRecognizer(TArray<FEnzzoRuneCombo> InCombos, float InGapSec)
	: Combos(MoveTemp(InCombos))
	, GapSec(InGapSec)
{
}

TArray<FEnzzoRuneCombo> FEnzzoRuneRecognizer::DefaultCombos()
{
	TArray<FEnzzoRuneCombo> Result;

	// sunder -> explosion: [a, b, a]
	{
		FEnzzoRuneCombo C;
		C.Id = TEXT("sunder");
		C.SpellId = TEXT("explosion");
		C.Steps = {
			{ EEnzzoRuneKey::Vael, 0.0f },
			{ EEnzzoRuneKey::Orun, 0.0f },
			{ EEnzzoRuneKey::Vael, 0.0f }
		};
		Result.Add(MoveTemp(C));
	}
	// hollow -> singularity: [b, b, a]
	{
		FEnzzoRuneCombo C;
		C.Id = TEXT("hollow");
		C.SpellId = TEXT("singularity");
		C.Steps = {
			{ EEnzzoRuneKey::Orun, 0.0f },
			{ EEnzzoRuneKey::Orun, 0.0f },
			{ EEnzzoRuneKey::Vael, 0.0f }
		};
		Result.Add(MoveTemp(C));
	}
	// hourglass -> time: [a(hold 0.6s), b]
	{
		FEnzzoRuneCombo C;
		C.Id = TEXT("hourglass");
		C.SpellId = TEXT("time");
		C.Steps = {
			{ EEnzzoRuneKey::Vael, 0.6f },
			{ EEnzzoRuneKey::Orun, 0.0f }
		};
		Result.Add(MoveTemp(C));
	}

	return Result;
}

TArray<FEnzzoGrimoirePage> FEnzzoRuneRecognizer::DefaultGrimoirePages()
{
	TArray<FEnzzoGrimoirePage> Pages;
	auto Add = [&Pages](const TCHAR* Id, const TCHAR* Name, const TCHAR* Cat, const TCHAR* School, const TCHAR* Desc, const TCHAR* Cast, bool bFlow)
	{
		FEnzzoGrimoirePage P;
		P.SpellId = Id;
		P.DisplayName = FText::FromString(Name);
		P.Category = FText::FromString(Cat);
		P.School = FText::FromString(School);
		P.Description = FText::FromString(Desc);
		P.CastHint = FText::FromString(Cast);
		P.bIsFlow = bFlow;
		Pages.Add(MoveTemp(P));
	};

	Add(TEXT("fire"), TEXT("Fire"), TEXT("Basic"), TEXT("Elemental"),
		TEXT("A bolt that bursts where it lands and sets light to what will burn."),
		TEXT("Tap Cast to throw. Hold for up to a second and more: a larger ball."), false);
	Add(TEXT("frost"), TEXT("Frost"), TEXT("Basic"), TEXT("Elemental"),
		TEXT("A stream of cold that whitens grass, puts out fire and freezes water."),
		TEXT("Hold Cast to pour; it spreads the longer it is held."), true);
	Add(TEXT("wind"), TEXT("Wind"), TEXT("Basic"), TEXT("Elemental"),
		TEXT("A gust that flattens grass, strips leaves, pushes rubble and drives fire on."),
		TEXT("Tap Cast for a gust. Hold first for a longer, wider one."), false);
	Add(TEXT("growth"), TEXT("Growth"), TEXT("Basic"), TEXT("Nature"),
		TEXT("Brings back what was burnt or frozen, and more: long grass and flowers."),
		TEXT("Hold Cast to pour over a place."), true);
	Add(TEXT("explosion"), TEXT("Explosion"), TEXT("Ultimate"), TEXT("Destruction"),
		TEXT("A great blast set over a distant place. It must be gathered to the end."),
		TEXT("Hold Cast for some seconds until it goes by itself. Let go early and it is lost."), false);
	Add(TEXT("singularity"), TEXT("Singularity"), TEXT("Ultimate"), TEXT("Void"),
		TEXT("A dark point that drags in what stands near, then throws it all out."),
		TEXT("Hold Cast to keep it open. Let go to shut it."), true);
	Add(TEXT("tornado"), TEXT("Tornado"), TEXT("Advanced"), TEXT("Storm"),
		TEXT("A whirlwind called down over a place and led about the meadow."),
		TEXT("Hold Cast to call it down, and aim to lead it while held."), true);
	Add(TEXT("time"), TEXT("Time"), TEXT("Ultimate"), TEXT("Chronomancy"),
		TEXT("Stops the world, and winds back what has just happened."),
		TEXT("Press Cast to stop time. Hold to wind it back. Press again to let it go."), true);
	Add(TEXT("cleave"), TEXT("Cleave"), TEXT("Advanced"), TEXT("Edge"),
		TEXT("A line drawn across the view; everything it crosses comes apart along it."),
		TEXT("Press Cast: time stops. Press again and drag to draw the line; let go to cut."), false);

	return Pages;
}

FEnzzoCastStateSnapshot FEnzzoRuneRecognizer::NextCastState(const FEnzzoCastStateSnapshot& Was, const FEnzzoCastFrameInput& Now, float DeltaTime)
{
	const float NextT = Was.TimeInState + DeltaTime;
	auto Stay = [&Was, NextT](EEnzzoLabCastState State) -> FEnzzoCastStateSnapshot
	{
		return { State, Was.Name == State ? NextT : 0.0f };
	};

	if (Now.Kick > 0.05f || Now.bFlow)
	{
		return Stay(EEnzzoLabCastState::Releasing);
	}
	if (Now.Gather > 0.0f)
	{
		return Stay(EEnzzoLabCastState::Charging);
	}
	if (Was.Name == EEnzzoLabCastState::Charging)
	{
		return { EEnzzoLabCastState::Interrupted, 0.0f };
	}
	if (Was.Name == EEnzzoLabCastState::Releasing && NextT < ReleaseShownSec)
	{
		return { EEnzzoLabCastState::Releasing, NextT };
	}
	if (Was.Name == EEnzzoLabCastState::Interrupted && NextT < InterruptShownSec)
	{
		return { EEnzzoLabCastState::Interrupted, NextT };
	}
	return Stay(EEnzzoLabCastState::Ready);
}

bool FEnzzoRuneRecognizer::Fits(const FRecordedSign& Sign, const FEnzzoComboStep& Step)
{
	if (Sign.Key != Step.Key)
	{
		return false;
	}
	return Step.HoldSeconds > 0.0f ? (Sign.HeldSeconds >= Step.HoldSeconds) : (Sign.HeldSeconds < TapThresholdSec);
}

bool FEnzzoRuneRecognizer::Begins(const TArray<FRecordedSign>& Sequence, const FEnzzoRuneCombo& Combo)
{
	if (Sequence.Num() > Combo.Steps.Num())
	{
		return false;
	}
	for (int32 i = 0; i < Sequence.Num(); ++i)
	{
		if (!Fits(Sequence[i], Combo.Steps[i]))
		{
			return false;
		}
	}
	return true;
}

bool FEnzzoRuneRecognizer::IsStale(double TimeSec) const
{
	return Signs.Num() > 0 && DownAt.Num() == 0 && (TimeSec - LastReleaseTime) > static_cast<double>(GapSec);
}

void FEnzzoRuneRecognizer::Press(EEnzzoRuneKey Key, double TimeSec)
{
	if (DownAt.Contains(Key))
	{
		return;
	}
	if (IsStale(TimeSec))
	{
		Signs.Reset();
	}
	DownAt.Add(Key, TimeSec);
}

const FEnzzoRuneCombo* FEnzzoRuneRecognizer::Release(EEnzzoRuneKey Key, double TimeSec)
{
	const double* FromPtr = DownAt.Find(Key);
	if (!FromPtr)
	{
		return nullptr;
	}
	const double From = *FromPtr;
	DownAt.Remove(Key);

	const FRecordedSign Sign{ Key, static_cast<float>(FMath::Max(0.0, TimeSec - From)) };
	LastReleaseTime = TimeSec;

	TArray<FRecordedSign> Next = Signs;
	Next.Add(Sign);

	auto AnyBegins = [this](const TArray<FRecordedSign>& Seq) -> bool
	{
		for (const FEnzzoRuneCombo& C : Combos)
		{
			if (Begins(Seq, C))
			{
				return true;
			}
		}
		return false;
	};

	if (!AnyBegins(Next))
	{
		TArray<FRecordedSign> Single{ Sign };
		Next = AnyBegins(Single) ? MoveTemp(Single) : TArray<FRecordedSign>{};
	}

	const FEnzzoRuneCombo* Completed = nullptr;
	for (const FEnzzoRuneCombo& C : Combos)
	{
		if (C.Steps.Num() == Next.Num() && Begins(Next, C))
		{
			Completed = &C;
			break;
		}
	}

	if (Completed)
	{
		Signs.Reset();
	}
	else
	{
		Signs = MoveTemp(Next);
	}
	return Completed;
}

bool FEnzzoRuneRecognizer::Tick(double TimeSec)
{
	if (!IsStale(TimeSec))
	{
		return false;
	}
	Signs.Reset();
	return true;
}

void FEnzzoRuneRecognizer::Reset()
{
	Signs.Reset();
	DownAt.Reset();
}

FEnzzoRuneProgress FEnzzoRuneRecognizer::GetProgress(double TimeSec) const
{
	FEnzzoRuneProgress Out;
	Out.Signs.Reserve(Signs.Num());
	for (const FRecordedSign& S : Signs)
	{
		Out.Signs.Add({ S.Key, S.HeldSeconds >= TapThresholdSec });
	}
	Out.Held.Reserve(DownAt.Num());
	for (const TPair<EEnzzoRuneKey, double>& Pair : DownAt)
	{
		Out.Held.Add({ Pair.Key, static_cast<float>(FMath::Max(0.0, TimeSec - Pair.Value)) });
	}
	return Out;
}
