#include "Match/LavaPool.h"

#include "Common/Test1GameplayTags.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Character.h"
#include "Common/PlayerQueries.h"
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
	for (APawn* Pawn : Test1Players::GetLivingPlayerPawns(this))
	{
		if (const ACharacter* Player = Cast<ACharacter>(Pawn))
		{
			BurnIfInside(*Player);
		}
	}
}

void ALavaPool::BurnIfInside(const ACharacter& Player)
{
	const FVector Offset = Player.GetActorLocation() - GetActorLocation();
	const float Distance = Offset.Size2D();
	const float FeetHeight = Offset.Z - Player.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	if (Distance < InnerRadius || Distance > OuterRadius || FeetHeight > SurfaceHeight)
	{
		return;
	}

	FDamageInfo Damage;
	Damage.Amount = DamagePerSecond * LavaCheckIntervalSeconds;
	Damage.DamageInstigator = this;
	Damage.SourceTag = Test1Tags::Effect_Fire;
	Player.FindComponentByClass<UStatsComponent>()->ApplyDamage(Damage);
}
