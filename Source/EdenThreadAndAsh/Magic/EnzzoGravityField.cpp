#include "Magic/EnzzoGravityField.h"
#include "Components/SphereComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "Magic/EnzzoMagicStatusComponent.h"
AEnzzoGravityField::AEnzzoGravityField(){PrimaryActorTick.bCanEverTick=false;Sphere=CreateDefaultSubobject<USphereComponent>(TEXT("Influence"));RootComponent=Sphere;Sphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);Effect=CreateDefaultSubobject<UNiagaraComponent>(TEXT("Distortion"));Effect->SetupAttachment(RootComponent);}
void AEnzzoGravityField::Configure(float R,float D,float F,UNiagaraSystem* V){Radius=R;Duration=D;Force=F;if(V)Effect->SetAsset(V);}
void AEnzzoGravityField::BeginPlay(){Super::BeginPlay();Sphere->SetSphereRadius(Radius);GetWorldTimerManager().SetTimer(PullTimer,this,&AEnzzoGravityField::ApplyPull,.1f,true);SetLifeSpan(Duration);}
void AEnzzoGravityField::ApplyPull(){TArray<FOverlapResult> Hits;FCollisionQueryParams Q(SCENE_QUERY_STAT(EnzzoGravity),false,GetOwner());GetWorld()->OverlapMultiByObjectType(Hits,GetActorLocation(),FQuat::Identity,[](){FCollisionObjectQueryParams P;P.AddObjectTypesToQuery(ECC_PhysicsBody);P.AddObjectTypesToQuery(ECC_Pawn);return P;}(),FCollisionShape::MakeSphere(Radius),Q);for(const FOverlapResult& H:Hits){AActor* A=H.GetActor();if(!A||A==GetOwner())continue;FVector Delta=GetActorLocation()-A->GetActorLocation();float Dist=Delta.Size();if(Dist<30.f||Dist>Radius)continue;float Falloff=1.f-Dist/Radius;if(ACharacter* C=Cast<ACharacter>(A)){if(C->GetCharacterMovement()){C->LaunchCharacter(Delta.GetSafeNormal()*FMath::Min(250.f,Force/5000.f)*Falloff,false,false);if(!C->FindComponentByClass<UEnzzoMagicStatusComponent>()){auto* S=NewObject<UEnzzoMagicStatusComponent>(C);C->AddInstanceComponent(S);S->RegisterComponent();}C->FindComponentByClass<UEnzzoMagicStatusComponent>()->ApplySlow(.75f,.2f);}}else if(UPrimitiveComponent* P=H.GetComponent();P&&P->IsSimulatingPhysics())P->AddForce(Delta.GetSafeNormal()*Force*Falloff);}}
