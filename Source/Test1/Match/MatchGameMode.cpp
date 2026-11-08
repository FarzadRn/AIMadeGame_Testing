#include "Match/MatchGameMode.h"

#include "Test1.h"
#include "Engine/Engine.h"
#include "Match/Core.h"
#include "Player/PlayerCharacter.h"

AMatchGameMode::AMatchGameMode()
{
	// BP_MatchGameMode overrides this with BP_PlayerCharacter.
	DefaultPawnClass = APlayerCharacter::StaticClass();
}

void AMatchGameMode::StartPlay()
{
	Super::StartPlay();
	LoosePickupSpawning::SpawnAll(*GetWorld(), LoosePickupSpawns);
}

void AMatchGameMode::RegisterCore(ACore* InCore)
{
	if (Core.IsValid() && Core.Get() != InCore)
	{
		UE_LOG(LogTest1, Warning, TEXT("More than one Core in the level; using %s."), *GetNameSafe(InCore));
	}
	Core = InCore;
}

void AMatchGameMode::HandlePlayerDeath(APlayerCharacter* DeadPlayer, AActor* Killer)
{
	UE_LOG(LogTest1, Warning, TEXT("Defeat: %s was killed by %s."), *GetNameSafe(DeadPlayer), *GetNameSafe(Killer));

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 10.f, FColor::Red, TEXT("DEFEAT"));
	}
}
