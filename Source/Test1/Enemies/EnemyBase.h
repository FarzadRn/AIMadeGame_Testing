// EnemyBase.h
// AEnemyBase: the one enemy class. Every type (Melee, Ranged, Magic, Boss variants) is a
// DT_EnemyTypes row on it (see Docs/GDD.md, Enemies, and Enemies/EnemyTypes.h).
//
// - Setup: the EnemyType row sets scale, stats (on UStatsComponent, Team Enemy) and move speed
//   at BeginPlay. Spawners (Phase 5) may call SetEnemyType / SetStrength / SetWaveNumber before
//   FinishSpawning; Strength multiplies health and damage.
// - Attack: TryAttack starts a windup, then hits directly (Melee, if the target is still in range)
//   or fires the row's projectile (Projectile). Driven by AEnemyAIController.
// - Death: collision and movement off, drops go straight to the player (any distance, any killer);
//   orbs (OrbDrops: health, mana) are left on the ground instead,
//   bosses roll the Mythical armor chance, the body shrinks to half size, then it vanishes after
//   the row's CorpseSeconds.
// - Blueprint hooks for visuals: OnAttackStarted, OnDied, OnDropsCollected, OnMythicalArmorDropped.
// - Rows with bShowHealthBar get a camera-facing health bar (UEnemyHealthBarWidget); all other
//   enemies get a tiny thin one that shows once they are hurt (UEnemyThinHealthBarWidget).
// - Look: a camera-facing sprite (SpriteMaterial, a texture with alpha) sized to the capsule.
// - Debuff visuals follow the active effects: flames while on fire, sparks while electrocuted.
//   When a sprite is set, the Blueprint's own mesh parts are hidden and lose their collision; hits
//   use SpriteHitbox instead: an upright capsule SpriteHitboxScale times the sprite's size. The sprite
//   always faces the camera and a capsule looks the same from every side, so they always match.
// - Wave enemies get the wave overlay material (ApplyWaveOverlay). With a sprite, the overlay
//   becomes the sprite material's Glow parameter instead.
//   Every sprite enemy has a faint base glow (1/6 of the wave glow) so it is never fully invisible.
// - Co-op: the server runs the AI, attacks, damage and drops. The type row and wave number
//   replicate (clients build the same sprite and glow), health and debuffs come through the Stats
//   component, and death (shrink, bar and visuals off) plays on every client.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Engine/DataTable.h"
#include "Enemies/EnemyTypes.h"
#include "EnemyBase.generated.h"

class APawn;
class UMaterialInterface;
class UMaterialBillboardComponent;
class UPointLightComponent;
class UCapsuleComponent;
class UMaterialInstanceDynamic;
class UStatsComponent;
class UWidgetComponent;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnEnemyDiedNative, AEnemyBase* /*Enemy*/);

UCLASS(Abstract)
class TEST1_API AEnemyBase : public ACharacter
{
	GENERATED_BODY()

public:
	AEnemyBase();

	// --- Spawn setup (call before BeginPlay) ---

	void SetEnemyType(const FDataTableRowHandle& NewEnemyType) { EnemyType = NewEnemyType; }
	void SetStrength(float NewStrength) { Strength = FMath::Max(NewStrength, 0.f); }

	/** Extra health on top of Strength (co-op wave bosses). Call before FinishSpawning. */
	void SetHealthMultiplier(float NewMultiplier) { HealthMultiplier = FMath::Max(NewMultiplier, 0.f); }
	void SetWaveNumber(int32 NewWaveNumber) { WaveNumber = NewWaveNumber; }

	/** Puts the wave glow on every mesh of this enemy (call after spawning). */
	void ApplyWaveOverlay(UMaterialInterface* OverlayMaterial);


	/** Fired once when this enemy dies (the spawner counts enemies and waves with it). */
	FOnEnemyDiedNative OnEnemyDied;

	// --- Queries ---

	const FEnemyTypeRow* GetEnemyType() const;
	const FDataTableRowHandle& GetEnemyTypeHandle() const { return EnemyType; }

	UFUNCTION(BlueprintPure, Category = "Enemy")
	UStatsComponent* GetStatsComponent() const { return Stats; }

	/** 0 for normal enemies; the wave number for wave enemies. */
	UFUNCTION(BlueprintPure, Category = "Enemy")
	int32 GetWaveNumber() const { return WaveNumber; }

	UFUNCTION(BlueprintPure, Category = "Enemy")
	bool IsWaveEnemy() const { return WaveNumber > 0; }

	UFUNCTION(BlueprintPure, Category = "Enemy")
	bool IsDead() const;

	float GetAttackRange() const;
	float GetAggroRange() const;

	/** Distance from this enemy's capsule to the closest point of the target's collision bounds. */
	bool IsInAttackRange(const AActor& Target) const;

	/** True while a windup is in progress. */
	bool IsAttacking() const;

	/** Starts an attack on Target if the cooldown allows. Returns true if one started. */
	bool TryAttack(AActor* Target);

	/** Stops moving and attacking for Seconds (a powered spike trap). A longer stun replaces a shorter one. */
	void Stun(float Seconds);
	bool IsStunned() const;

protected:
	/** Keeps every mesh on the enemy from cutting holes in the navmesh it walks on. */
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	UFUNCTION(BlueprintImplementableEvent, Category = "Enemy")
	void OnAttackStarted(AActor* Target);

	UFUNCTION(BlueprintImplementableEvent, Category = "Enemy")
	void OnDied(AActor* Killer);

	/** Fired once on death with what the player received (empty drops are left out). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Enemy")
	void OnDropsCollected(APawn* Collector, const TArray<FEnemyDropResult>& Drops);

	UFUNCTION(BlueprintImplementableEvent, Category = "Enemy")
	void OnMythicalArmorDropped(APawn* Collector);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStatsComponent> Stats;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UMaterialBillboardComponent> Sprite;

	/** Query-only hit shape matching the sprite (gun traces, melee, turrets). Off without a sprite. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UCapsuleComponent> SpriteHitbox;

	/** Camera-facing look (masked material with Texture, Glow and GlowColor parameters). Empty = keep the mesh parts. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look")
	TObjectPtr<UMaterialInterface> SpriteMaterial;

	/** Sprite width divided by its height (the height is the capsule height times SpriteHeightScale). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look", meta = (ClampMin = "0.1"))
	float SpriteWidthToHeight = 0.75f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look", meta = (ClampMin = "0.1"))
	float SpriteHeightScale = 1.1f;

	/** Hitbox size relative to the sprite (1.02 = 2% bigger, so shots right at its outline still count). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look", meta = (ClampMin = "0.5"))
	float SpriteHitboxScale = 1.02f;

	/** DT_EnemyTypes row. Set per Blueprint, or per placed/spawned enemy to use another variant. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "Enemy", meta = (RowType = "/Script/Test1.EnemyTypeRow"))
	FDataTableRowHandle EnemyType;


private:
	void ApplyEnemyType();
	void CreateHealthBar();
	void SetupSprite();

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SpriteMaterialInstance;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialBillboardComponent> BurnSprite;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialBillboardComponent> ElectricSprite;

	/** Blue light on an electrocuted enemy, so the debuff is easy to see in the dark. */
	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> ElectricGlow;

	/** Shows or hides the debuff visuals to match the active effects (on fire, electrocuted). */
	void UpdateStatusVisuals();
	void DropOrbs(const FEnemyTypeRow& Type, const APawn* Killer);
	UMaterialBillboardComponent* MakeStatusSprite(const TCHAR* MaterialPath, float WidthScale, float HeightScale, float HeightOffset, float Brightness = 1.f);

	UFUNCTION()
	void UpdateHealthBar(float CurrentHealth, float MaxHealth);

	double StunnedUntil = 0.0;

	/** Thin bar (normal enemies, shown once hurt) instead of the always-on boss bar. */
	bool bThinHealthBar = false;

	/** Big bar for rows with bShowHealthBar, thin bar for the rest. */
	UPROPERTY(Transient)
	TObjectPtr<UWidgetComponent> HealthBarComponent;
	void ResolveAttack();
	void FireProjectile(const FEnemyTypeRow& Type, AActor& Target, const struct FDamageInfo& DamageInfo);
	void GrantDrops(const FEnemyTypeRow& Type, APawn* Killer);

	UFUNCTION()
	void HandleDeath(AActor* Killer);

	/** Death look: shrink to half size over a moment, keeping the feet on the floor. */
	void UpdateDeathShrink();

	float Strength = 1.f;
	float HealthMultiplier = 1.f;
	UPROPERTY(Replicated)
	int32 WaveNumber = 0;

	FTimerHandle DeathShrinkTimerHandle;
	float DeathShrinkElapsed = 0.f;
	float DeathStartScale = 1.f;
	float DeathFeetZ = 0.f;

	double NextAttackTime = 0.0;
	TWeakObjectPtr<AActor> AttackTarget;
	FTimerHandle AttackWindupTimerHandle;
};
