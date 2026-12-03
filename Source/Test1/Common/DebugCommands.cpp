// DebugCommands.cpp
// Console cheats for testing (development builds only):
//   Test1.Wood n, Test1.Stone n, Test1.Iron n   give the player that resource
//   Test1.Resource n                            gives n of Wood, Stone and Iron
//   Test1.PauseTime                             freezes or unfreezes enemies, spawning and the
//                                               match clock; the player keeps moving and acting
//   Test1.DrawAttacks                           shows or hides placeholder attack visuals (DebugDraw.h)
//   Test1.GiveGuns [slot]                       owns every gun with 200 ammo each, selects a slot
//   Test1.HoldFire                              starts or stops firing the selected gun (or casting, as a Mage)
//   Test1.SelectSpell slot                      selects a known spell (Mage)
//   Test1.ShowTalents                           opens the talent screen in the main menu
//   Test1.AutoAim                               toggles turning toward the closest enemy (automated tests)
//   Test1.DelayedShot [seconds] [ui]            takes a screenshot after a delay (visual checks; ui = with HUD)
//   Test1.PlaceBuilding Row [forward] [right]   places a DT_Buildings row for free, meters from the player
//   Test1.BuildMode                             enters or leaves build mode (shows power rings)
//   Test1.PlaceAimed                            places the selected building like a left click in build mode
//   Test1.Craft n                               crafts option n (0-based) of the Craft tab, like a click
//   Test1.DownPlayer n                          host: brings player n (0 = host) to 0 health (co-op: downed)
//   Test1.Revive                                starts or stops holding E on the nearest downed teammate
//   Test1.NextWave                              host: starts the next wave now
//   Test1.HostLobby [LevelId]                   hosts a co-op game (first level by default) like Host co-op
//   Test1.JoinFirstLobby                        searches and joins the first game found, like Join co-op
//   Test1.LobbyClass Gunner|Mage                picks a class in the lobby
//   Test1.LobbyReady                            toggles Ready in the lobby
//   Test1.LobbyStart                            host: Start match in the lobby
//   Test1.LobbyStatus                           logs the lobby players, classes and Ready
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

#include "Test1.h"
#include "Common/Test1GameplayTags.h"
#include "Building/BuildComponent.h"
#include "Building/BuildingBase.h"
#include "Common/Test1Settings.h"
#include "Engine/DataTable.h"
#include "Combat/RangedAttackComponent.h"
#include "Combat/SpellCasterComponent.h"
#include "Enemies/EnemyBase.h"
#include "UI/MainMenuWidget.h"
#include "UObject/UObjectIterator.h"
#include "EngineUtils.h"
#include "Stats/StatsComponent.h"
#include "Player/PlayerCharacter.h"
#include "Items/CraftingComponent.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"
#include "Containers/Ticker.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Match/MatchGameMode.h"
#include "Player/MatchPlayerController.h"
#include "Player/ReviveComponent.h"
#include "Match/MatchGameState.h"
#include "GameFramework/PlayerState.h"
#include "Resources/ResourcesComponent.h"
#include "Lobby/LobbyGameState.h"
#include "Lobby/LobbyPlayerController.h"
#include "Lobby/LobbyPlayerState.h"
#include "Meta/MetaProgressionSubsystem.h"
#include "Online/CoopSessionSubsystem.h"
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
		if (World->GetNetMode() == NM_Client)
		{
			UE_LOG(LogTest1, Warning, TEXT("Resource cheats only work on the host (the team pool lives on the server)."));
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

	FAutoConsoleCommandWithWorldAndArgs PlaceBuildingCommand(
		TEXT("Test1.PlaceBuilding"),
		TEXT("Test1.PlaceBuilding Row [forward] [right]: places that DT_Buildings row for free, meters from the player along the world axes nearest to their view (snapped to the grid)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const APawn* Player = World ? UGameplayStatics::GetPlayerPawn(World, 0) : nullptr;
			UDataTable* Table = UTest1Settings::Get().BuildingTable.LoadSynchronous();
			const FName RowName = Args.IsEmpty() ? NAME_None : FName(*Args[0]);
			const FBuildingRow* Row = Table ? Table->FindRow<FBuildingRow>(RowName, TEXT("PlaceBuilding")) : nullptr;
			if (!Player || !Row || !Row->BuildingClass)
			{
				return;
			}
			const float Forward = Args.Num() > 1 ? FCString::Atof(*Args[1]) * 100.f : 300.f;
			const float Right = Args.Num() > 2 ? FCString::Atof(*Args[2]) * 100.f : 0.f;
			const float Cell = UTest1Settings::Get().BuildGridCellCm;
			const FRotator Yaw(0.f, FMath::RoundToFloat(Player->GetControlRotation().Yaw / 90.f) * 90.f, 0.f);
			FVector Spot = Player->GetActorLocation() + Yaw.RotateVector(FVector(Forward, Right, 0.f));
			Spot.X = FMath::GridSnap(Spot.X, Cell);
			Spot.Y = FMath::GridSnap(Spot.Y, Cell);
			FHitResult Floor;
			if (World->LineTraceSingleByChannel(Floor, Spot + FVector(0.f, 0.f, 300.f), Spot - FVector(0.f, 0.f, 1000.f), ECC_Visibility))
			{
				Spot = Floor.ImpactPoint;
			}
			FDataTableRowHandle Handle;
			Handle.DataTable = Table;
			Handle.RowName = RowName;
			const ABuildingBase* Defaults = Row->BuildingClass.GetDefaultObject();
			const FTransform Transform(Yaw, Spot + Yaw.RotateVector(Defaults->GetPivotOffset()));
			if (ABuildingBase* Building = World->SpawnActorDeferred<ABuildingBase>(Row->BuildingClass, Transform, const_cast<APawn*>(Player)))
			{
				Building->SetBuildingRow(Handle);
				Building->FinishSpawning(Transform);
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs LaterCommand(
		TEXT("Test1.Later"),
		TEXT("Test1.Later seconds command...: runs a console command after a real-time delay, in whatever game world is open then (survives joining a server; for automated tests)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld*)
		{
			if (Args.Num() < 2)
			{
				return;
			}
			const float DelaySeconds = FCString::Atof(*Args[0]);
			const FString Command = FString::Join(TArrayView<const FString>(Args).RightChop(1), TEXT(" "));
			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Command](float)
			{
				for (const FWorldContext& Context : GEngine->GetWorldContexts())
				{
					if (UWorld* World = Context.World(); World && World->IsGameWorld())
					{
						GEngine->Exec(World, *Command);
						break;
					}
				}
				return false;
			}), DelaySeconds);
		}));

	FAutoConsoleCommandWithWorld NetStatusCommand(
		TEXT("Test1.NetStatus"),
		TEXT("Test1.NetStatus: logs this game's net mode and every player character it knows (multiplayer tests)."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			static const TCHAR* NetModeNames[] = { TEXT("Standalone"), TEXT("DedicatedServer"), TEXT("ListenServer"), TEXT("Client") };
			int32 Count = 0;
			for (TActorIterator<APlayerCharacter> It(World); It; ++It, ++Count)
			{
				const UStatsComponent* Stats = It->FindComponentByClass<UStatsComponent>();
				UE_LOG(LogTest1, Display, TEXT("NetStatus player %s at %s, health %.0f, %s."), *It->GetName(),
					*It->GetActorLocation().ToCompactString(), Stats ? Stats->GetCurrentHealth() : -1.f,
					It->IsLocallyControlled() ? TEXT("local") : TEXT("remote"));
			}
			UE_LOG(LogTest1, Display, TEXT("NetStatus %s: %d player characters."), NetModeNames[FMath::Clamp<int32>(World->GetNetMode(), 0, 3)], Count);

			if (const AMatchGameState* MatchGameState = AMatchGameState::Get(World))
			{
				UE_LOG(LogTest1, Display, TEXT("NetStatus match: %.0f s, state %d, waves started %d, cleared %d, enemies left %d, points %d, Core %s."),
					MatchGameState->GetMatchSeconds(), static_cast<int32>(MatchGameState->GetMatchState()), MatchGameState->GetWavesStarted(),
					MatchGameState->GetWavesCleared(), MatchGameState->GetEnemiesRemaining(), MatchGameState->GetPointsEarned(),
					MatchGameState->GetCore() ? TEXT("known") : TEXT("unknown"));
			}

			// What this machine's own player sees of the team pool and its own ammo.
			const APawn* Player = UGameplayStatics::GetPlayerPawn(World, 0);
			if (const UResourcesComponent* Resources = Player ? Player->FindComponentByClass<UResourcesComponent>() : nullptr)
			{
				int32 Buildings = 0;
				for (TActorIterator<ABuildingBase> It(World); It; ++It)
				{
					++Buildings;
				}
				UE_LOG(LogTest1, Display, TEXT("NetStatus resources: Wood %.0f, Stone %.0f, Iron %.0f, pickaxe %d, armor %d; %d buildings."),
					Resources->GetResourceAmount(Test1Tags::Resource_Wood), Resources->GetResourceAmount(Test1Tags::Resource_Stone),
					Resources->GetResourceAmount(Test1Tags::Resource_Iron), Resources->GetPickaxeLevel(), Resources->GetArmorTier(), Buildings);
			}
		}));

	FAutoConsoleCommandWithWorld BuildModeCommand(
		TEXT("Test1.BuildMode"),
		TEXT("Test1.BuildMode: enters or leaves build mode."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			const APawn* Player = World ? UGameplayStatics::GetPlayerPawn(World, 0) : nullptr;
			if (UBuildComponent* Build = Player ? Player->FindComponentByClass<UBuildComponent>() : nullptr)
			{
				Build->IsInBuildMode() ? Build->ExitBuildMode() : (void)Build->EnterBuildMode();
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs DownPlayerCommand(
		TEXT("Test1.DownPlayer"),
		TEXT("Test1.DownPlayer n: host only; brings player n (0 = host) to 0 health (downed in co-op)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const AGameStateBase* GameState = World && World->GetNetMode() != NM_Client ? World->GetGameState() : nullptr;
			const int32 Index = Args.IsEmpty() ? 0 : FCString::Atoi(*Args[0]);
			const APawn* Pawn = GameState && GameState->PlayerArray.IsValidIndex(Index) ? GameState->PlayerArray[Index]->GetPawn() : nullptr;
			if (UStatsComponent* Stats = Pawn ? Pawn->FindComponentByClass<UStatsComponent>() : nullptr)
			{
				FDamageInfo DamageInfo;
				DamageInfo.Amount = 1000000.f;
				Stats->ApplyDamage(DamageInfo);
			}
		}));

	FAutoConsoleCommandWithWorld NextWaveCommand(
		TEXT("Test1.NextWave"),
		TEXT("Test1.NextWave: host only; starts the next wave now."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			if (AMatchGameMode* MatchGameMode = World ? World->GetAuthGameMode<AMatchGameMode>() : nullptr)
			{
				MatchGameMode->StartNextWaveForTesting();
			}
		}));

	FAutoConsoleCommandWithWorld ReviveCommand(
		TEXT("Test1.Revive"),
		TEXT("Test1.Revive: starts or stops holding E on the nearest downed teammate (co-op)."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			const APawn* Player = World ? UGameplayStatics::GetPlayerPawn(World, 0) : nullptr;
			UReviveComponent* Revive = Player ? Player->FindComponentByClass<UReviveComponent>() : nullptr;
			if (!Revive)
			{
				return;
			}
			if (Revive->IsReviving())
			{
				Revive->StopReviving();
			}
			else if (APawn* Teammate = Revive->FindDownedTeammate())
			{
				UE_LOG(LogTest1, Display, TEXT("Test1.Revive: holding E on %s."), *Teammate->GetName());
				Revive->StartReviving(Teammate);
			}
			else
			{
				UE_LOG(LogTest1, Display, TEXT("Test1.Revive: no downed teammate in reach."));
			}
		}));

	FAutoConsoleCommandWithWorld PlaceAimedCommand(
		TEXT("Test1.PlaceAimed"),
		TEXT("Test1.PlaceAimed: places the selected building where the build preview is (build mode)."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			const APawn* Player = World ? UGameplayStatics::GetPlayerPawn(World, 0) : nullptr;
			if (UBuildComponent* Build = Player ? Player->FindComponentByClass<UBuildComponent>() : nullptr)
			{
				Build->TryPlaceSelected();
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs CraftCommand(
		TEXT("Test1.Craft"),
		TEXT("Test1.Craft n: crafts option n (0-based) of the crafting table's Craft tab, like clicking its card."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const APawn* Player = World ? UGameplayStatics::GetPlayerPawn(World, 0) : nullptr;
			UCraftingComponent* Crafting = Player ? Player->FindComponentByClass<UCraftingComponent>() : nullptr;
			const TArray<FCraftOption> Options = Crafting ? Crafting->GetCraftOptions() : TArray<FCraftOption>();
			const int32 Index = Args.IsEmpty() ? 0 : FCString::Atoi(*Args[0]);
			if (Options.IsValidIndex(Index))
			{
				UE_LOG(LogTest1, Display, TEXT("Test1.Craft: requesting %s."), *Options[Index].Name.ToString());
				Crafting->RequestCraft(Options[Index]);
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs GiveGunsCommand(
		TEXT("Test1.GiveGuns"),
		TEXT("Test1.GiveGuns [slot]: owns every gun with 200 ammo each; optionally selects the gun in that slot (1-5)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			APlayerCharacter* Player = World ? Cast<APlayerCharacter>(UGameplayStatics::GetPlayerPawn(World, 0)) : nullptr;
			UCraftingComponent* Crafting = Player ? Player->FindComponentByClass<UCraftingComponent>() : nullptr;
			if (Crafting)
			{
				// Both go through the server, in order (same actor), so a co-op client can use it too.
				Crafting->ServerGiveAllGunsForTesting(200.f);
				if (!Args.IsEmpty())
				{
					Player->SelectSlotForTesting(FCString::Atoi(*Args[0]));
				}
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs HoldFireCommand(
		TEXT("Test1.HoldFire"),
		TEXT("Test1.HoldFire: starts or stops firing the selected gun, or casting the selected spell as a Mage (testing without a mouse)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			static bool bFiring = false;
			bFiring = !bFiring;
			if (APlayerCharacter* PlayerCharacter = World ? Cast<APlayerCharacter>(UGameplayStatics::GetPlayerPawn(World, 0)) : nullptr)
			{
				PlayerCharacter->SetRangedAttackHeldForTesting(bFiring);
			}
		}));

	// Test1.AutoAim: every 0.1 s the player turns toward the closest living enemy (automated tests).
	FTimerHandle AutoAimTimerHandle;

	void AimAtClosestEnemy(TWeakObjectPtr<UWorld> WeakWorld)
	{
		UWorld* World = WeakWorld.Get();
		APlayerController* Controller = World ? UGameplayStatics::GetPlayerController(World, 0) : nullptr;
		const APawn* Player = Controller ? Controller->GetPawn() : nullptr;
		if (!Player)
		{
			return;
		}
		const AEnemyBase* Closest = nullptr;
		float ClosestDistanceSquared = TNumericLimits<float>::Max();
		for (TActorIterator<AEnemyBase> It(World); It; ++It)
		{
			const UStatsComponent* Stats = It->FindComponentByClass<UStatsComponent>();
			const float DistanceSquared = FVector::DistSquared(It->GetActorLocation(), Player->GetActorLocation());
			if (Stats && !Stats->IsDead() && DistanceSquared < ClosestDistanceSquared)
			{
				Closest = *It;
				ClosestDistanceSquared = DistanceSquared;
			}
		}
		if (Closest)
		{
			FVector Eye;
			FRotator Unused;
			Player->GetActorEyesViewPoint(Eye, Unused);
			Controller->SetControlRotation((Closest->GetActorLocation() - Eye).Rotation());
		}
	}

	FAutoConsoleCommandWithWorldAndArgs AutoAimCommand(
		TEXT("Test1.AutoAim"),
		TEXT("Test1.AutoAim: toggles turning the player toward the closest enemy every 0.1 s (automated tests)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			if (!World)
			{
				return;
			}
			FTimerManager& Timers = World->GetTimerManager();
			if (Timers.IsTimerActive(AutoAimTimerHandle))
			{
				Timers.ClearTimer(AutoAimTimerHandle);
				return;
			}
			Timers.SetTimer(AutoAimTimerHandle, FTimerDelegate::CreateLambda([WeakWorld = TWeakObjectPtr<UWorld>(World)]()
			{
				AimAtClosestEnemy(WeakWorld);
			}), 0.1f, true);
		}));

	FAutoConsoleCommandWithWorldAndArgs ShowTalentsCommand(
		TEXT("Test1.ShowTalents"),
		TEXT("Test1.ShowTalents: opens the talent screen in the main menu (automated screenshots)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			for (TObjectIterator<UMainMenuWidget> It; It; ++It)
			{
				if (It->GetWorld() == World)
				{
					It->HandleTalentsClicked();
				}
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs SelectSpellCommand(
		TEXT("Test1.SelectSpell"),
		TEXT("Test1.SelectSpell slot: selects the known spell in that slot (1-5), as a Mage."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const APawn* Player = World ? UGameplayStatics::GetPlayerPawn(World, 0) : nullptr;
			if (USpellCasterComponent* Caster = Player ? Player->FindComponentByClass<USpellCasterComponent>() : nullptr)
			{
				Caster->SelectSlot(Args.IsEmpty() ? 1 : FCString::Atoi(*Args[0]));
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs DelayedShotCommand(
		TEXT("Test1.DelayedShot"),
		TEXT("Test1.DelayedShot seconds [ui]: takes a 1600x900 HighResShot after the delay (automated visual checks); with ui, a normal screenshot including the HUD."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (!World)
			{
				return;
			}
			FTimerHandle Handle;
			TWeakObjectPtr<UWorld> WeakWorld(World);
			// "ui" as the second argument: a normal screenshot with the HUD (window resolution).
			const bool bWithUI = Args.Num() > 1 && Args[1].Equals(TEXT("ui"), ESearchCase::IgnoreCase);
			World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda([WeakWorld, bWithUI]()
			{
				// Through the player controller's console, so the game viewport handles the shot.
				APlayerController* Controller = WeakWorld.IsValid() ? UGameplayStatics::GetPlayerController(WeakWorld.Get(), 0) : nullptr;
				if (Controller)
				{
					Controller->ConsoleCommand(bWithUI ? TEXT("Shot showui") : TEXT("HighResShot 1600x900"));
				}
			}), Args.IsEmpty() ? 2.f : FCString::Atof(*Args[0]), false);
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

	// --- Co-op lobby ---

	FAutoConsoleCommandWithWorldAndArgs HostLobbyCommand(
		TEXT("Test1.HostLobby"),
		TEXT("Test1.HostLobby [LevelId]: hosts a co-op game on that DT_Levels row (default: the first) and opens the lobby."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UCoopSessionSubsystem* Sessions = UCoopSessionSubsystem::Get(World);
			const UMetaProgressionSubsystem* Meta = World ? World->GetGameInstance()->GetSubsystem<UMetaProgressionSubsystem>() : nullptr;
			const TArray<FName> Levels = Meta ? Meta->GetVisibleLevels() : TArray<FName>();
			if (Sessions && (Args.Num() > 0 || Levels.Num() > 0))
			{
				Sessions->HostLobby(Args.Num() > 0 ? FName(*Args[0]) : Levels[0]);
			}
		}));

	FAutoConsoleCommandWithWorld JoinFirstLobbyCommand(
		TEXT("Test1.JoinFirstLobby"),
		TEXT("Test1.JoinFirstLobby: searches for co-op games and joins the first one found."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			UCoopSessionSubsystem* Sessions = UCoopSessionSubsystem::Get(World);
			if (!Sessions)
			{
				return;
			}
			TSharedRef<FDelegateHandle> Handle = MakeShared<FDelegateHandle>();
			*Handle = Sessions->OnLobbiesFound.AddLambda([Sessions, Handle](const TArray<FCoopLobbyInfo>& Lobbies)
			{
				// Copy first: removing this binding destroys the lambda and its captures.
				UCoopSessionSubsystem* const SessionsCopy = Sessions;
				const FDelegateHandle HandleCopy = *Handle;
				SessionsCopy->OnLobbiesFound.Remove(HandleCopy);
				UE_LOG(LogTest1, Log, TEXT("JoinFirstLobby: %d game(s) found."), Lobbies.Num());
				if (Lobbies.Num() > 0)
				{
					SessionsCopy->JoinLobby(0);
				}
			});
			Sessions->FindLobbies();
		}));

	FAutoConsoleCommandWithWorldAndArgs LobbyClassCommand(
		TEXT("Test1.LobbyClass"),
		TEXT("Test1.LobbyClass Gunner|Mage: picks a class in the co-op lobby."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (ALobbyPlayerController* Controller = Cast<ALobbyPlayerController>(UGameplayStatics::GetPlayerController(World, 0)))
			{
				Controller->RequestSetClass(Args.Num() > 0 && Args[0] == TEXT("Mage") ? ETalentBranch::Mage : ETalentBranch::Gunner);
			}
		}));

	FAutoConsoleCommandWithWorld LobbyReadyCommand(
		TEXT("Test1.LobbyReady"),
		TEXT("Test1.LobbyReady: toggles Ready in the co-op lobby."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			ALobbyPlayerController* Controller = Cast<ALobbyPlayerController>(UGameplayStatics::GetPlayerController(World, 0));
			if (const ALobbyPlayerState* Me = Controller ? Controller->GetPlayerState<ALobbyPlayerState>() : nullptr)
			{
				Controller->RequestSetReady(!Me->IsReady());
			}
		}));

	FAutoConsoleCommandWithWorld LobbyStartCommand(
		TEXT("Test1.LobbyStart"),
		TEXT("Test1.LobbyStart: host only; Start match in the co-op lobby."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			if (ALobbyPlayerController* Controller = Cast<ALobbyPlayerController>(UGameplayStatics::GetPlayerController(World, 0)))
			{
				Controller->RequestStartMatch();
			}
		}));

	FAutoConsoleCommandWithWorld LobbyStatusCommand(
		TEXT("Test1.LobbyStatus"),
		TEXT("Test1.LobbyStatus: logs the co-op lobby's level and players."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			const ALobbyGameState* LobbyGameState = ALobbyGameState::Get(World);
			if (!LobbyGameState)
			{
				UE_LOG(LogTest1, Log, TEXT("LobbyStatus: not in a lobby."));
				return;
			}
			UE_LOG(LogTest1, Log, TEXT("LobbyStatus: level %s, everyone ready: %d"), *LobbyGameState->GetLevelId().ToString(), LobbyGameState->IsEveryoneReady());
			for (const ALobbyPlayerState* Player : LobbyGameState->GetLobbyPlayers())
			{
				UE_LOG(LogTest1, Log, TEXT("LobbyStatus:   %s host=%d class=%s ready=%d"), *Player->GetPlayerName(), Player->IsHost(),
					Player->GetPlayerClass() == ETalentBranch::Mage ? TEXT("Mage") : TEXT("Gunner"), Player->IsReady());
			}
		}));
}

#endif
