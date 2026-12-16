// Verify the saved native contract and real initializer ownership; native attribution is tested by the C++ harness.
namespace {
// Check the actual engine role-query ABI alongside the saved capture and initializer contracts.
bool ValidateCapture()
{
    FTestWorld Test;
    EWI_REQUIRE(Test.World);
    auto* IsServer = UKismetSystemLibrary::StaticClass()->FindFunctionByName(TEXT("IsServer"));
    EWI_REQUIRE(IsServer && IsServer->NumParms == 2 && IsServer->ParmsSize == 9);
    auto* Context = FindFProperty<FObjectPropertyBase>(IsServer, TEXT("WorldContextObject"));
    auto* Result = FindFProperty<FBoolProperty>(IsServer, TEXT("ReturnValue"));
    EWI_REQUIRE(Context && Context->GetOffset_ForUFunction() == 0 && Context->GetSize() == sizeof(void*));
    EWI_REQUIRE(Result && Result->GetOffset_ForUFunction() == 8 && Result->GetSize() == sizeof(bool) && Result->IsNativeBool());
    // UFunction's nine parameter bytes exclude the C++ payload's alignment padding.
    struct FRoleParameters { const UObject* WorldContextObject; bool ReturnValue; };
    static_assert(offsetof(FRoleParameters, ReturnValue) == 8 && sizeof(FRoleParameters) == 16);
    FRoleParameters RoleParameters{Test.World, false};
    GetMutableDefault<UKismetSystemLibrary>()->ProcessEvent(IsServer, &RoleParameters);
    EWI_REQUIRE(RoleParameters.ReturnValue == UKismetSystemLibrary::IsServer(Test.World));
    UE_LOG(LogTemp, Display, TEXT("EWI_TEST stock IsServer reflected ABI: World offset 0, native bool offset 8, parameter bytes 9, static receiver passed"));
    auto* Class=LoadClass<AActor>(nullptr,TEXT("/Game/EnemyWaveIndicator/BP_EwiAuto.BP_EwiAuto_C"));EWI_REQUIRE(Class);
    EWI_REQUIRE(Class->FindFunctionByName(TEXT("EwiPoll")) && !Class->FindFunctionByName(TEXT("ObserveEnemy")));
    EWI_REQUIRE(FindFProperty<FIntProperty>(Class,TEXT("NativeAbi"))->GetPropertyValue_InContainer(Class->GetDefaultObject())==0x10000);
    for(int32 I=0;I<8;++I) for(const TCHAR* Prefix:{TEXT("RegionPoint"),TEXT("RegionSerial"),TEXT("RegionVisible"),TEXT("RegionExpires"),TEXT("RegionScale"),TEXT("RegionType")}) {
        auto* Field=FindFProperty<FProperty>(Class,*FString::Printf(TEXT("%s%d"),Prefix,I));EWI_REQUIRE(Field && Field->HasAnyPropertyFlags(CPF_Net));
    }
    // The actual native-loading entry assets deduplicate the controller across repeated initialization.
    AActor* OwningEntry = nullptr;
    for(const TCHAR* Path : {TEXT("/Game/EnemyWaveIndicator/InitCave.InitCave_C"), TEXT("/Game/EnemyWaveIndicator/InitSpacerig.InitSpacerig_C")}) {
        auto* InitClass=LoadClass<AActor>(nullptr,Path); EWI_REQUIRE(InitClass);
        auto* Entry = Test.World->SpawnActor<AActor>(InitClass); EWI_REQUIRE(Entry);
        if (!OwningEntry) OwningEntry = Entry;
        auto* Duplicate = Test.World->SpawnActor<AActor>(InitClass); EWI_REQUIRE(Duplicate && Duplicate->Destroy());
    }
    TArray<AActor*> Controllers; UGameplayStatics::GetAllActorsOfClass(Test.World,Class,Controllers); EWI_REQUIRE(Controllers.Num()==1);
    EWI_REQUIRE(OwningEntry->Destroy() && Controllers[0]->IsActorBeingDestroyed());
    Controllers.Reset(); UGameplayStatics::GetAllActorsOfClass(Test.World,Class,Controllers); EWI_REQUIRE(Controllers.Num()==0);
    UE_LOG(LogTemp, Display, TEXT("EWI_TEST native ABI, replicated field metadata, no approximate event observer, initializer ownership/deduplication passed; network transport requires two real game peers"));
    return true;
}
}
