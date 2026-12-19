#include "Magic/EnzzoMagicStatusComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
UEnzzoMagicStatusComponent::UEnzzoMagicStatusComponent(){PrimaryComponentTick.bCanEverTick=false;}
void UEnzzoMagicStatusComponent::ApplyBurn(AController* InstigatorController,float DamagePerTick,int32 Ticks,float Interval){if(!GetOwner()||Ticks<=0)return;BurnInstigator=InstigatorController;BurnDamage=DamagePerTick;BurnTicksLeft=FMath::Max(BurnTicksLeft,Ticks);GetWorld()->GetTimerManager().SetTimer(BurnTimer,this,&UEnzzoMagicStatusComponent::BurnTick,FMath::Max(.1f,Interval),true);}
void UEnzzoMagicStatusComponent::BurnTick(){if(!GetOwner()||BurnTicksLeft<=0){GetWorld()->GetTimerManager().ClearTimer(BurnTimer);return;}UGameplayStatics::ApplyDamage(GetOwner(),BurnDamage,BurnInstigator.Get(),GetOwner(),nullptr);--BurnTicksLeft;}
void UEnzzoMagicStatusComponent::ApplySlow(float SpeedScale,float Duration){ACharacter* C=Cast<ACharacter>(GetOwner());if(!C||!C->GetCharacterMovement())return;auto* M=C->GetCharacterMovement();if(!GetWorld()->GetTimerManager().IsTimerActive(SlowTimer))OriginalMaxSpeed=M->MaxWalkSpeed;M->MaxWalkSpeed=OriginalMaxSpeed*FMath::Clamp(SpeedScale,.1f,1.f);GetWorld()->GetTimerManager().ClearTimer(SlowTimer);GetWorld()->GetTimerManager().SetTimer(SlowTimer,this,&UEnzzoMagicStatusComponent::EndSlow,FMath::Max(.1f,Duration),false);}
void UEnzzoMagicStatusComponent::EndSlow(){if(ACharacter* C=Cast<ACharacter>(GetOwner()))if(C->GetCharacterMovement()&&OriginalMaxSpeed>0)C->GetCharacterMovement()->MaxWalkSpeed=OriginalMaxSpeed;}
void UEnzzoMagicStatusComponent::EndPlay(const EEndPlayReason::Type R){if(GetWorld()){GetWorld()->GetTimerManager().ClearTimer(BurnTimer);GetWorld()->GetTimerManager().ClearTimer(SlowTimer);}Super::EndPlay(R);}
