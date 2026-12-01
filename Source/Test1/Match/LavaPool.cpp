#include "Match/LavaPool.h"

#include "Common/Test1GameplayTags.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Stats/StatsComponent.h"
#include "Stats/StatTypes.h"
#include "TimerManager.h"

namespace
{
	constexpr float LavaCheckIntervalSeconds = 0.25f;
}

ALavaPool::ALavaPool()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void ALavaPool::BeginPlay()
{
	Super::BeginPlay();
	GetWorldTimerManager().SetTimer(CheckTimerHandle, this, &ALavaPool::CheckPlayer, LavaCheckIntervalSeconds, true);
}

void ALavaPool::CheckPlayer()
{
	const ACharacter* Player = UGameplayStatics::GetPlayerCharacter(this, 0);
	UStatsComponent* Stats = Player ? Player->FindComponentByClass<UStatsComponent>() : nullptr;
	if (!Stats || Stats->IsDead())
	{
		return;
	}

	const FVector Offset = Player->GetActorLocation() - GetActorLocation();
	const float Distance = Offset.Size2D();
	const float FeetHeight = Offset.Z - Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	if (Distance < InnerRadius || Distance > OuterRadius || FeetHeight > SurfaceHeight)
	{
		return;
	}

	FDamageInfo Damage;
	Damage.Amount = DamagePerSecond * LavaCheckIntervalSeconds;
	Damage.DamageInstigator = this;
	Damage.SourceTag = Test1Tags::Effect_Fire;
	Stats->ApplyDamage(Damage);
}
