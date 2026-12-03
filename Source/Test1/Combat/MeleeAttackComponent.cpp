#include "Combat/MeleeAttackComponent.h"

#include "Common/FeedbackSubsystem.h"
#include "Test1.h"
#include "Combat/DamageEffectTypes.h"
#include "Common/CombatMath.h"
#include "Common/Test1GameplayTags.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameplayTagAssetInterface.h"
#include "Items/MeleeFormTypes.h"
#include "Stats/StatsComponent.h"
#include "TimerManager.h"
#include "Net/UnrealNetwork.h"

namespace
{
	const FGameplayTagContainer& GetMeleeContextTags()
	{
		static const FGameplayTagContainer MeleeContext(Test1Tags::Weapon_Melee.GetTag());
		return MeleeContext;
	}
}

UMeleeAttackComponent::UMeleeAttackComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UMeleeAttackComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UMeleeAttackComponent, CurrentForm, COND_OwnerOnly);
}

void UMeleeAttackComponent::BeginPlay()
{
	Super::BeginPlay();

	OwnerStats = GetOwner() ? GetOwner()->FindComponentByClass<UStatsComponent>() : nullptr;

	if (!GetCurrentForm())
	{
		UE_LOG(LogTest1, Warning, TEXT("%s: no valid melee form assigned (set CurrentForm to a DT_MeleeForms row)."), *GetNameSafe(GetOwner()));
	}
}

void UMeleeAttackComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(SwingTimerHandle);
	}
	Super::EndPlay(EndPlayReason);
}

const FMeleeFormRow* UMeleeAttackComponent::GetCurrentForm() const
{
	return CurrentForm.IsNull() ? nullptr : CurrentForm.GetRow<FMeleeFormRow>(TEXT("UMeleeAttackComponent::GetCurrentForm"));
}

void UMeleeAttackComponent::SetMeleeForm(const FDataTableRowHandle& NewForm)
{
	CurrentForm = NewForm;
	OnMeleeFormChanged.Broadcast();
}

void UMeleeAttackComponent::StartAttacking()
{
	bWantsToAttack = true;
	if (!GetWorld()->GetTimerManager().IsTimerActive(SwingTimerHandle))
	{
		TrySwing();
	}
}

void UMeleeAttackComponent::StopAttacking()
{
	// The pending timer is kept so a quick re-press cannot bypass the swing cooldown;
	// TrySwing simply does nothing when it fires while not attacking.
	bWantsToAttack = false;
}

void UMeleeAttackComponent::TrySwing()
{
	const FMeleeFormRow* Form = GetCurrentForm();
	if (!bWantsToAttack || !Form || (OwnerStats && OwnerStats->IsDead()))
	{
		return;
	}

	UWorld* World = GetWorld();
	const double Now = World->GetTimeSeconds();
	const double SecondsUntilReady = NextSwingAllowedTime - Now;
	if (SecondsUntilReady > KINDA_SMALL_NUMBER)
	{
		World->GetTimerManager().SetTimer(SwingTimerHandle, this, &UMeleeAttackComponent::TrySwing, SecondsUntilReady, false);
		return;
	}

	PerformSwing(*Form);

	const float SwingInterval = GetSwingIntervalSeconds(*Form);
	NextSwingAllowedTime = Now + SwingInterval;
	World->GetTimerManager().SetTimer(SwingTimerHandle, this, &UMeleeAttackComponent::TrySwing, SwingInterval, false);
}

void UMeleeAttackComponent::PerformSwing(const FMeleeFormRow& Form)
{
	if (UFeedbackSubsystem* Feedback = UFeedbackSubsystem::Get(this))
	{
		Feedback->PlaySound(ETest1Sound::MeleeSwing, FVector::ZeroVector, false, GetOwner());
	}

	TArray<UStatsComponent*> Targets;
	FindTargets(Form, Targets);

	for (UStatsComponent* Target : Targets)
	{
		DamageTarget(*Target);
	}

	OnSwing.Broadcast(Targets.Num());
}

void UMeleeAttackComponent::FindTargets(const FMeleeFormRow& Form, TArray<UStatsComponent*>& OutTargets) const
{
	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	if (!Owner || !World)
	{
		return;
	}

	const FGameplayTagContainer& Context = GetMeleeContextTags();
	const float Range = OwnerStats ? OwnerStats->ApplyModifiers(Test1Tags::Stat_AttackRange, Form.RangeCm, Context) : Form.RangeCm;
	const float ArcAngle = OwnerStats ? OwnerStats->ApplyModifiers(Test1Tags::Stat_MeleeArcAngle, Form.ArcAngleDegrees, Context) : Form.ArcAngleDegrees;
	const float MinDotToHit = FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(ArcAngle, 1.f, 360.f) * 0.5f));
	const ECombatTeam OwnerTeam = OwnerStats ? OwnerStats->GetTeam() : ECombatTeam::Neutral;

	FVector EyeLocation;
	FRotator EyeRotation;
	Owner->GetActorEyesViewPoint(EyeLocation, EyeRotation);
	const FVector AimDirection = EyeRotation.Vector();

	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(MeleeSwing), false, Owner);
	World->OverlapMultiByObjectType(Overlaps, EyeLocation, FQuat::Identity,
		FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects),
		FCollisionShape::MakeSphere(Range), QueryParams);

	UStatsComponent* BestSingleTarget = nullptr;
	float BestSingleTargetDot = -1.f;
	const bool bHitAllInArc = HasSwingAreaUnlocked();

	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* HitActor = Overlap.GetActor();
		UStatsComponent* TargetStats = HitActor ? HitActor->FindComponentByClass<UStatsComponent>() : nullptr;
		if (!TargetStats || !TargetStats->CanBeDamagedBy(OwnerTeam) || OutTargets.Contains(TargetStats))
		{
			continue;
		}

		// Aim at the hit component's center so large targets are judged by their middle.
		const FVector TargetPoint = Overlap.GetComponent() ? Overlap.GetComponent()->Bounds.Origin : HitActor->GetActorLocation();
		const float DotToTarget = FVector::DotProduct(AimDirection, (TargetPoint - EyeLocation).GetSafeNormal());
		if (DotToTarget < MinDotToHit)
		{
			continue;
		}

		if (bHitAllInArc)
		{
			OutTargets.Add(TargetStats);
		}
		else if (DotToTarget > BestSingleTargetDot)
		{
			BestSingleTarget = TargetStats;
			BestSingleTargetDot = DotToTarget;
		}
	}

	if (!bHitAllInArc && BestSingleTarget)
	{
		OutTargets.Add(BestSingleTarget);
	}
}

void UMeleeAttackComponent::DamageTarget(UStatsComponent& Target) const
{
	const FMeleeFormRow* Form = GetCurrentForm();
	if (!Form)
	{
		return;
	}

	const FGameplayTagContainer& Context = GetMeleeContextTags();
	float ModifiedDamage = Form->BaseDamage;
	float CritChance = 0.f;
	float CritMultiplier = 1.f;
	if (OwnerStats)
	{
		ModifiedDamage = OwnerStats->ApplyModifiers(Test1Tags::Stat_Damage, Form->BaseDamage, Context);
		CritChance = OwnerStats->GetStatValue(Test1Tags::Stat_CritChance, Context);
		CritMultiplier = OwnerStats->GetStatValue(Test1Tags::Stat_CritMultiplier, Context);
	}

	FDamageInfo DamageInfo;
	DamageInfo.DamageInstigator = GetOwner();
	DamageInfo.SourceTag = Test1Tags::Weapon_Melee;
	DamageInfo.Amount = CombatMath::RollOutgoingDamage(ModifiedDamage, CritChance, CritMultiplier, DamageInfo.bIsCrit);
	Target.ApplyDamage(DamageInfo);
	Target.ApplyDamageEffectRows(OnHitEffects, GetOwner());
}

float UMeleeAttackComponent::GetSwingIntervalSeconds(const FMeleeFormRow& Form) const
{
	const float SwingsPerSecond = OwnerStats
		? OwnerStats->ApplyModifiers(Test1Tags::Stat_AttackSpeed, Form.SwingsPerSecond, GetMeleeContextTags())
		: Form.SwingsPerSecond;
	return 1.f / FMath::Max(SwingsPerSecond, 0.1f);
}

bool UMeleeAttackComponent::HasSwingAreaUnlocked() const
{
	const IGameplayTagAssetInterface* TagOwner = Cast<IGameplayTagAssetInterface>(GetOwner());
	return TagOwner && TagOwner->HasMatchingGameplayTag(Test1Tags::Mechanic_Melee_SwingArea);
}
