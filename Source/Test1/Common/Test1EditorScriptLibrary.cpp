#include "Common/Test1EditorScriptLibrary.h"

#include "Engine/StaticMesh.h"
#include "NavAreas/NavArea_Null.h"
#include "NavCollision.h"

bool UTest1EditorScriptLibrary::MakeMeshNavmeshBlocker(UStaticMesh* Mesh)
{
#if WITH_EDITOR
	UNavCollision* NavCollision = Mesh ? Cast<UNavCollision>(Mesh->GetNavCollision()) : nullptr;
	if (!NavCollision)
	{
		return false;
	}
	NavCollision->Modify();
	NavCollision->AreaClass = UNavArea_Null::StaticClass();
	Mesh->MarkPackageDirty();
	return true;
#else
	return false;
#endif
}
