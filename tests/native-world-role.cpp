// Verify reflected role lookup uses the exact World, static receiver and checked parameter contract.
#include "../mods/EnemyWaveNativeProbe/NativeWorldRole.h"
#include <cstdio>
#include <cwchar>

namespace {
// Distinct fake object identities expose an incorrect World or static receiver immediately.
int worldToken = 0, functionToken = 0, receiverToken = 0;
struct Fixture {
    bool worldValid = true, functionValid = true, receiverValid = true, sizeAvailable = true;
    bool processSucceeds = true, server = true, badArguments = false;
    uint16_t size = ewi::WorldRoleParameterBytes;
    unsigned finds = 0, sizeReads = 0, processes = 0;
} fixture;

// Check complete UTF-16 paths rather than accepting either object for any lookup.
bool matches(const ewi::WideView* name, const wchar_t* path) {
    return name && name->size == wcslen(path) && wmemcmp(name->data, path, name->size) == 0;
}
// Resolve only the stock function and its class default object.
void* find(const ewi::WideView* name) {
    ++fixture.finds;
    if (matches(name, ewi::WorldRoleFunctionPath)) return &functionToken;
    if (matches(name, ewi::WorldRoleReceiverPath)) return &receiverToken;
    fixture.badArguments = true;
    return nullptr;
}
// Make each independently missing object fail without invoking ProcessEvent.
bool valid(void* object) {
    if (object == &worldToken) return fixture.worldValid;
    if (object == &functionToken) return fixture.functionValid;
    if (object == &receiverToken) return fixture.receiverValid;
    return false;
}
// The reflected byte count belongs to the function, never the receiver or World.
uint16_t* parameterSize(void* function) {
    ++fixture.sizeReads;
    if (function != &functionToken) fixture.badArguments = true;
    return fixture.sizeAvailable ? &fixture.size : nullptr;
}
// Verify identity and initial payload before simulating a native bool return.
bool process(void* receiver, void* function, void* payload) {
    ++fixture.processes;
    auto* parameters = static_cast<ewi::WorldRoleParameters*>(payload);
    if (receiver != &receiverToken || function != &functionToken || !parameters
        || parameters->worldContext != &worldToken || parameters->returnValue)
        fixture.badArguments = true;
    if (parameters) parameters->returnValue = fixture.server;
    return fixture.processSucceeds;
}
// Each case begins without state inherited from a preceding bridge failure.
ewi::ModHubRegistrationApi reset() {
    fixture = Fixture{};
    return {find, valid, parameterSize, process};
}
// Stop at the first failed contract so the harness preserves its useful diagnostic.
#define REQUIRE(condition) do { if (!(condition)) { std::printf("FAIL line %d: %s\n", __LINE__, #condition); return 1; } } while (false)
}

// Exercise both roles and failures that must not reach unchecked ProcessEvent.
int main() {
    {
        auto playerApi = reset();
        playerApi.find = [](const ewi::WideView* name) -> void* {
            if (matches(name, L"/Script/Engine.GameplayStatics:GetPlayerController")) return &functionToken;
            if (matches(name, L"/Script/Engine.Default__GameplayStatics")) return &receiverToken;
            fixture.badArguments = true;
            return nullptr;
        };
        playerApi.process = [](void* receiver, void* function, void* payload) {
            ++fixture.processes;
            auto* params = static_cast<ewi::PlayerControllerParameters*>(payload);
            if (receiver != &receiverToken || function != &functionToken || !params
                || params->worldContext != &worldToken || params->index || params->result)
                fixture.badArguments = true;
            if (params && fixture.processes > 1) params->result = &receiverToken;
            return fixture.processSucceeds;
        };
        REQUIRE(!ewi::hasPlayerController(playerApi, &worldToken) && !fixture.processes);
        fixture.size = 24;
        REQUIRE(!ewi::hasPlayerController(playerApi, &worldToken)); // No controller during travel.
        REQUIRE(ewi::hasPlayerController(playerApi, &worldToken));
        fixture.processSucceeds = false;
        REQUIRE(!ewi::hasPlayerController(playerApi, &worldToken));
        REQUIRE(fixture.processes == 3 && !fixture.badArguments);
    }
    for (bool server : {false, true}) {
        auto api = reset(); fixture.server = server;
        REQUIRE(ewi::readWorldRole(api, &worldToken) == (server ? ewi::WorldRole::Authority : ewi::WorldRole::Client));
        REQUIRE(fixture.finds == 2 && fixture.sizeReads == 1 && fixture.processes == 1 && !fixture.badArguments);
    }
    for (unsigned missing = 0; missing < 4; ++missing) {
        auto api = reset();
        if (missing == 0) api.find = nullptr;
        if (missing == 1) api.valid = nullptr;
        if (missing == 2) api.parameterSize = nullptr;
        if (missing == 3) api.process = nullptr;
        REQUIRE(ewi::readWorldRole(api, &worldToken) == ewi::WorldRole::Unknown);
        REQUIRE(fixture.finds == 0 && fixture.processes == 0 && !fixture.badArguments);
    }
    for (unsigned missing = 0; missing < 4; ++missing) {
        auto api = reset();
        if (missing == 0) fixture.worldValid = false;
        if (missing == 1) fixture.functionValid = false;
        if (missing == 2) fixture.receiverValid = false;
        if (missing == 3) fixture.sizeAvailable = false;
        REQUIRE(ewi::readWorldRole(api, &worldToken) == ewi::WorldRole::Unknown);
        REQUIRE(fixture.processes == 0 && !fixture.badArguments);
    }
    for (uint16_t size : {uint16_t{0}, uint16_t{8}, uint16_t{16}}) {
        auto api = reset(); fixture.size = size;
        REQUIRE(ewi::readWorldRole(api, &worldToken) == ewi::WorldRole::Unknown);
        REQUIRE(fixture.finds == 1 && fixture.processes == 0 && !fixture.badArguments);
    }
    auto api = reset(); fixture.processSucceeds = false;
    REQUIRE(ewi::readWorldRole(api, &worldToken) == ewi::WorldRole::Unknown);
    REQUIRE(fixture.processes == 1 && !fixture.badArguments);
    api = reset();
    REQUIRE(ewi::readWorldRole(api, nullptr) == ewi::WorldRole::Unknown);
    REQUIRE(fixture.finds == 0 && fixture.processes == 0 && !fixture.badArguments);
    std::puts("PASS: exact World/static receiver, authority/client roles, reflected 9-byte contract and bridge failure handling.");
}
