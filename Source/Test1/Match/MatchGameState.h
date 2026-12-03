// MatchGameState.h
// AMatchGameState: the match state the whole team shares (see Docs/GDD.md, Multiplayer).
//
// - The team pool: Wood, Stone and Iron (Resource.*) belong to the team, not to one player.
//   UResourcesComponent reads and spends them here; ammo stays on each player.
// - Defense Workshop purchases: bought once for the whole team. UCraftingComponent applies each
//   purchase's effects to every player (OnDefenseUpgradeBought).
// Changes happen on the server only. Both lists replicate to every client, whose OnReps compare old
// and new values and fire the same events the server fired, so HUDs and menus work on every machine.
// Solo play uses it the same way. MP4 adds the match clock, wave number and Core health here.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "GameplayTagContainer.h"
#include "Items/PurchaseCount.h"
#include "Resources/ResourceCost.h"
#include "MatchGameState.generated.h"

DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnTeamResourceChangedSignature, const FGameplayTag& /*ResourceTag*/, float /*NewAmount*/, float /*Delta*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnDefenseUpgradeBoughtSignature, FName /*RowName*/);

UCLASS()
class TEST1_API AMatchGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	/** Null outside a match (main menu). */
	static AMatchGameState* Get(const UObject* WorldContextObject);

	/** True for tags kept in the team pool (Resource.*). */
	static bool IsTeamResource(const FGameplayTag& ResourceTag);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// --- Team pool ---

	float GetTeamResource(const FGameplayTag& ResourceTag) const { return Test1Resources::GetAmount(TeamResources, ResourceTag); }

	/** Server only. Returns the amount added. */
	float AddTeamResource(const FGameplayTag& ResourceTag, float Amount);

	/** Server only. Returns false (and changes nothing) if the pool has less. */
	bool SpendTeamResource(const FGameplayTag& ResourceTag, float Amount);

	FOnTeamResourceChangedSignature OnTeamResourceChanged;

	// --- Defense Workshop ---

	int32 GetDefensePurchaseCount(FName RowName) const { return Test1Purchases::GetCount(DefensePurchases, RowName); }
	const TArray<FPurchaseCount>& GetDefensePurchases() const { return DefensePurchases; }

	/** Server only: counts one purchase and fires OnDefenseUpgradeBought. */
	void AddDefensePurchase(FName RowName);

	/** Fires once per purchase, on the server and on every client. */
	FOnDefenseUpgradeBoughtSignature OnDefenseUpgradeBought;

private:
	UFUNCTION()
	void OnRep_TeamResources(const TArray<FResourceAmount>& OldTeamResources);

	UFUNCTION()
	void OnRep_DefensePurchases(const TArray<FPurchaseCount>& OldDefensePurchases);

	UPROPERTY(ReplicatedUsing = OnRep_TeamResources)
	TArray<FResourceAmount> TeamResources;

	UPROPERTY(ReplicatedUsing = OnRep_DefensePurchases)
	TArray<FPurchaseCount> DefensePurchases;
};
