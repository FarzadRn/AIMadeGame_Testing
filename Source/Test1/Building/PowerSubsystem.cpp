#include "Building/PowerSubsystem.h"

#include "Building/PowerGenerator.h"
#include "Engine/World.h"

UPowerSubsystem* UPowerSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UPowerSubsystem>() : nullptr;
}

void UPowerSubsystem::RegisterGenerator(APowerGenerator& Generator)
{
	Generators.AddUnique(&Generator);
	Generator.SetRingVisible(bRingsVisible);
	OnPowerChanged.Broadcast();
}

void UPowerSubsystem::UnregisterGenerator(APowerGenerator& Generator)
{
	Generators.Remove(&Generator);
	Generators.RemoveAll([](const TWeakObjectPtr<APowerGenerator>& Entry) { return !Entry.IsValid(); });
	OnPowerChanged.Broadcast();
}

bool UPowerSubsystem::IsPowered(const FVector& Location, const APowerGenerator* Ignore) const
{
	for (const TWeakObjectPtr<APowerGenerator>& Entry : Generators)
	{
		const APowerGenerator* Generator = Entry.Get();
		if (Generator && Generator != Ignore
			&& FVector::DistSquared2D(Location, Generator->GetActorLocation()) <= FMath::Square(Generator->GetPowerRadius()))
		{
			return true;
		}
	}
	return false;
}

void UPowerSubsystem::SetRingsVisible(bool bVisible)
{
	bRingsVisible = bVisible;
	for (const TWeakObjectPtr<APowerGenerator>& Entry : Generators)
	{
		if (APowerGenerator* Generator = Entry.Get())
		{
			Generator->SetRingVisible(bVisible);
		}
	}
}
