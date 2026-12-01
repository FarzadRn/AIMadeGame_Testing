// DebugDraw.h
// Switch for placeholder attack visuals while testing, toggled with the console command
// Test1.DrawAttacks (development builds only; always off in shipping).
// When on: turret shots draw a yellow line, flame tower bursts draw an orange cone, and enemies
// with a damage-over-time effect show a colored sphere (orange Fire, red Bleed, green Poison).
// Real effects (Niagara) replace these later.

#pragma once

#include "CoreMinimal.h"

namespace Test1Debug
{
	TEST1_API bool IsDrawAttacksEnabled();
}
