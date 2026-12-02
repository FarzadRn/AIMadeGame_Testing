// NetRelayComponent.h
// UNetRelayComponent: the server's line to one player's game in co-op (Docs/GDD.md, Multiplayer).
// Lives on AMatchPlayerController. Gameplay runs on the server; what a client must see or hear but
// is not a replicated actor goes through here: sounds and effects, tracers, lightning bolts, the
// look of rockets and fireballs, and the damage numbers of that player's own hits.
//
// Gameplay code does not call the RPCs itself: the visual's own static spawn function shows it
// locally and calls ForEachRemoteClient, which skips the listen-server host (the server is its game).
// In solo play there are no remote clients, so nothing is sent.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Combat/ExplosiveProjectile.h"
#include "Common/FeedbackSubsystem.h"
#include "GameplayTagContainer.h"
#include "NetRelayComponent.generated.h"

class UMaterialInterface;
class UStatsComponent;
struct FDamageInfo;

UCLASS(ClassGroup = (Test1))
class TEST1_API UNetRelayComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNetRelayComponent();

	/** Server only: calls Function for every connected client's relay. Does nothing on clients and in solo play. */
	static void ForEachRemoteClient(const UWorld& World, TFunctionRef<void(UNetRelayComponent&)> Function);

	UFUNCTION(Client, Unreliable)
	void ClientPlayFeedback(const FFeedbackEvent& Event);

	UFUNCTION(Client, Unreliable)
	void ClientShowTracer(FVector_NetQuantize Start, FVector_NetQuantize End);

	UFUNCTION(Client, Unreliable)
	void ClientShowLightning(const TArray<FVector_NetQuantize>& Points, UMaterialInterface* Material, FLinearColor LightColor);

	/** A rocket or fireball's look only: it flies and flashes, the server's copy does the damage. */
	UFUNCTION(Client, Unreliable)
	void ClientShowProjectile(AActor* Shooter, FVector_NetQuantize Start, FVector_NetQuantizeNormal Direction, float Speed, float Range, const FExplosiveProjectileLook& Look);

	/** This player hurt something: replays the damage event locally (HUD damage numbers). */
	UFUNCTION(Client, Unreliable)
	void ClientShowDamageDealt(UStatsComponent* Target, float DamageTaken, bool bCrit, FGameplayTag SourceTag);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Server: forwards damage dealt by this client's pawn to it. */
	void HandleDamageDealt(const UStatsComponent* Target, const FDamageInfo& DamageInfo, float DamageTaken);

	FDelegateHandle DamageHandle;
};
