#pragma once
// The reserve of the sub-menus (equipment, orbment, status, shops) also shows the characters who are
// not in the party, to look at them and change what they wear. Nothing is written in the party nor in the save: only the menu's own lists change.
#include "rules.h"

namespace menu {

// Who to add, first ones first. Those already in the party are left out when a sub-menu opens.
void SetAway(const rules::Party& ids);

bool InstallHooks();

}  // namespace menu
