// Fake-host tests for bounded visual bootstrap; these do not load or simulate Unreal objects.
#include "../mods/EnemyWaveNativeProbe/PresentationBootstrap.h"
#include "../mods/EnemyWaveNativeProbe/ModHubRegistration.h"
#include "../mods/EnemyWaveNativeProbe/ActiveWorld.h"
#include <cwchar>
#include <cstdio>

namespace {
int worlds[12]{}, classToken = 0, actorToken = 0;
void* world = nullptr;
bool cached = false, loadFails = false, spawnFails = false, prepareFails = false, refreshFails = false;
bool hubPresent = true;
bool worldIsReady = true, controllerExists = false, badArguments = false;
ewi::WorldRole networkRole = ewi::WorldRole::Authority; // Fake the active World's actual net mode.
unsigned finds = 0, loads = 0, spawns = 0, preparations = 0, refreshCalls = 0;
int searchFunction = 0, refreshFunction = 0;
unsigned hubFinds = 0, hubProcesses = 0;
uint16_t hubParameterSize = 0;
const wchar_t* expectedClass() {
    return world == &worlds[10] ? L"/Game/EnemyWaveIndicator/InitSpacerig.InitSpacerig_C"
        : L"/Game/EnemyWaveIndicator/InitCave.InitCave_C";
}
bool equal(const ewi::WideView* v, const wchar_t* text) {
    return v && v->size == wcslen(text) && wmemcmp(v->data, text, v->size) == 0;
}
void* find(const ewi::WideView* v) {
    ++finds;
    if (equal(v, expectedClass())) return cached ? &classToken : nullptr;
    badArguments = true; return nullptr;
}
void* load(const ewi::WideView* v) {
    ++loads; if (!equal(v, expectedClass())) badArguments = true;
    cached = !loadFails; return cached ? &classToken : nullptr;
}
bool valid(void* v) { return v != nullptr; }
void* currentWorld() { return world; }
ewi::WorldKind worldKind(void* value) {
    return value == &worlds[11] ? ewi::WorldKind::Excluded
        : value == &worlds[10] ? ewi::WorldKind::SpaceRig : ewi::WorldKind::Mission;
}
bool ready(void* value) { if (value != world) badArguments = true; return worldIsReady; }
// Cold-start regression: binding cannot succeed until the entry class and its dependencies are loaded.
bool prepare(void* cls) {
    ++preparations;
    if (!cached || cls != &classToken) badArguments = true;
    return cached && !prepareFails;
}
int viewportToken = 0;
bool viewportMissing = false, bridgeFault = false;
unsigned viewportSearches = 0;
// Drive the viewport reader through the same callback used by the production bootstrap.
ewi::ActiveWorld* viewportReader = nullptr;
uint64_t viewportNow = 0; // Fake monotonic milliseconds for startup and recovery checks.
// A cached viewport can become invalid independently of its current World.
bool validViewport(void* value) { return valid(value) && (value != &viewportToken || !viewportMissing); }
// Match main's clock-bearing active-World callback without requiring a Windows clock.
void* readActiveWorld() { return viewportReader->read(viewportNow); }
void* findViewport(const wchar_t* name) {
    ++viewportSearches;
    if (wcscmp(name, L"GameViewportClient")) badArguments = true;
    return viewportMissing ? nullptr : &viewportToken;
}
ewi::WorldResult worldOf(void* viewport) {
    if (viewport != &viewportToken) badArguments = true;
    return {world, bridgeFault};
}
void* spawn(void* w, void* cls, const ewi::Position3* p) {
    ++spawns;
    if (w != world || cls != &classToken || !preparations || !p || p->x || p->y || p->z) badArguments = true;
    if (spawnFails) return nullptr;
    controllerExists = true;
    return &actorToken;
}
bool controllerReady(void* w) { if (w != world) badArguments = true; return controllerExists; }
// Network role is sampled from the same active World used for actor discovery.
ewi::WorldRole worldRole(void* w) { if (w != world) badArguments = true; return networkRole; }
bool hubReady(void* w) { if (w != world) badArguments = true; return hubPresent; }
bool refresh(void* w) { ++refreshCalls; if (w != world) badArguments = true; return !refreshFails; }
void* findHubFunction(const ewi::WideView* value) {
    ++hubFinds;
    if (equal(value, ewi::ModHubSearchPath)) return &searchFunction;
    if (equal(value, ewi::ModHubRefreshPath)) return &refreshFunction;
    badArguments = true; return nullptr;
}
uint16_t* parameterSize(void*) { return &hubParameterSize; }
bool processHub(void* hub, void* function, void* parameters) {
    if (hub != &actorToken || parameters || (function != &searchFunction && function != &refreshFunction)) badArguments = true;
    if (hubProcesses == 0 && function != &searchFunction) badArguments = true;
    if (hubProcesses == 1 && function != &refreshFunction) badArguments = true;
    ++hubProcesses; return true;
}
void setup(ewi::PresentationBootstrap& p) {
    world = &worlds[0]; cached = loadFails = spawnFails = prepareFails = refreshFails = badArguments = false;
    worldIsReady = true; controllerExists = false;
    networkRole = ewi::WorldRole::Authority;
    finds = loads = spawns = preparations = refreshCalls = 0;
    p.configure({find, load, valid, spawn, currentWorld, worldKind, ready, controllerReady, prepare, refresh, worldRole, hubReady});
}
#define REQUIRE(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)
}
int main() {
    for (bool client : {false, true}) {
        ewi::PresentationBootstrap p; setup(p);
        hubPresent = false;
        if (client) { networkRole = ewi::WorldRole::Client; controllerExists = true; }
        for (unsigned i = 0; i < 100; ++i) p.tick();
        REQUIRE(p.status == 3 && !p.refreshAttempts && !refreshCalls && !p.refreshFailures);
        REQUIRE(spawns == (client ? 0u : 1u) && controllerExists);
        hubPresent = true;
        p.tick(); p.tick();
        REQUIRE(p.status == 3 && refreshCalls == 1 && !badArguments);
        REQUIRE(spawns == (client ? 0u : 1u));
    }
    {
        // Discovery alone is insufficient: the visible Mod Hub pages must be rebuilt afterwards.
        badArguments = false; hubFinds = hubProcesses = 0; hubParameterSize = 0;
        REQUIRE(ewi::rescanAndRefreshModHub({findHubFunction, valid, parameterSize, processHub}, &actorToken));
        REQUIRE(hubFinds == 2 && hubProcesses == 2 && !badArguments);
        hubFinds = hubProcesses = 0; hubParameterSize = 4;
        REQUIRE(!ewi::rescanAndRefreshModHub({findHubFunction, valid, parameterSize, processHub}, &actorToken));
        REQUIRE(hubFinds == 1 && hubProcesses == 0);
    }
    {
        ewi::PresentationBootstrap p; setup(p); world = &worlds[10];
        p.tick();
        REQUIRE(p.kind == ewi::WorldKind::SpaceRig && loads == 1 && preparations == 1 && spawns == 1 && refreshCalls == 1 && !badArguments);
        // A preloaded class from an integration entry still receives the native binding on mission travel.
        world = &worlds[0]; p.tick();
        REQUIRE(p.kind == ewi::WorldKind::Mission && loads == 1 && preparations == 2 && spawns == 2 && !badArguments);
    }
    {
        // Mod Hub may not exist on the first post-spawn callback; retry without duplicating Init.
        ewi::PresentationBootstrap p; setup(p); refreshFails = true;
        p.tick();
        REQUIRE(p.status == 7 && spawns == 1 && refreshCalls == 1);
        refreshFails = false; p.tick();
        REQUIRE(p.status == 3 && p.refreshes == 1 && p.refreshFailures == 1 && refreshCalls == 2 && spawns == 1);
    }
    {
        // A permanently absent Mod Hub has a strict retry cap and never becomes an actor-spawn loop.
        ewi::PresentationBootstrap p; setup(p); refreshFails = true;
        p.tick();
        for (unsigned i = 1; i < ewi::PresentationBootstrap::MaxRefreshAttempts; ++i) p.tick();
        REQUIRE(p.status == 8 && refreshCalls == ewi::PresentationBootstrap::MaxRefreshAttempts && spawns == 1);
        for (int i = 0; i < 100; ++i) p.tick();
        REQUIRE(refreshCalls == ewi::PresentationBootstrap::MaxRefreshAttempts && spawns == 1);
    }
    {
        REQUIRE(ewi::classifyWorldName(L"", 0) == ewi::WorldKind::Excluded);
        const wchar_t* names[] = {
            L"World /Game/Maps/LVL_StartingScreen.LVL_StartingScreen",
            L"World /Game/Maps/UILevels/LVL_Loading_StartMission01.LVL_Loading_StartMission01",
            L"World /Game/Maps/UILevels/LVL_CharacterSelection.LVL_CharacterSelection",
            L"World /Game/Maps/SpaceRig/LVL_SpaceRig.LVL_SpaceRig",
            L"World /Game/Maps/LVL_Procedural.LVL_Procedural"
        };
        for (int i = 0; i < 5; ++i) {
            const auto expected = i < 3 ? ewi::WorldKind::Excluded : i == 3 ? ewi::WorldKind::SpaceRig : ewi::WorldKind::Mission;
            REQUIRE(ewi::classifyWorldName(names[i], wcslen(names[i])) == expected);
            REQUIRE(ewi::classifyWorldName(names[i], wcslen(names[i]) - 1) == ewi::WorldKind::Excluded);
        }
        ewi::PresentationBootstrap p; setup(p); world = &worlds[11];
        for (int i = 0; i < 100; ++i) p.tick();
        REQUIRE(p.status == 6 && !spawns && !loads && p.excluded == 1 && !p.attempted);
        world = &worlds[0]; p.tick();
        REQUIRE(spawns == 1 && p.status == 3);
        world = &worlds[11]; controllerExists = false; p.tick();
        world = &worlds[0]; p.tick();
        REQUIRE(spawns == 2 && p.status == 3 && p.excluded == 2);
    }
    {
        // A persistent viewport changes World during travel; cached registry lookup is not per-frame scanning.
        ewi::ActiveWorld reader; viewportSearches = 0; viewportMissing = bridgeFault = false;
        reader.configure({findViewport, validViewport, worldOf});
        world = &worlds[0]; REQUIRE(reader.read(0) == world);
        for (uint64_t now = 1; now <= 100; ++now) REQUIRE(reader.read(now) == world);
        world = nullptr; REQUIRE(reader.read(101) == nullptr && !reader.disabled);
        world = &worlds[1]; REQUIRE(reader.read(102) == world);
        REQUIRE(reader.changes == 2 && viewportSearches == 1);
        bridgeFault = true; REQUIRE(reader.read(103) == nullptr && reader.faults == 1 && reader.disabled);
        const auto reads = reader.reads; bridgeFault = false;
        REQUIRE(reader.read(104) == nullptr && reader.reads == reads);
    }
    {
        // A viewport created after the startup search budget still starts the full bootstrap.
        ewi::PresentationBootstrap p; setup(p);
        ewi::ActiveWorld reader; viewportMissing = true; viewportSearches = 0;
        reader.configure({findViewport, validViewport, worldOf}); viewportReader = &reader;
        p.configure({find, load, valid, spawn, readActiveWorld, worldKind, ready, controllerReady, prepare, refresh, worldRole, hubReady});
        for (viewportNow = 0; viewportNow < 2000; viewportNow += 250) p.tick();
        REQUIRE(viewportSearches == 8 && !reader.disabled && !reader.reads && !spawns && p.status == 1);
        for (viewportNow = 2000; viewportNow < 6750; viewportNow += 250) p.tick();
        REQUIRE(viewportSearches == 8 && !reader.disabled && !spawns);
        viewportNow = 6750; p.tick();
        REQUIRE(viewportSearches == 9 && !reader.disabled && !spawns);
        viewportMissing = false;
        viewportNow = 11749; p.tick();
        REQUIRE(viewportSearches == 9 && !spawns);
        viewportNow = 11750; p.tick();
        REQUIRE(viewportSearches == 10 && reader.reads == 1 && spawns == 1 && p.status == 3 && !badArguments);

        // A cached viewport remains readable immediately, even within the previous search backoff.
        world = &worlds[1]; viewportNow = 11751; p.tick();
        REQUIRE(viewportSearches == 10 && reader.reads == 2 && reader.changes == 2 && spawns == 2);
        viewportMissing = true; viewportNow = 16750; p.tick();
        REQUIRE(viewportSearches == 11 && reader.reads == 2 && !reader.disabled && p.status == 1);
        viewportMissing = false; viewportNow = 21749; p.tick();
        REQUIRE(viewportSearches == 11 && reader.reads == 2 && spawns == 2);
        viewportNow = 21750; p.tick();
        REQUIRE(viewportSearches == 12 && reader.reads == 3 && spawns == 3 && p.status == 3 && !badArguments);
        viewportReader = nullptr;
    }
    {
        ewi::PresentationBootstrap p; setup(p); worldIsReady = false;
        for (int i = 0; i < 100; ++i) p.tick();
        REQUIRE(finds == 0 && spawns == 0 && p.status == 2);
        worldIsReady = true; p.tick();
        REQUIRE(spawns == 1 && loads == 1 && p.status == 3);
        for (int i = 0; i < 100; ++i) p.tick();
        REQUIRE(spawns == 1 && !badArguments);
        // Class pointers are reacquired, not retained across a world change/GC.
        world = &worlds[1]; cached = false; p.tick();
        REQUIRE(spawns == 2 && loads == 2 && p.spawned == 2);
        for (int i = 2; i < 11; ++i) {
            world = &worlds[i]; controllerExists = false; p.tick();
        }
        world = &worlds[0]; controllerExists = false; p.tick(); // Reuse a historical address after more than eight worlds.
        REQUIRE(p.status == 3 && p.attempted == 12 && spawns == 12 && !badArguments);
    }
    for (int failure = 0; failure < 2; ++failure) {
        ewi::PresentationBootstrap p; setup(p); loadFails = failure == 0; prepareFails = failure == 1;
        for (unsigned i = 0; i < ewi::PresentationBootstrap::MaxPreparationAttempts; ++i) p.tick();
        REQUIRE(p.status == 4 && p.preparationFailures == ewi::PresentationBootstrap::MaxPreparationAttempts);
        for (int i = 0; i < 100; ++i) p.tick();
        REQUIRE(loads == static_cast<unsigned>(failure == 0 ? ewi::PresentationBootstrap::MaxPreparationAttempts : 1)
            && spawns == 0 && !badArguments);
    }
    {
        ewi::PresentationBootstrap p; setup(p); spawnFails = true; p.tick();
        REQUIRE(p.status == 4 && spawns == 1 && !badArguments);
    }
    {
        // A null travel World does not poison the next ready gameplay World.
        ewi::PresentationBootstrap p; setup(p); world = nullptr; p.tick();
        world = &worlds[0]; worldIsReady = false; p.tick(); REQUIRE(spawns == 0);
        worldIsReady = true; p.tick(); REQUIRE(spawns == 1 && !badArguments);
    }
    {
        // A second mission may reuse the exact UWorld address; missing owned state proves a new epoch.
        ewi::PresentationBootstrap p; setup(p); p.tick();
        REQUIRE(spawns == 1 && controllerExists);
        controllerExists = false; p.tick();
        REQUIRE(spawns == 2 && p.attempted == 2 && p.status == 3 && !badArguments);
    }
    {
        // A sampled null travel gap also restarts the same pointer and keeps startup pending.
        ewi::PresentationBootstrap p; setup(p); p.tick();
        controllerExists = false; world = nullptr; p.tick(); REQUIRE(p.status == 1);
        world = &worlds[0]; p.tick();
        REQUIRE(spawns == 2 && p.status == 3 && !badArguments);
    }
    {
        // A client never creates Init or consumes host recovery attempts while replication is absent.
        ewi::PresentationBootstrap p; setup(p); networkRole = ewi::WorldRole::Client;
        for (int i = 0; i < 100; ++i) p.tick();
        REQUIRE(p.status == 9 && p.role == ewi::WorldRole::Client && !spawns && !loads && !preparations && !refreshCalls);
        REQUIRE(!p.attempted && !p.preparationFailures && !badArguments);
        controllerExists = true; p.tick();
        REQUIRE(p.status == 3 && refreshCalls == 1 && !spawns && !preparations);
        for (int i = 0; i < 100; ++i) p.tick();
        REQUIRE(refreshCalls == 1 && !spawns);
        // Controller loss and late reappearance remain passive, with one registration per observation.
        controllerExists = false; p.tick(); REQUIRE(p.status == 9);
        controllerExists = true; p.tick(); REQUIRE(p.status == 3 && refreshCalls == 2 && !spawns);
        world = nullptr; p.tick();
        world = &worlds[0]; controllerExists = false; p.tick(); REQUIRE(p.status == 9 && !spawns);
        // Returning as host can reuse the same pointer and must still create the authority-owned controller.
        networkRole = ewi::WorldRole::Authority; p.tick();
        REQUIRE(p.status == 3 && p.role == ewi::WorldRole::Authority && spawns == 1 && !badArguments);
        networkRole = ewi::WorldRole::Client; controllerExists = false; p.tick();
        REQUIRE(p.status == 9 && spawns == 1);
    }
    {
        // An unavailable role bridge retries without treating the client as a host.
        ewi::PresentationBootstrap p; setup(p); networkRole = ewi::WorldRole::Unknown;
        for (int i = 0; i < 100; ++i) p.tick();
        REQUIRE(p.status == 2 && !spawns && !loads);
        networkRole = ewi::WorldRole::Client; controllerExists = true; refreshFails = true;
        for (unsigned i = 0; i < ewi::PresentationBootstrap::MaxRefreshAttempts; ++i) p.tick();
        REQUIRE(p.status == 8 && refreshCalls == ewi::PresentationBootstrap::MaxRefreshAttempts && !spawns);
        for (int i = 0; i < 100; ++i) p.tick();
        REQUIRE(refreshCalls == ewi::PresentationBootstrap::MaxRefreshAttempts && !spawns && !badArguments);
        controllerExists = false; p.tick(); REQUIRE(p.status == 9);
        controllerExists = true; refreshFails = false; p.tick(); REQUIRE(p.status == 3 && !spawns);
    }
    {
        // Repeated controller loss in one unchanged World remains strictly bounded.
        ewi::PresentationBootstrap p; setup(p); p.tick();
        for (unsigned i = 1; i < ewi::PresentationBootstrap::MaxRecoveryAttempts; ++i) {
            controllerExists = false; p.tick();
        }
        controllerExists = false; p.tick();
        REQUIRE(p.status == 4 && spawns == ewi::PresentationBootstrap::MaxRecoveryAttempts);
        for (int i = 0; i < 100; ++i) p.tick();
        REQUIRE(spawns == ewi::PresentationBootstrap::MaxRecoveryAttempts && !badArguments);
    }
    puts("PASS: readiness-driven startup, host recovery, passive client/late replication, role changes, bounded retries, null travel, same-address mission reuse, bridge fault stop and unlimited world lifecycles.");
}
