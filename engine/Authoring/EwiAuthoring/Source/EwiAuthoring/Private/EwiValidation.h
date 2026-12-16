// Editor-only headless validation entry; uses no GUI placement or installed game modules.
#pragma once
bool ValidateEwiPresentation();

class UClass;
namespace Ewi { UClass* CreateHubFixture(); }
