#include "Magic/EnzzoMagicProjectile.h"
#include "Components/SphereComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "Magic/EnzzoMagicStatusComponent.h"
#include "Kismet/GameplayStatics.h"
AEnzzoMagicProjectile::AEnzzoMagicProjectile(){PrimaryActorTick.bCanEverTick=false;Collision=CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));RootComponent=Collision;Collision->InitSphereRadius(14.f);Collision->SetCollisionProfileName(TEXT("BlockAllDynamic"));Collision->SetNotifyRigidBodyCollision(true);Movement=CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));Movement->InitialSpeed=1800.f;Movement->MaxSpeed=1800.f;Movement->ProjectileGravityScale=.05f;Movement->bRotationFollowsVelocity=true;Movement->bShouldBounce=false;TrailComponent=CreateDefaultSubobject<UNiagaraComponent>(TEXT("Trail"));TrailComponent->SetupAttachment(RootComponent);SetLifeSpan(6.f);}
void AEnzzoMagicProjectile::Configure(EEnzzoElement E,float D,float C,UNiagaraSystem* T,UNiagaraSystem* I){Element=E;Damage=D;Charge=FMath::Clamp(C,0.f,1.f);ImpactSystem=I;if(T)TrailComponent->SetAsset(T);}
void AEnzzoMagicProjectile::BeginPlay(){Super::BeginPlay();Collision->OnComponentHit.AddDynamic(this,&AEnzzoMagicProjectile::OnHit);}
void AEnzzoMagicProjectile::OnHit(UPrimitiveComponent*,AActor* Other,UPrimitiveComponent*,FVector,const FHitResult& Hit){if(Other&&Other!=GetOwner()&&!Other->IsA(APawn::StaticClass()))UGameplayStatics::ApplyPointDamage(Other,Damage*(1.f+.35f*Charge),GetVelocity().GetSafeNormal(),Hit,GetInstigatorController(),this,nullptr);else if(Other&&Other!=GetOwner())UGameplayStatics::ApplyPointDamage(Other,Damage*(1.f+.35f*Charge),GetVelocity().GetSafeNormal(),Hit,GetInstigatorController(),this,nullptr);
 if(Other&&Other!=GetOwner()){if(!Other->FindComponentByClass<UEnzzoMagicStatusComponent>()){auto* S=NewObject<UEnzzoMagicStatusComponent>(Other);Other->AddInstanceComponent(S);S->RegisterComponent();}if(auto* S=Other->FindComponentByClass<UEnzzoMagicStatusComponent>()){if(Element==EEnzzoElement::Fire)S->ApplyBurn(GetInstigatorController(),Damage*.08f,3,1.f);else if(Element==EEnzzoElement::Frost)S->ApplySlow(.55f,3.f);}}
 if(ImpactSystem)UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(),ImpactSystem,Hit.ImpactPoint,Hit.ImpactNormal.Rotation());Destroy();}
