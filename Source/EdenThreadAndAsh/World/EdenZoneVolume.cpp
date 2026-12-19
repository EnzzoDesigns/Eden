#include "World/EdenZoneVolume.h"

#include "Components/SphereComponent.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "UI/EdenHUD.h"

AEdenZoneVolume::AEdenZoneVolume()
{
	PrimaryActorTick.bCanEverTick = false;

	RadiusPreview = CreateDefaultSubobject<USphereComponent>(TEXT("RadiusPreview"));
	RadiusPreview->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RadiusPreview->SetGenerateOverlapEvents(false);
	RadiusPreview->SetHiddenInGame(true);
	RadiusPreview->SetCanEverAffectNavigation(false);
	RadiusPreview->ShapeColor = FColor(60, 200, 90);
	RadiusPreview->InitSphereRadius(250000.f);
	RootComponent = RadiusPreview;

	ZonesTable = TSoftObjectPtr<UDataTable>(FSoftObjectPath(TEXT("/Game/UI/Zones/DT_Zones.DT_Zones")));
}

bool AEdenZoneVolume::LoadRow()
{
	bHasRow = false;
	if (UDataTable* Table = ZonesTable.LoadSynchronous())
	{
		if (const FEdenZoneRow* Found = Table->FindRow<FEdenZoneRow>(ZoneRowName, TEXT("EdenZoneVolume"), false))
		{
			Row = *Found;
			bHasRow = true;
		}
	}
	return bHasRow;
}

bool AEdenZoneVolume::GetZoneRow(FEdenZoneRow& OutRow) const
{
	OutRow = Row;
	return bHasRow;
}

float AEdenZoneVolume::GetRadius() const
{
	if (RadiusOverrideCm > 0.f) { return RadiusOverrideCm; }
	return bHasRow ? Row.RadiusCm : 250000.f;
}

FVector2D AEdenZoneVolume::GetCentre() const
{
	if (bUseRowCentre && bHasRow) { return Row.CentreCm; }
	const FVector L = GetActorLocation();
	return FVector2D(L.X, L.Y);
}

bool AEdenZoneVolume::IsInsidePolygon(const FVector2D& P) const
{
	bool bInsidePoly = false;
	const int32 N = PolygonCm.Num();
	for (int32 i = 0, j = N - 1; i < N; j = i++)
	{
		const FVector2D& A = PolygonCm[i];
		const FVector2D& B = PolygonCm[j];
		if (((A.Y > P.Y) != (B.Y > P.Y)) && (P.X < (B.X - A.X) * (P.Y - A.Y) / (B.Y - A.Y) + A.X))
		{
			bInsidePoly = !bInsidePoly;
		}
	}
	return bInsidePoly;
}

float AEdenZoneVolume::DistanceToPolygonEdge(const FVector2D& P) const
{
	double Best = TNumericLimits<double>::Max();
	const int32 N = PolygonCm.Num();
	for (int32 i = 0, j = N - 1; i < N; j = i++)
	{
		const FVector2D& A = PolygonCm[i];
		const FVector2D& B = PolygonCm[j];
		const FVector2D AB = B - A;
		const double LenSq = AB.SizeSquared();
		const double T = LenSq > UE_DOUBLE_SMALL_NUMBER ? FMath::Clamp(FVector2D::DotProduct(P - A, AB) / LenSq, 0.0, 1.0) : 0.0;
		Best = FMath::Min(Best, static_cast<double>(FVector2D::Distance(P, A + AB * T)));
	}
	return static_cast<float>(Best);
}

void AEdenZoneVolume::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	LoadRow();
	if (RadiusPreview) { RadiusPreview->SetSphereRadius(GetRadius(), false); }
}

void AEdenZoneVolume::BeginPlay()
{
	Super::BeginPlay();
	if (!LoadRow())
	{
		UE_LOG(LogTemp, Warning, TEXT("EdenZoneVolume %s: row '%s' not found in %s"), *GetName(), *ZoneRowName.ToString(), *ZonesTable.ToString());
		return;
	}
	if (!Row.bEnabled)
	{
		UE_LOG(LogTemp, Log, TEXT("EdenZoneVolume %s: row '%s' is disabled"), *GetName(), *ZoneRowName.ToString());
		return;
	}
	UE_LOG(LogTemp, Log, TEXT("EdenZoneVolume %s: row '%s' centre=(%.1f, %.1f) radius=%.0f cm, checking every %.2f s"),
		*GetName(), *ZoneRowName.ToString(), GetCentre().X, GetCentre().Y, GetRadius(), CheckIntervalSeconds);
	GetWorldTimerManager().SetTimer(CheckTimer, this, &AEdenZoneVolume::CheckPlayer, FMath::Max(0.1f, CheckIntervalSeconds), true, 0.25f);
}

void AEdenZoneVolume::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(CheckTimer);
	Super::EndPlay(EndPlayReason);
}

void AEdenZoneVolume::CheckPlayer()
{
	const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Pawn) { return; }
	const FVector P = Pawn->GetActorLocation();
	const FVector2D P2(P.X, P.Y);

	bool bWithinEnter = false;
	bool bBeyondExit = false;
	float Dist = 0.f;
	float R = 0.f;
	if (UsesPolygon())
	{
		const bool bInPoly = IsInsidePolygon(P2);
		Dist = DistanceToPolygonEdge(P2) * (bInPoly ? -1.f : 1.f); // negative = inside
		bWithinEnter = bInPoly;
		bBeyondExit = !bInPoly && Dist > PolygonExitMarginCm;
	}
	else
	{
		Dist = static_cast<float>(FVector2D::Distance(P2, GetCentre()));
		R = GetRadius();
		bWithinEnter = Dist <= R;
		bBeyondExit = Dist > R * ExitRadiusScale;
	}

	if (!bLoggedFirstCheck)
	{
		bLoggedFirstCheck = true;
		UE_LOG(LogTemp, Log, TEXT("EdenZoneVolume %s: first check, player at (%.0f, %.0f, %.0f), %s %.0f cm (radius %.0f)"),
			*GetName(), P.X, P.Y, P.Z, UsesPolygon() ? TEXT("signed distance to polygon edge") : TEXT("2D distance"), Dist, R);
	}

	if (!bInside && bWithinEnter)
	{
		bInside = true;
		UE_LOG(LogTemp, Log, TEXT("EdenZoneVolume %s: player entered '%s'"), *GetName(), *Row.ZoneId.ToString());
		HandleEnter();
	}
	else if (bInside && bBeyondExit)
	{
		bInside = false;
		LastExitTime = GetWorld()->GetTimeSeconds();
		UE_LOG(LogTemp, Log, TEXT("EdenZoneVolume %s: player left '%s'"), *GetName(), *Row.ZoneId.ToString());
		OnZoneExited.Broadcast(Row.ZoneId);
	}
}

void AEdenZoneVolume::HandleEnter()
{
	const double Now = GetWorld()->GetTimeSeconds();
	const bool bShow = !bEverShown || (Now - LastExitTime) >= Row.ReentryCooldownSeconds;

	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	AEdenHUD* HUD = PC ? Cast<AEdenHUD>(PC->GetHUD()) : nullptr;

	if (bShow && HUD)
	{
		HUD->ShowZoneBanner(Row.DisplayName, Row.Subtitle);
		bEverShown = true;
	}
	if (bApplyQuestOnEnter && HUD && !Row.QuestTitle.IsEmpty())
	{
		HUD->ApplyQuest(Row.QuestTitle, Row.QuestObjective, Row.QuestObjectivePOI);
	}
	OnZoneEntered.Broadcast(Row.ZoneId);
}
