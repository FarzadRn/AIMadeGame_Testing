// Test1EditorScriptLibrary.h
// UTest1EditorScriptLibrary: small helpers for the editor Python scripts in Scripts/ (art pass)
// where the engine's Python API cannot reach a setting. Editor builds only; does nothing in a game.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Test1EditorScriptLibrary.generated.h"

class UStaticMesh;

UCLASS()
class TEST1_API UTest1EditorScriptLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Sets the Null nav area on the mesh's nav collision. With "is dynamic obstacle" on (set from
	 *  Python), the whole collision shape is cut out of the navmesh: nothing walkable on top or under.
	 *  Returns false without nav collision. */
	UFUNCTION(BlueprintCallable, Category = "Test1|Editor Scripting")
	static bool MakeMeshNavmeshBlocker(UStaticMesh* Mesh);
};
