// Pure rune combo recognizer, grimoire spellbook data, and cast state machine
// ported verbatim from Enzzo Magic Lab (smallmagic/combo.js and smallmagic/spellbook.js).
#pragma once

#include "CoreMinimal.h"
#include "EnzzoRuneRecognizer.generated.h"

UENUM(BlueprintType)
enum class EEnzzoRuneKey : uint8
{
	Vael UMETA(DisplayName = "Vael (◇)"), // 'a' in spellbook.js (KeyQ)
	Orun UMETA(DisplayName = "Orun (△)")  // 'b' in spellbook.js (KeyE)
};

UENUM(BlueprintType)
enum class EEnzzoLabCastState : uint8
{
	Ready,
	Charging,
	Releasing,
	Interrupted
};

USTRUCT(BlueprintType)
struct EDENTHREADANDASH_API FEnzzoComboStep
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|Runes")
	EEnzzoRuneKey Key = EEnzzoRuneKey::Vael;

	/** 0 = tap (< TapThresholdSec); > 0 = hold for at least HoldSeconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|Runes")
	float HoldSeconds = 0.0f;
};

USTRUCT(BlueprintType)
struct EDENTHREADANDASH_API FEnzzoRuneCombo
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|Runes")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|Runes")
	FName SpellId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|Runes")
	TArray<FEnzzoComboStep> Steps;
};

USTRUCT(BlueprintType)
struct EDENTHREADANDASH_API FEnzzoRuneSignProgress
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MagicLab|Runes")
	EEnzzoRuneKey Key = EEnzzoRuneKey::Vael;

	UPROPERTY(BlueprintReadOnly, Category = "MagicLab|Runes")
	bool bWasHold = false;
};

USTRUCT(BlueprintType)
struct EDENTHREADANDASH_API FEnzzoHeldRuneProgress
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MagicLab|Runes")
	EEnzzoRuneKey Key = EEnzzoRuneKey::Vael;

	UPROPERTY(BlueprintReadOnly, Category = "MagicLab|Runes")
	float HeldSeconds = 0.0f;
};

USTRUCT(BlueprintType)
struct EDENTHREADANDASH_API FEnzzoRuneProgress
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MagicLab|Runes")
	TArray<FEnzzoRuneSignProgress> Signs;

	UPROPERTY(BlueprintReadOnly, Category = "MagicLab|Runes")
	TArray<FEnzzoHeldRuneProgress> Held;
};

USTRUCT(BlueprintType)
struct EDENTHREADANDASH_API FEnzzoGrimoirePage
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|Grimoire")
	FName SpellId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|Grimoire")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|Grimoire")
	FText Category;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|Grimoire")
	FText School;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|Grimoire")
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|Grimoire")
	FText CastHint;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|Grimoire")
	bool bIsFlow = false;
};

struct EDENTHREADANDASH_API FEnzzoCastStateSnapshot
{
	EEnzzoLabCastState Name = EEnzzoLabCastState::Ready;
	float TimeInState = 0.0f;
};

struct EDENTHREADANDASH_API FEnzzoCastFrameInput
{
	/** > 0 while a spell is being gathered/charged. */
	float Gather = 0.0f;
	/** True while a spell is pouring or held open (e.g. Gravity tether, Frost, Singularity). */
	bool bFlow = false;
	/** > 0.05 for a brief moment after a spell is thrown. */
	float Kick = 0.0f;
};

/**
 * Pure rune combo recognizer matching smallmagic/combo.js 1:1.
 * A press shorter than TapThresholdSec (0.4s) is a tap; a step with HoldSeconds > 0 requires Held >= HoldSeconds.
 * If more than GapTimeoutSec (1.2s) elapses between released runes with no key held, the partial sequence resets.
 */
class EDENTHREADANDASH_API FEnzzoRuneRecognizer
{
public:
	static constexpr float TapThresholdSec = 0.4f;
	static constexpr float GapTimeoutSec = 1.2f;
	static constexpr float ReleaseShownSec = 0.35f;
	static constexpr float InterruptShownSec = 0.7f;

	explicit FEnzzoRuneRecognizer(TArray<FEnzzoRuneCombo> InCombos = DefaultCombos(), float InGapSec = GapTimeoutSec);

	/** Default 3 combos from smallmagic/spellbook.js (sunder, hollow, hourglass). */
	static TArray<FEnzzoRuneCombo> DefaultCombos();

	/** All 9 grimoire pages from smallmagic/spellbook.js. */
	static TArray<FEnzzoGrimoirePage> DefaultGrimoirePages();

	/** Pure cast state transition matching nextCastState() in smallmagic/combo.js 1:1. */
	static FEnzzoCastStateSnapshot NextCastState(const FEnzzoCastStateSnapshot& Was, const FEnzzoCastFrameInput& Now, float DeltaTime);

	/** A rune goes down. Ignores key repeat if already held. */
	void Press(EEnzzoRuneKey Key, double TimeSec);

	/** A rune is released. Returns the completed combo (valid until Combos changes), or nullptr. */
	const FEnzzoRuneCombo* Release(EEnzzoRuneKey Key, double TimeSec);

	/** Advances time; clears stale partial sign sequence. Returns true if a partial sequence was just forgotten. */
	bool Tick(double TimeSec);

	/** Drops any partial sign sequence and held runes (pause, menu, grimoire close). */
	void Reset();

	/** Snapshot of completed signs so far and currently held runes (for HUD/grimoire). */
	FEnzzoRuneProgress GetProgress(double TimeSec) const;

	const TArray<FEnzzoRuneCombo>& GetCombos() const { return Combos; }

private:
	struct FRecordedSign
	{
		EEnzzoRuneKey Key;
		float HeldSeconds;
	};

	static bool Fits(const FRecordedSign& Sign, const FEnzzoComboStep& Step);
	static bool Begins(const TArray<FRecordedSign>& Sequence, const FEnzzoRuneCombo& Combo);
	bool IsStale(double TimeSec) const;

	TArray<FEnzzoRuneCombo> Combos;
	float GapSec = GapTimeoutSec;
	TArray<FRecordedSign> Signs;
	TMap<EEnzzoRuneKey, double> DownAt;
	double LastReleaseTime = -1e30;
};
