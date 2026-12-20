#include "Magic/EnzzoGrimoireActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "UObject/ConstructorHelpers.h"

AEnzzoGrimoireActor::AEnzzoGrimoireActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));

	LeftCover = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LeftCover"));
	LeftCover->SetupAttachment(RootComponent);
	RightCover = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RightCover"));
	RightCover->SetupAttachment(RootComponent);
	Pages = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Pages"));
	Pages->SetupAttachment(RootComponent);

	if (Cube.Succeeded())
	{
		LeftCover->SetStaticMesh(Cube.Object);
		RightCover->SetStaticMesh(Cube.Object);
		Pages->SetStaticMesh(Cube.Object);
	}

	for (UStaticMeshComponent* M : { LeftCover.Get(), RightCover.Get(), Pages.Get() })
	{
		M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		M->SetCastShadow(false);
	}

	LeftCover->SetRelativeLocation(FVector(0.f, -12.f, 0.f));
	LeftCover->SetRelativeScale3D(FVector(0.04f, 0.42f, 0.58f));
	RightCover->SetRelativeLocation(FVector(0.f, 12.f, 0.f));
	RightCover->SetRelativeScale3D(FVector(0.04f, 0.42f, 0.58f));
	Pages->SetRelativeScale3D(FVector(0.025f, 0.38f, 0.54f));

	Title = CreateDefaultSubobject<UTextRenderComponent>(TEXT("SpellTitle"));
	Title->SetupAttachment(RootComponent);
	Title->SetRelativeLocation(FVector(-8.f, 0.f, 44.f));
	Title->SetRelativeRotation(FRotator(0.f, 90.f, 0.f));
	Title->SetHorizontalAlignment(EHTA_Center);
	Title->SetWorldSize(14.f);
	Title->SetText(FText::FromString(TEXT("ENZZO'S GRIMOIRE")));

	Subtitle = CreateDefaultSubobject<UTextRenderComponent>(TEXT("SpellSubtitle"));
	Subtitle->SetupAttachment(RootComponent);
	Subtitle->SetRelativeLocation(FVector(-8.f, 0.f, 28.f));
	Subtitle->SetRelativeRotation(FRotator(0.f, 90.f, 0.f));
	Subtitle->SetHorizontalAlignment(EHTA_Center);
	Subtitle->SetWorldSize(9.f);
	Subtitle->SetTextRenderColor(FColor(230, 215, 185));
	Subtitle->SetText(FText::GetEmpty());

	GrimoirePages = FEnzzoRuneRecognizer::DefaultGrimoirePages();
	SetActorScale3D(FVector(0.01f));
}

void AEnzzoGrimoireActor::SetOpen(bool bOpen)
{
	bTargetOpen = bOpen;
	SetActorTickEnabled(true);
}

void AEnzzoGrimoireActor::SetSelection(EEnzzoElement Element)
{
	switch (Element)
	{
	case EEnzzoElement::Fire:    SetLabSpellSelection(EEnzzoMagicLabSpell::Firebolt); break;
	case EEnzzoElement::Gravity: SetLabSpellSelection(EEnzzoMagicLabSpell::Gravity); break;
	case EEnzzoElement::Frost:   SetLabSpellSelection(EEnzzoMagicLabSpell::ChargedBlast); break;
	default:                     SetLabSpellSelection(EEnzzoMagicLabSpell::Firebolt); break;
	}
}

void AEnzzoGrimoireActor::SetLabSpellSelection(EEnzzoMagicLabSpell Spell)
{
	if (!Title)
	{
		return;
	}
	switch (Spell)
	{
	case EEnzzoMagicLabSpell::Firebolt:
		Title->SetText(FText::FromString(TEXT("FIREBOLT  [LMB]")));
		Title->SetTextRenderColor(FColor(255, 138, 42)); // COLORS.fire
		break;
	case EEnzzoMagicLabSpell::Gravity:
		Title->SetText(FText::FromString(TEXT("GRAVITY • TELEKINESIS  [E / RMB]")));
		Title->SetTextRenderColor(FColor(95, 227, 255)); // COLORS.gravity
		break;
	case EEnzzoMagicLabSpell::ChargedBlast:
		Title->SetText(FText::FromString(TEXT("CHARGED BLAST  [HOLD Q]")));
		Title->SetTextRenderColor(FColor(181, 140, 255)); // COLORS.blast
		break;
	case EEnzzoMagicLabSpell::Singularity:
		Title->SetText(FText::FromString(TEXT("SINGULARITY  [HOLD LMB / HOLLOW]")));
		Title->SetTextRenderColor(FColor(160, 107, 255));
		break;
	case EEnzzoMagicLabSpell::Wind:
		Title->SetText(FText::FromString(TEXT("WIND GUST  [LMB]")));
		Title->SetTextRenderColor(FColor(210, 255, 240));
		break;
	case EEnzzoMagicLabSpell::Frost:
		Title->SetText(FText::FromString(TEXT("FROST STREAM  [HOLD LMB]")));
		Title->SetTextRenderColor(FColor(159, 230, 255));
		break;
	case EEnzzoMagicLabSpell::Explosion:
		Title->SetText(FText::FromString(TEXT("EXPLOSION  [HOLD LMB / SUNDER]")));
		Title->SetTextRenderColor(FColor(255, 74, 28));
		break;
	default:
		break;
	}
}

void AEnzzoGrimoireActor::SetGrimoirePage(int32 PageIndex)
{
	if (GrimoirePages.Num() == 0)
	{
		return;
	}
	CurrentPageIndex = ((PageIndex % GrimoirePages.Num()) + GrimoirePages.Num()) % GrimoirePages.Num();
	const FEnzzoGrimoirePage& Page = GrimoirePages[CurrentPageIndex];
	if (Title)
	{
		Title->SetText(FText::FromString(FString::Printf(TEXT("%s  (%s • %s)"),
			*Page.DisplayName.ToString().ToUpper(),
			*Page.Category.ToString(),
			*Page.School.ToString())));
	}
	if (Subtitle)
	{
		Subtitle->SetText(Page.CastHint);
	}
}

void AEnzzoGrimoireActor::NextGrimoirePage()
{
	SetGrimoirePage(CurrentPageIndex + 1);
}

void AEnzzoGrimoireActor::SetRuneFeedback(const FEnzzoRuneProgress& Progress, FName LastComboId)
{
	if (!Subtitle)
	{
		return;
	}
	FString RunesText;
	for (const FEnzzoRuneSignProgress& S : Progress.Signs)
	{
		const TCHAR* Glyph = (S.Key == EEnzzoRuneKey::Vael) ? TEXT("V") : TEXT("O");
		RunesText += S.bWasHold ? FString::Printf(TEXT("[%s+] "), Glyph) : FString::Printf(TEXT("[%s] "), Glyph);
	}
	if (!LastComboId.IsNone() && RunesText.IsEmpty())
	{
		RunesText = FString::Printf(TEXT("SIGN: %s"), *LastComboId.ToString().ToUpper());
	}
	Subtitle->SetText(FText::FromString(RunesText));
}

void AEnzzoGrimoireActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Target = bTargetOpen ? 1.0f : 0.0f;
	OpenAlpha = FMath::FInterpTo(OpenAlpha, Target, DeltaSeconds, 5.0f);
	LeftCover->SetRelativeRotation(FRotator(0.f, 0.f, -OpenAlpha * 65.f));
	RightCover->SetRelativeRotation(FRotator(0.f, 0.f, OpenAlpha * 65.f));
	SetActorScale3D(FVector(FMath::Max(0.01f, 0.6f * OpenAlpha)));
	if (FMath::IsNearlyEqual(OpenAlpha, Target, 0.005f))
	{
		SetActorTickEnabled(false);
	}
}
