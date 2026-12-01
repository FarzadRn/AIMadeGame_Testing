// DebugCommands.cpp
// Console cheats for testing (development builds only):
//   Test1.Wood n, Test1.Stone n, Test1.Iron n   give the player that resource
//   Test1.Resource n                            gives n of Wood, Stone and Iron
//   Test1.PauseTime                             freezes or unfreezes enemies, spawning and the
//                                               match clock; the player keeps moving and acting
//   Test1.DrawAttacks                           shows or hides placeholder attack visuals (DebugDraw.h)
// Talent cheats (Test1.AddTalentPoints, Test1.ResetSave) live in MetaProgressionSubsystem.cpp.

#include "CoreMinimal.h"
#include "Common/DebugDraw.h"

namespace
{
	bool bDrawAttacks = false;
}

bool Test1Debug::IsDrawAttacksEnabled()
{
#if UE_BUILD_SHIPPING
	return false;
#else
	return bDrawAttacks;
#endif
}

#if !UE_BUILD_SHIPPING

#include "Common/Test1GameplayTags.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Match/MatchGameMode.h"
#include "Player/MatchPlayerController.h"
#include "Resources/ResourcesComponent.h"
#include "UI/MatchHUDWidget.h"

namespace
{
	constexpr float DefaultResourceCheatAmount = 100.f;

	void GiveResources(UWorld* World, const TArray<FString>& Args, TConstArrayView<FGameplayTag> ResourceTags)
	{
		const APawn* Player = World ? UGameplayStatics::GetPlayerPawn(World, 0) : nullptr;
		UResourcesComponent* Resources = Player ? Player->FindComponentByClass<UResourcesComponent>() : nullptr;
		if (!Resources)
		{
			return;
		}

		const float Amount = Args.IsEmpty() ? DefaultResourceCheatAmount : FCString::Atof(*Args[0]);
		for (const FGameplayTag& ResourceTag : ResourceTags)
		{
			Resources->AddResource(ResourceTag, Amount);
		}
	}

	FAutoConsoleCommandWithWorldAndArgs WoodCommand(
		TEXT("Test1.Wood"),
		TEXT("Test1.Wood n: gives the player n Wood."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			GiveResources(World, Args, {FGameplayTag(Test1Tags::Resource_Wood)});
		}));

	FAutoConsoleCommandWithWorldAndArgs StoneCommand(
		TEXT("Test1.Stone"),
		TEXT("Test1.Stone n: gives the player n Stone."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			GiveResources(World, Args, {FGameplayTag(Test1Tags::Resource_Stone)});
		}));

	FAutoConsoleCommandWithWorldAndArgs IronCommand(
		TEXT("Test1.Iron"),
		TEXT("Test1.Iron n: gives the player n Iron."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			GiveResources(World, Args, {FGameplayTag(Test1Tags::Resource_Iron)});
		}));

	FAutoConsoleCommandWithWorldAndArgs ResourceCommand(
		TEXT("Test1.Resource"),
		TEXT("Test1.Resource n: gives the player n Wood, n Stone and n Iron."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			GiveResources(World, Args, {FGameplayTag(Test1Tags::Resource_Wood), FGameplayTag(Test1Tags::Resource_Stone), FGameplayTag(Test1Tags::Resource_Iron)});
		}));

	FAutoConsoleCommandWithWorldAndArgs PauseTimeCommand(
		TEXT("Test1.PauseTime"),
		TEXT("Test1.PauseTime: freezes or unfreezes enemies, spawning and the match clock. The player keeps acting."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			AMatchGameMode* MatchGameMode = World ? World->GetAuthGameMode<AMatchGameMode>() : nullptr;
			if (!MatchGameMode)
			{
				return;
			}
			MatchGameMode->SetEnemiesFrozen(!MatchGameMode->AreEnemiesFrozen());

			const AMatchPlayerController* Controller = Cast<AMatchPlayerController>(UGameplayStatics::GetPlayerController(World, 0));
			if (Controller && Controller->GetHUDWidget())
			{
				Controller->GetHUDWidget()->ShowMessage(MatchGameMode->AreEnemiesFrozen() ? TEXT("Enemies frozen") : TEXT("Enemies unfrozen"));
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs DrawAttacksCommand(
		TEXT("Test1.DrawAttacks"),
		TEXT("Test1.DrawAttacks: shows or hides placeholder visuals for turret shots, flame cones and burning enemies."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			bDrawAttacks = !bDrawAttacks;
			const AMatchPlayerController* Controller = Cast<AMatchPlayerController>(UGameplayStatics::GetPlayerController(World, 0));
			if (Controller && Controller->GetHUDWidget())
			{
				Controller->GetHUDWidget()->ShowMessage(bDrawAttacks ? TEXT("Attack visuals on") : TEXT("Attack visuals off"));
			}
		}));
}

#endif
