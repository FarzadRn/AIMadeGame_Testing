#include "Items/CraftingComponent.h"

#include "Test1.h"
#include "Combat/MeleeAttackComponent.h"
#include "Common/Test1GameplayTags.h"
#include "Common/Test1Settings.h"
#include "Engine/DataTable.h"
#include "GameplayTagAssetInterface.h"
#include "Building/BuildComponent.h"
#include "Items/ArmorFormTypes.h"
#include "Items/DefenseUpgradeTypes.h"
#include "Combat/RangedAttackComponent.h"
#include "Player/PlayerCharacter.h"
#include "Items/GunTypes.h"
#include "Items/MeleeFormTypes.h"
#include "Match/MatchGameState.h"
#include "Net/UnrealNetwork.h"
#include "Resources/PickaxeTypes.h"
#include "Resources/ResourcesComponent.h"
#include "Stats/StatsComponent.h"

namespace
{
	FText Text(const FString& String)
	{
		return FText::FromString(String);
	}


	const UDataTable* ArmorTable()
	{
		return UTest1Settings::Get().ArmorFormTable.LoadSynchronous();
	}

	const UDataTable* GunTable()
	{
		return UTest1Settings::Get().GunTable.LoadSynchronous();
	}

	const UDataTable* GunUpgradeTable()
	{
		return UTest1Settings::Get().GunUpgradeTable.LoadSynchronous();
	}

	/** The lowest-tier craftable row above CurrentTier, with its row name. */
	template <typename RowType>
	const RowType* FindNextCraftable(const UDataTable* Table, int32 CurrentTier, FName& OutRowName)
	{
		const RowType* Best = nullptr;
		if (Table)
		{
			Table->ForeachRow<RowType>(TEXT("FindNextCraftable"), [&](const FName& RowName, const RowType& Row)
			{
				if (Row.bCraftable && Row.Tier > CurrentTier && (!Best || Row.Tier < Best->Tier))
				{
					Best = &Row;
					OutRowName = RowName;
				}
			});
		}
		return Best;
	}

	FCraftOption MakeMaxedOption(ECraftOptionType Type, const FString& Category)
	{
		FCraftOption Option;
		Option.Type = Type;
		Option.Category = Text(Category);
		Option.Name = Text(TEXT("Maxed"));
		Option.bMaxed = true;
		return Option;
	}
}

UCraftingComponent::UCraftingComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UCraftingComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UCraftingComponent, OwnedGuns, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UCraftingComponent, UpgradePurchases, COND_OwnerOnly);
}

void UCraftingComponent::BeginPlay()
{
	Super::BeginPlay();

	// Changes that replicate on other components (melee form, armor, pickaxe) refresh the menus too.
	if (GetOwnerRole() != ROLE_Authority)
	{
		if (UMeleeAttackComponent* Melee = GetMelee())
		{
			Melee->OnMeleeFormChanged.AddUniqueDynamic(this, &UCraftingComponent::OnRep_CraftingState);
		}
		if (UResourcesComponent* Resources = GetResources())
		{
			Resources->OnArmorChanged.AddUObject(this, &UCraftingComponent::OnRep_CraftingState);
		}
	}

	// Team Defense Workshop purchases: the ones already bought (a late joiner), then each new one.
	// On a client the game state can arrive after this component.
	auto BindToGameState = [this](AGameStateBase* GameState)
	{
		AMatchGameState* MatchGameState = Cast<AMatchGameState>(GameState);
		if (!MatchGameState || DefenseBoughtHandle.IsValid())
		{
			return;
		}
		for (const FPurchaseCount& Purchase : MatchGameState->GetDefensePurchases())
		{
			for (int32 Index = 0; Index < Purchase.Count; ++Index)
			{
				HandleDefenseUpgradeBought(Purchase.RowName);
			}
		}
		DefenseBoughtHandle = MatchGameState->OnDefenseUpgradeBought.AddUObject(this, &UCraftingComponent::HandleDefenseUpgradeBought);
	};
	if (GetWorld()->GetGameState())
	{
		BindToGameState(GetWorld()->GetGameState());
	}
	else
	{
		GameStateSetHandle = GetWorld()->GameStateSetEvent.AddLambda(BindToGameState);
	}
}

void UCraftingComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AMatchGameState* GameState = AMatchGameState::Get(this))
	{
		GameState->OnDefenseUpgradeBought.Remove(DefenseBoughtHandle);
	}
	GetWorld()->GameStateSetEvent.Remove(GameStateSetHandle);
	Super::EndPlay(EndPlayReason);
}

UMeleeAttackComponent* UCraftingComponent::GetMelee() const
{
	return GetOwner() ? GetOwner()->FindComponentByClass<UMeleeAttackComponent>() : nullptr;
}

UResourcesComponent* UCraftingComponent::GetResources() const
{
	return GetOwner() ? GetOwner()->FindComponentByClass<UResourcesComponent>() : nullptr;
}

bool UCraftingComponent::OwnsGun(const FGameplayTag& GunTag) const
{
	return OwnedGuns.HasTagExact(GunTag);
}

bool UCraftingComponent::HasUnlocked(const FGameplayTag& Tag) const
{
	const IGameplayTagAssetInterface* TagOwner = Cast<IGameplayTagAssetInterface>(GetOwner());
	return TagOwner && TagOwner->HasMatchingGameplayTag(Tag);
}

// --- Options ---

TArray<FCraftOption> UCraftingComponent::GetCraftOptions() const
{
	TArray<FCraftOption> Options;
	AddMeleeOption(Options);
	AddArmorOption(Options);
	AddPickaxeOption(Options);
	AddGunOptions(Options);
	return Options;
}

void UCraftingComponent::AddMeleeOption(TArray<FCraftOption>& Options) const
{
	const UMeleeAttackComponent* Melee = GetMelee();
	if (!Melee)
	{
		return;
	}

	const FMeleeFormRow* Current = Melee->GetCurrentForm();
	const FString Category = FString::Printf(TEXT("Melee: %s"), Current ? *Current->DisplayName.ToString() : TEXT("Fist"));

	FName NextRowName;
	const FMeleeFormRow* Next = FindNextCraftable<FMeleeFormRow>(Melee->GetMeleeFormHandle().DataTable, Current ? Current->Tier : 0, NextRowName);
	if (!Next)
	{
		Options.Add(MakeMaxedOption(ECraftOptionType::MeleeForm, Category));
		return;
	}

	FCraftOption& Option = Options.AddDefaulted_GetRef();
	Option.Type = ECraftOptionType::MeleeForm;
	Option.RowName = NextRowName;
	Option.Category = Text(Category);
	Option.Name = Next->DisplayName;
	Option.Detail = Text(FString::Printf(TEXT("Damage %.0f to %.0f"), Current ? Current->BaseDamage : 0.f, Next->BaseDamage));
	Option.Costs = Next->CraftCosts;
}

void UCraftingComponent::AddArmorOption(TArray<FCraftOption>& Options) const
{
	const UResourcesComponent* Resources = GetResources();
	if (!Resources)
	{
		return;
	}

	const FString CurrentName = Resources->GetArmorTier() > 0 ? Resources->GetArmorName().ToString() : TEXT("None");
	const FString Category = FString::Printf(TEXT("Armor: %s"), *CurrentName);

	FName NextRowName;
	const FArmorFormRow* Next = FindNextCraftable<FArmorFormRow>(ArmorTable(), Resources->GetArmorTier(), NextRowName);
	if (!Next)
	{
		Options.Add(MakeMaxedOption(ECraftOptionType::ArmorForm, Category));
		return;
	}

	FCraftOption& Option = Options.AddDefaulted_GetRef();
	Option.Type = ECraftOptionType::ArmorForm;
	Option.RowName = NextRowName;
	Option.Category = Text(Category);
	Option.Name = Next->DisplayName;
	Option.Detail = Text(FString::Printf(TEXT("Armor %.0f to %.0f"), Resources->GetArmorPoints(), Next->ArmorPoints));
	Option.Costs = Next->CraftCosts;
}

void UCraftingComponent::AddPickaxeOption(TArray<FCraftOption>& Options) const
{
	const UResourcesComponent* Resources = GetResources();
	if (!Resources)
	{
		return;
	}

	const FPickaxeLevelRow* Current = Resources->FindPickaxeLevel(Resources->GetPickaxeLevel());
	const FString CurrentName = Current && !Current->DisplayName.IsEmpty() ? Current->DisplayName.ToString() : TEXT("None");
	const FString Category = FString::Printf(TEXT("Pickaxe: %s"), *CurrentName);

	const FPickaxeLevelRow* Next = Resources->FindPickaxeLevel(Resources->GetPickaxeLevel() + 1);
	if (!Next)
	{
		Options.Add(MakeMaxedOption(ECraftOptionType::PickaxeLevel, Category));
		return;
	}

	FCraftOption& Option = Options.AddDefaulted_GetRef();
	Option.Type = ECraftOptionType::PickaxeLevel;
	Option.Category = Text(Category);
	Option.Name = Next->DisplayName.IsEmpty() ? Text(FString::Printf(TEXT("Level %d"), Next->Level)) : Next->DisplayName;
	Option.Detail = Text(FString::Printf(TEXT("Harvest %.0f, yield %.0f"), Next->HarvestDamage, Next->HarvestYield));
	Option.Costs = Next->CraftCosts;
}

void UCraftingComponent::AddGunOptions(TArray<FCraftOption>& Options) const
{
	const UDataTable* Table = GunTable();
	const UResourcesComponent* Resources = GetResources();
	if (!Table || !Resources)
	{
		return;
	}

	Table->ForeachRow<FGunRow>(TEXT("AddGunOptions"), [&](const FName& RowName, const FGunRow& Gun)
	{
		if (!HasUnlocked(Gun.GunTag))
		{
			return;
		}

		FCraftOption& Option = Options.AddDefaulted_GetRef();
		Option.RowName = RowName;
		if (OwnsGun(Gun.GunTag))
		{
			const FString AmmoName = Test1Tags::GetShortName(Gun.AmmoTag);
			Option.Type = ECraftOptionType::Ammo;
			Option.Category = Text(FString::Printf(TEXT("Ammo: %s (have %d)"), *AmmoName, FMath::FloorToInt(Resources->GetResourceAmount(Gun.AmmoTag))));
			Option.Name = Text(FString::Printf(TEXT("+%d %s"), Gun.GetAmmoPerCraft(), *AmmoName));
			Option.Detail = Gun.AmmoPerCraft > 0
				? Text(FString::Printf(TEXT("%d rounds for the %s"), Gun.AmmoPerCraft, *Gun.DisplayName.ToString()))
				: Text(FString::Printf(TEXT("One %s magazine"), *Gun.DisplayName.ToString()));
			Option.Costs = Gun.MagazineCraftCosts;
		}
		else
		{
			Option.Type = ECraftOptionType::Gun;
			Option.Category = Text(TEXT("Guns"));
			Option.Name = Gun.DisplayName;
			Option.Detail = Text(FString::Printf(TEXT("Damage %.0f, magazine %d"), Gun.Damage, Gun.MagazineSize));
			Option.Costs = Gun.CraftCosts;
		}
	});
}

TArray<FCraftOption> UCraftingComponent::GetUpgradeOptions() const
{
	TArray<FCraftOption> Options;
	const UDataTable* Table = GunUpgradeTable();
	if (!Table)
	{
		return Options;
	}

	Table->ForeachRow<FGunUpgradeRow>(TEXT("GetUpgradeOptions"), [&](const FName& RowName, const FGunUpgradeRow& Upgrade)
	{
		if (!OwnsGun(Upgrade.WeaponTag) && !(Upgrade.WeaponTag.MatchesTag(Test1Tags::Spell) && HasUnlocked(Upgrade.WeaponTag)))
		{
			return;
		}

		const int32 BoughtCount = Test1Purchases::GetCount(UpgradePurchases, RowName);

		FCraftOption& Option = Options.AddDefaulted_GetRef();
		Option.Type = ECraftOptionType::GunUpgrade;
		Option.RowName = RowName;
		Option.Category = Text(FString::Printf(TEXT("%s (%d/%d)"), *Test1Tags::GetShortName(Upgrade.WeaponTag), BoughtCount, Upgrade.MaxPurchases));
		Option.Name = Upgrade.DisplayName;
		Option.Detail = Upgrade.Description;
		Option.Costs = Upgrade.Costs;
		Option.bMaxed = BoughtCount >= Upgrade.MaxPurchases;
	});
	return Options;
}

// --- Crafting ---

void UCraftingComponent::RequestCraft(const FCraftOption& Option)
{
	if (GetOwnerRole() == ROLE_Authority)
	{
		Craft(Option);
	}
	else if (!Option.bMaxed)
	{
		ServerCraft(static_cast<uint8>(Option.Type), Option.RowName);
	}
}

void UCraftingComponent::ServerCraft_Implementation(uint8 Type, FName RowName)
{
	// The server's own list decides price and limits; the client only names the card.
	TArray<FCraftOption> Options = GetCraftOptions();
	Options.Append(GetUpgradeOptions());
	Options.Append(GetDefenseUpgradeOptions());
	const FCraftOption* Option = Options.FindByPredicate([Type, RowName](const FCraftOption& Candidate)
	{
		return static_cast<uint8>(Candidate.Type) == Type && Candidate.RowName == RowName && !Candidate.bMaxed;
	});
	if (Option)
	{
		Craft(*Option);
	}
	else
	{
		UE_LOG(LogTest1, Warning, TEXT("%s asked to craft %s (type %d), which isn't available."), *GetNameSafe(GetOwner()), *RowName.ToString(), Type);
	}
}

bool UCraftingComponent::Craft(const FCraftOption& Option)
{
	UResourcesComponent* Resources = GetResources();
	if (GetOwnerRole() != ROLE_Authority || Option.bMaxed || !Resources || !Resources->SpendAll(Option.Costs))
	{
		return false;
	}

	const bool bApplied = ApplyOption(Option);
	UE_LOG(LogTest1, Log, TEXT("%s crafted %s."), *GetNameSafe(GetOwner()), *Option.Name.ToString());
	OnCraftingChanged.Broadcast();
	return bApplied;
}

bool UCraftingComponent::ApplyOption(const FCraftOption& Option)
{
	UResourcesComponent* Resources = GetResources();
	switch (Option.Type)
	{
	case ECraftOptionType::MeleeForm:
		if (UMeleeAttackComponent* Melee = GetMelee())
		{
			FDataTableRowHandle Form;
			Form.DataTable = Melee->GetMeleeFormHandle().DataTable;
			Form.RowName = Option.RowName;
			Melee->SetMeleeForm(Form);
			return true;
		}
		return false;

	case ECraftOptionType::ArmorForm:
		if (const FArmorFormRow* Armor = ArmorTable() ? ArmorTable()->FindRow<FArmorFormRow>(Option.RowName, TEXT("Craft armor")) : nullptr)
		{
			Resources->SetArmorForm(*Armor);
			return true;
		}
		return false;

	case ECraftOptionType::PickaxeLevel:
		Resources->SetPickaxeLevel(Resources->GetPickaxeLevel() + 1);
		return true;

	case ECraftOptionType::Gun:
	case ECraftOptionType::Ammo:
		if (const FGunRow* Gun = GunTable() ? GunTable()->FindRow<FGunRow>(Option.RowName, TEXT("Craft gun")) : nullptr)
		{
			if (Option.Type == ECraftOptionType::Gun)
			{
				OwnedGuns.AddTag(Gun->GunTag);
				if (URangedAttackComponent* Ranged = GetOwner()->FindComponentByClass<URangedAttackComponent>())
				{
					Ranged->HandleGunCrafted(Option.RowName);
				}
			}
			else
			{
				Resources->AddResource(Gun->AmmoTag, static_cast<float>(Gun->GetAmmoPerCraft()));
			}
			return true;
		}
		return false;

	case ECraftOptionType::GunUpgrade:
		ApplyGunUpgrade(Option.RowName);
		return true;

	case ECraftOptionType::DefenseUpgrade:
		// The team's: the game state tells every player's crafting component (HandleDefenseUpgradeBought).
		if (AMatchGameState* GameState = AMatchGameState::Get(this))
		{
			GameState->AddDefensePurchase(Option.RowName);
			return true;
		}
		return false;
	}
	return false;
}

void UCraftingComponent::ApplyGunUpgrade(FName RowName)
{
	const FGunUpgradeRow* Upgrade = GunUpgradeTable() ? GunUpgradeTable()->FindRow<FGunUpgradeRow>(RowName, TEXT("Craft upgrade")) : nullptr;
	UStatsComponent* OwnerStats = GetOwner() ? GetOwner()->FindComponentByClass<UStatsComponent>() : nullptr;
	if (!Upgrade || !OwnerStats)
	{
		return;
	}

	Test1Purchases::AddOne(UpgradePurchases, RowName);
	for (const FStatModifier& Modifier : Upgrade->Modifiers)
	{
		OwnerStats->AddModifier(Modifier);
	}
}

TArray<FCraftOption> UCraftingComponent::GetDefenseUpgradeOptions() const
{
	TArray<FCraftOption> Options;
	const UDataTable* Table = UTest1Settings::Get().DefenseUpgradeTable.LoadSynchronous();
	if (!Table)
	{
		return Options;
	}

	Table->ForeachRow<FDefenseUpgradeRow>(TEXT("GetDefenseUpgradeOptions"), [&](const FName& RowName, const FDefenseUpgradeRow& Upgrade)
	{
		if (Upgrade.RequiredTag.IsValid() && !HasUnlocked(Upgrade.RequiredTag))
		{
			return;
		}

		const AMatchGameState* GameState = AMatchGameState::Get(this);
		const int32 BoughtCount = GameState ? GameState->GetDefensePurchaseCount(RowName) : 0;

		FCraftOption& Option = Options.AddDefaulted_GetRef();
		Option.Type = ECraftOptionType::DefenseUpgrade;
		Option.RowName = RowName;
		const bool bUnlimited = Upgrade.MaxPurchases <= 0;
		Option.Category = Text(bUnlimited
			? FString::Printf(TEXT("Defense (bought %d)"), BoughtCount)
			: FString::Printf(TEXT("Defense (%d/%d)"), BoughtCount, Upgrade.MaxPurchases));
		Option.Name = Upgrade.DisplayName;
		Option.Detail = Upgrade.Description;
		Option.bMaxed = !bUnlimited && BoughtCount >= Upgrade.MaxPurchases;

		// Price after BoughtCount purchases: base * (1 + growth)^BoughtCount, rounded.
		const float PriceScale = FMath::Pow(1.f + Upgrade.CostGrowthPerPurchase, static_cast<float>(BoughtCount));
		Option.Costs = Upgrade.Costs;
		for (FResourceCost& Cost : Option.Costs)
		{
			Cost.Amount = FMath::RoundToInt(Cost.Amount * PriceScale);
		}
	});
	return Options;
}

void UCraftingComponent::HandleDefenseUpgradeBought(FName RowName)
{
	// Stat modifiers count on the server (buildings read the placer's stats there); the owning client
	// needs unlocked buildings for its build window. Other players' copies on a client need nothing.
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (GetOwnerRole() == ROLE_Authority || (Pawn && Pawn->IsLocallyControlled()))
	{
		ApplyDefenseUpgradeEffects(RowName);
	}
	OnCraftingChanged.Broadcast();
}

void UCraftingComponent::ApplyDefenseUpgradeEffects(FName RowName)
{
	const UDataTable* Table = UTest1Settings::Get().DefenseUpgradeTable.LoadSynchronous();
	const FDefenseUpgradeRow* Upgrade = Table ? Table->FindRow<FDefenseUpgradeRow>(RowName, TEXT("Defense upgrade")) : nullptr;
	APlayerCharacter* Player = Cast<APlayerCharacter>(GetOwner());
	if (!Upgrade || !Player)
	{
		return;
	}

	bool bUnlockedSomething = false;
	for (const FTalentEffect& Effect : Upgrade->Effects)
	{
		if (Effect.EffectType == ETalentEffectType::Unlock)
		{
			Player->AddUnlockedTag(Effect.UnlockTag);
			bUnlockedSomething = true;
		}
		else
		{
			Player->GetStatsComponent()->AddModifier(Effect.StatModifier);
		}
	}

	// An unlocked building appears in the build window right away.
	if (bUnlockedSomething)
	{
		Player->GetBuildComponent()->RefreshAvailableBuildings();
	}
}

void UCraftingComponent::GrantMythicalArmor()
{
	UResourcesComponent* Resources = GetResources();
	const UDataTable* Table = ArmorTable();
	if (GetOwnerRole() != ROLE_Authority || !Resources || !Table)
	{
		return;
	}

	const FArmorFormRow* Mythical = nullptr;
	Table->ForeachRow<FArmorFormRow>(TEXT("GrantMythicalArmor"), [&Mythical](const FName&, const FArmorFormRow& Row)
	{
		if (!Row.bCraftable && (!Mythical || Row.Tier > Mythical->Tier))
		{
			Mythical = &Row;
		}
	});

	if (!Mythical)
	{
		UE_LOG(LogTest1, Warning, TEXT("Mythical armor dropped, but DT_ArmorForms has no non-craftable row."));
		return;
	}
	Resources->SetArmorForm(*Mythical);
	OnCraftingChanged.Broadcast();
}

void UCraftingComponent::ServerGiveAllGunsForTesting_Implementation(float AmmoEach)
{
#if !UE_BUILD_SHIPPING
	const UDataTable* Table = GunTable();
	UResourcesComponent* Resources = GetResources();
	URangedAttackComponent* Ranged = GetOwner() ? GetOwner()->FindComponentByClass<URangedAttackComponent>() : nullptr;
	if (!Table || !Resources || !Ranged)
	{
		return;
	}
	Table->ForeachRow<FGunRow>(TEXT("GiveAllGunsForTesting"), [&](const FName& RowName, const FGunRow& Gun)
	{
		if (!OwnsGun(Gun.GunTag))
		{
			OwnedGuns.AddTag(Gun.GunTag);
			Ranged->HandleGunCrafted(RowName);
		}
		Resources->AddResource(Gun.AmmoTag, AmmoEach, false);
	});
	OnCraftingChanged.Broadcast();
#endif
}
