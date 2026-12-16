// Resolve authority from the exact active World through the stock reflected IsServer function.
#pragma once
#include "ModHubRegistration.h"

namespace ewi {
// Stock static function and its receiver; neither lookup searches arbitrary gameplay actors.
inline constexpr wchar_t WorldRoleFunctionPath[] = L"/Script/Engine.KismetSystemLibrary:IsServer";
inline constexpr wchar_t WorldRoleReceiverPath[] = L"/Script/Engine.Default__KismetSystemLibrary";
// UFunction counts parameter bytes through the final bool, without C++ struct tail padding.
inline constexpr uint16_t WorldRoleParameterBytes = 9;
struct WorldRoleParameters {
    void* worldContext = nullptr;
    bool returnValue = false;
};
static_assert(offsetof(WorldRoleParameters, returnValue) == 8 && sizeof(WorldRoleParameters) == 16);

// GetPlayerController(World, 0) is available after player creation on both peers.
struct PlayerControllerParameters {
    void* worldContext = nullptr;
    int32_t index = 0;
    void* result = nullptr;
};
static_assert(offsetof(PlayerControllerParameters, result) == 16 && sizeof(PlayerControllerParameters) == 24);
inline bool hasPlayerController(ModHubRegistrationApi api, void* world) {
    constexpr wchar_t path[] = L"/Script/Engine.GameplayStatics:GetPlayerController";
    constexpr wchar_t receiverPath[] = L"/Script/Engine.Default__GameplayStatics";
    const WideView name{path, std::size(path) - 1};
    const WideView receiverName{receiverPath, std::size(receiverPath) - 1};
    if (!api.find || !api.valid || !api.parameterSize || !api.process || !api.valid(world)) return false;
    void* function = api.find(&name);
    if (!api.valid(function)) return false;
    const auto* size = api.parameterSize(function);
    if (!size || *size != sizeof(PlayerControllerParameters)) return false;
    void* receiver = api.find(&receiverName);
    PlayerControllerParameters params{world, 0, nullptr};
    return api.valid(receiver) && api.process(receiver, function, &params) && api.valid(params.result);
}

// Unknown retains retryable startup when the reflection bridge or its contract is unavailable.
inline WorldRole readWorldRole(ModHubRegistrationApi api, void* world) {
    if (!api.find || !api.valid || !api.parameterSize || !api.process || !api.valid(world))
        return WorldRole::Unknown;
    const WideView functionName{WorldRoleFunctionPath, std::size(WorldRoleFunctionPath) - 1};
    void* function = api.find(&functionName);
    if (!api.valid(function)) return WorldRole::Unknown;
    const uint16_t* size = api.parameterSize(function);
    if (!size || *size != WorldRoleParameterBytes) return WorldRole::Unknown;
    const WideView receiverName{WorldRoleReceiverPath, std::size(WorldRoleReceiverPath) - 1};
    void* receiver = api.find(&receiverName);
    if (!api.valid(receiver)) return WorldRole::Unknown;
    WorldRoleParameters parameters{world, false};
    if (!api.process(receiver, function, &parameters)) return WorldRole::Unknown;
    return parameters.returnValue ? WorldRole::Authority : WorldRole::Client;
}
} // namespace ewi
