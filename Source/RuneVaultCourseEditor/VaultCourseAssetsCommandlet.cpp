#include "VaultCourseAssetsCommandlet.h"
#include "VaultCharacter.h"
#include "VaultMemoryLesson.h"
#include "VaultEnemy.h"
#include "VaultEncounter.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardData.h"
#include "VaultAnimAssets.h"
#include "VaultWidgetAssets.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "InputAction.h"
#include "InputCoreTypes.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraphSchema_K2.h"
#include "Engine/Blueprint.h"
#include "Engine/DataTable.h"
#include "GameFramework/Character.h"
#include "HAL/FileManager.h"
#include "K2Node_CallFunction.h"
#include "K2Node_Event.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "MaterialEditingLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UObject/SavePackage.h"
#include "UObject/UnrealType.h"
#include "UObject/UObjectGlobals.h"

namespace
{
    constexpr TCHAR ExplorerPackage[] = TEXT("/Game/Course/BP_VaultExplorer");
    constexpr TCHAR ItemTablePackage[] = TEXT("/Game/Course/DT_VaultItemStudy");
    constexpr TCHAR SurfacePackage[] = TEXT("/Game/Course/M_VaultSurface");

    FString CourseObjectPath(const TCHAR* PackageName)
    {
        return FString(PackageName) + TEXT(".") + FPackageName::GetShortName(PackageName);
    }

    bool SaveCourseAsset(UObject& Asset, bool bNewAsset = true)
    {
        UPackage* Package = Asset.GetOutermost();
        const FString Filename = FPackageName::LongPackageNameToFilename(Package->GetName(),
            FPackageName::GetAssetPackageExtension());
        IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);
        if (bNewAsset)
        {
            FAssetRegistryModule::AssetCreated(&Asset);
        }
        Package->MarkPackageDirty();
        FSavePackageArgs Args;
        Args.TopLevelFlags = RF_Public | RF_Standalone;

        if (!UPackage::SavePackage(Package, &Asset, *Filename, Args))
        {
            UE_LOG(LogTemp, Error, TEXT("VaultCourseAssets could not save %s"), *Filename);
            return false;
        }
        UE_LOG(LogTemp, Display, TEXT("VaultCourseAssets saved %s"), *Package->GetName());
        return true;
    }

    UK2Node_CallFunction& AddVaultCall(UEdGraph& Graph, const UFunction& Function, int32 X, int32 Y)
    {
        FGraphNodeCreator<UK2Node_CallFunction> Creator(Graph);
        UK2Node_CallFunction* Node = Creator.CreateNode();
        Node->SetFromFunction(&Function);
        Node->NodePosX = X;
        Node->NodePosY = Y;
        Creator.Finalize();
        return *Node;
    }

    bool TryVaultConnection(const UEdGraphSchema_K2& Schema, const UEdGraphNode& From, FName FromPin,
        const UEdGraphNode& To, FName ToPin)
    {
        UEdGraphPin* Output = From.FindPin(FromPin, EGPD_Output);
        UEdGraphPin* Input = To.FindPin(ToPin, EGPD_Input);
        if (Output && Input && Schema.TryCreateConnection(Output, Input))
        {
            return true;
        }
        UE_LOG(LogTemp, Error, TEXT("VaultCourseAssets cannot link %s.%s to %s.%s"),
            *From.GetName(), *FromPin.ToString(), *To.GetName(), *ToPin.ToString());
        return false;
    }

    bool SetVaultPinDefault(const UEdGraphSchema_K2& Schema, const UEdGraphNode& Node, FName PinName,
        const TCHAR* Value)
    {
        if (UEdGraphPin* Pin = Node.FindPin(PinName, EGPD_Input))
        {
            Schema.TrySetDefaultValue(*Pin, Value);
            return true;
        }
        UE_LOG(LogTemp, Error, TEXT("VaultCourseAssets missing default pin %s"), *PinName.ToString());
        return false;
    }

    bool AddVitalsLesson(UBlueprint& Blueprint, UClass& Parent)
    {
        UEdGraph* Graph = FBlueprintEditorUtils::FindEventGraph(&Blueprint);
        const FName EventName(TEXT("BP_OnVaultVitalsChanged"));
        const UFunction* EventFunction = Parent.FindFunctionByName(EventName);
        const UFunction* GetCombat = Parent.FindFunctionByName(TEXT("GetCombat"));
        const auto* CombatProperty = GetCombat ? CastField<FObjectPropertyBase>(GetCombat->GetReturnProperty()) : nullptr;
        const UFunction* GetHealth = CombatProperty && CombatProperty->PropertyClass
            ? CombatProperty->PropertyClass->FindFunctionByName(TEXT("GetHealth")) : nullptr;
        const UFunction* NumberToString = UKismetStringLibrary::StaticClass()->FindFunctionByName(
            GET_FUNCTION_NAME_CHECKED(UKismetStringLibrary, Conv_DoubleToString));
        const UFunction* Append = UKismetStringLibrary::StaticClass()->FindFunctionByName(
            GET_FUNCTION_NAME_CHECKED(UKismetStringLibrary, Concat_StrStr));
        const UFunction* Print = UKismetSystemLibrary::StaticClass()->FindFunctionByName(
            GET_FUNCTION_NAME_CHECKED(UKismetSystemLibrary, PrintString));
        if (!Graph || !EventFunction || !GetCombat || !GetHealth || !NumberToString || !Append || !Print)
        {
            UE_LOG(LogTemp, Error, TEXT("VaultCourseAssets could not resolve the Blueprint event or required nodes"));
            return false;
        }

        UK2Node_Event* Event = FBlueprintEditorUtils::FindOverrideForFunction(&Blueprint, &Parent, EventName);
        if (!Event)
        {
            FGraphNodeCreator<UK2Node_Event> Creator(*Graph);
            Event = Creator.CreateNode();
            Event->EventReference.SetExternalMember(EventName, EventFunction->GetOwnerClass());
            Event->bOverrideFunction = true;
            Event->NodePosX = 0;
            Event->NodePosY = 550;
            Creator.Finalize();
        }

        UK2Node_CallFunction& CombatNode = AddVaultCall(*Graph, *GetCombat, 0, 735);
        UK2Node_CallFunction& HealthNode = AddVaultCall(*Graph, *GetHealth, 260, 735);
        UK2Node_CallFunction& ConvertNode = AddVaultCall(*Graph, *NumberToString, 500, 735);
        UK2Node_CallFunction& AppendNode = AddVaultCall(*Graph, *Append, 730, 735);
        UK2Node_CallFunction& PrintNode = AddVaultCall(*Graph, *Print, 1020, 545);
        const UEdGraphSchema_K2& Schema = *GetDefault<UEdGraphSchema_K2>();

        return SetVaultPinDefault(Schema, AppendNode, TEXT("A"), TEXT("Vault health: ")) &&
            SetVaultPinDefault(Schema, PrintNode, TEXT("bPrintToScreen"), TEXT("false")) &&
            SetVaultPinDefault(Schema, PrintNode, TEXT("bPrintToLog"), TEXT("true")) &&
            TryVaultConnection(Schema, *Event, UEdGraphSchema_K2::PN_Then, PrintNode, UEdGraphSchema_K2::PN_Execute) &&
            TryVaultConnection(Schema, CombatNode, UEdGraphSchema_K2::PN_ReturnValue, HealthNode, UEdGraphSchema_K2::PN_Self) &&
            TryVaultConnection(Schema, HealthNode, UEdGraphSchema_K2::PN_ReturnValue, ConvertNode, TEXT("InDouble")) &&
            TryVaultConnection(Schema, ConvertNode, UEdGraphSchema_K2::PN_ReturnValue, AppendNode, TEXT("B")) &&
            TryVaultConnection(Schema, AppendNode, UEdGraphSchema_K2::PN_ReturnValue, PrintNode, TEXT("InString"));
    }

    bool EnsureVaultExplorer()
    {
        UClass* Parent = LoadClass<ACharacter>(nullptr, TEXT("/Script/RuneVault.VaultCharacter"));
        if (!Parent)
        {
            UE_LOG(LogTemp, Error, TEXT("VaultCourseAssets could not resolve VaultCharacter"));
            return false;
        }

        if (UBlueprint* Existing = LoadObject<UBlueprint>(nullptr, *CourseObjectPath(ExplorerPackage), nullptr,
            LOAD_NoWarn | LOAD_Quiet))
        {
            FKismetEditorUtilities::CompileBlueprint(Existing);
            const FName EventName(TEXT("BP_OnVaultVitalsChanged"));
            const auto* Event = FBlueprintEditorUtils::FindOverrideForFunction(Existing, Parent, EventName);
            const UEdGraphPin* Exec = Event ? Event->FindPin(UEdGraphSchema_K2::PN_Then, EGPD_Output) : nullptr;
            const bool bValid = Existing->ParentClass == Parent && Existing->Status != BS_Error &&
                Existing->GeneratedClass && Exec && !Exec->LinkedTo.IsEmpty();
            UE_LOG(LogTemp, Display, TEXT("VaultCourseAssets existing Explorer %s"),
                bValid ? TEXT("verified") : TEXT("requires review"));
            return bValid;
        }

        UPackage* Package = CreatePackage(ExplorerPackage);
        UBlueprint* Blueprint = FKismetEditorUtilities::CreateBlueprint(Parent, Package,
            FName(TEXT("BP_VaultExplorer")), BPTYPE_Normal, FName(TEXT("VaultCourseAssets")));
        if (!Blueprint || !AddVitalsLesson(*Blueprint, *Parent))
        {
            return false;
        }
        FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
        FKismetEditorUtilities::CompileBlueprint(Blueprint);
        if (Blueprint->Status == BS_Error || !Blueprint->GeneratedClass)
        {
            UE_LOG(LogTemp, Error, TEXT("VaultCourseAssets could not compile BP_VaultExplorer"));
            return false;
        }
        return SaveCourseAsset(*Blueprint);
    }

    bool CompileAndSaveVaultSurface(UMaterial& Material, bool bNewAsset)
    {
        // The dungeon meshes are created at runtime. Cook the ISM shader permutation up front.
        Material.SetUsageByFlag(MATUSAGE_InstancedStaticMeshes, true);
        const TArray<FString> Errors = UMaterialEditingLibrary::RecompileMaterial(&Material);
        for (const FString& Error : Errors)
        {
            UE_LOG(LogTemp, Error, TEXT("VaultCourseAssets material: %s"), *Error);
        }
        return Errors.IsEmpty() && SaveCourseAsset(Material, bNewAsset);
    }

    bool EnsureVaultMaterial()
    {
        if (UMaterial* Existing = LoadObject<UMaterial>(nullptr, *CourseObjectPath(SurfacePackage), nullptr,
            LOAD_NoWarn | LOAD_Quiet))
        {
            TArray<FMaterialParameterInfo> VectorParameters;
            TArray<FMaterialParameterInfo> ScalarParameters;
            TArray<FGuid> VectorIds;
            TArray<FGuid> ScalarIds;
            Existing->GetAllVectorParameterInfo(VectorParameters, VectorIds);
            Existing->GetAllScalarParameterInfo(ScalarParameters, ScalarIds);

            const bool bValid = Existing->GetBlendMode() == BLEND_Opaque &&
                VectorParameters.ContainsByPredicate([](const FMaterialParameterInfo& Info)
                {
                    return Info.Name == FName(TEXT("Color"));
                }) &&
                ScalarParameters.ContainsByPredicate([](const FMaterialParameterInfo& Info)
                {
                    return Info.Name == FName(TEXT("Glow"));
                });
            UE_LOG(LogTemp, Display, TEXT("VaultCourseAssets existing surface %s"),
                bValid ? TEXT("verified") : TEXT("requires review"));
            if (!bValid || UMaterialEditingLibrary::HasMaterialUsage(Existing, MATUSAGE_InstancedStaticMeshes))
            {
                return bValid;
            }

            return CompileAndSaveVaultSurface(*Existing, false);
        }

        UPackage* Package = CreatePackage(SurfacePackage);
        UMaterial* Material = NewObject<UMaterial>(Package, TEXT("M_VaultSurface"), RF_Public | RF_Standalone);
        Material->BlendMode = BLEND_Opaque;

        auto* Color = CastChecked<UMaterialExpressionVectorParameter>(UMaterialEditingLibrary::CreateMaterialExpression(
            Material, UMaterialExpressionVectorParameter::StaticClass(), -650, -140));
        Color->ParameterName = TEXT("Color");
        Color->DefaultValue = FLinearColor(0.29f, 0.40f, 0.58f, 1.0f);

        auto* Glow = CastChecked<UMaterialExpressionScalarParameter>(UMaterialEditingLibrary::CreateMaterialExpression(
            Material, UMaterialExpressionScalarParameter::StaticClass(), -650, 110));
        Glow->ParameterName = TEXT("Glow");
        Glow->DefaultValue = 0.12f;

        auto* Multiply = CastChecked<UMaterialExpressionMultiply>(UMaterialEditingLibrary::CreateMaterialExpression(
            Material, UMaterialExpressionMultiply::StaticClass(), -300, 30));

        auto* Roughness = CastChecked<UMaterialExpressionConstant>(UMaterialEditingLibrary::CreateMaterialExpression(
            Material, UMaterialExpressionConstant::StaticClass(), -300, 230));
        Roughness->R = 0.72f;

        if (!UMaterialEditingLibrary::ConnectMaterialProperty(Color, FString(), MP_BaseColor) ||
            !UMaterialEditingLibrary::ConnectMaterialExpressions(Color, FString(), Multiply, TEXT("A")) ||
            !UMaterialEditingLibrary::ConnectMaterialExpressions(Glow, FString(), Multiply, TEXT("B")) ||
            !UMaterialEditingLibrary::ConnectMaterialProperty(Multiply, FString(), MP_EmissiveColor) ||
            !UMaterialEditingLibrary::ConnectMaterialProperty(Roughness, FString(), MP_Roughness))
        {
            UE_LOG(LogTemp, Error, TEXT("VaultCourseAssets could not connect M_VaultSurface"));
            return false;
        }

        return CompileAndSaveVaultSurface(*Material, true);
    }

    bool GenerateEncounterLesson()
    {
        const TCHAR* TablePath = TEXT("/Game/Course/DT_VaultMonsters");
        const TCHAR* ConfigPath = TEXT("/Game/Course/DA_VaultEncounter");
        if (auto* Existing = LoadObject<UVaultEncounter>(nullptr, *CourseObjectPath(ConfigPath), nullptr, LOAD_NoWarn | LOAD_Quiet))
            return Existing->Monsters && Existing->Monsters->GetRowStruct() == FVaultMonsterRow::StaticStruct();
        auto* Table = LoadObject<UDataTable>(nullptr, *CourseObjectPath(TablePath), nullptr, LOAD_NoWarn | LOAD_Quiet);
        if (!Table)
        {
            Table = NewObject<UDataTable>(CreatePackage(TablePath), TEXT("DT_VaultMonsters"), RF_Public | RF_Standalone);
            Table->RowStruct = FVaultMonsterRow::StaticStruct();
            FVaultMonsterRow Stats;
            Table->AddRow(TEXT("Guard"), Stats);
            Stats.Health = 145.f;
            Stats.Sight = 780.f;
            Table->AddRow(TEXT("Warden"), Stats);
            Stats.Health = 190.f;
            Stats.Phases = 3;
            Table->AddRow(TEXT("Overseer"), Stats);
            if (!SaveCourseAsset(*Table)) return false;
        }
        auto* Settings = NewObject<UVaultEncounter>(CreatePackage(ConfigPath), TEXT("DA_VaultEncounter"), RF_Public | RF_Standalone);
        Settings->Monsters = Table;
        return SaveCourseAsset(*Settings);
    }

    bool GenerateGuardLesson()
    {
        const TCHAR* TreePath = TEXT("/Game/Course/BT_VaultGuard");
        const TCHAR* DataPath = TEXT("/Game/Course/BB_VaultGuard");
        if (auto* Existing = LoadObject<UBehaviorTree>(nullptr, *CourseObjectPath(TreePath), nullptr, LOAD_NoWarn | LOAD_Quiet))
            return Existing->RootNode && Existing->BlackboardAsset;
        auto* Data = LoadObject<UBlackboardData>(nullptr, *CourseObjectPath(DataPath), nullptr, LOAD_NoWarn | LOAD_Quiet);
        const bool bNew = !Data;
        if (!Data) Data = NewObject<UBlackboardData>(CreatePackage(DataPath), TEXT("BB_VaultGuard"), RF_Public | RF_Standalone);
        auto* Tree = NewObject<UBehaviorTree>(CreatePackage(TreePath), TEXT("BT_VaultGuard"), RF_Public | RF_Standalone);
        AVaultEnemyController::PopulateTree(*Tree, *Data);
        return SaveCourseAsset(*Data, bNew) && SaveCourseAsset(*Tree);
    }

    bool GenerateInputLesson()
    {
        const TCHAR* PlayPath = TEXT("/Game/Course/Input/IMC_Explore");
        const TCHAR* MenuPath = TEXT("/Game/Course/Input/IMC_Menu");
        auto* ExistingPlay = LoadObject<UInputMappingContext>(nullptr, *CourseObjectPath(PlayPath), nullptr, LOAD_NoWarn | LOAD_Quiet);
        auto* ExistingMenu = LoadObject<UInputMappingContext>(nullptr, *CourseObjectPath(MenuPath), nullptr, LOAD_NoWarn | LOAD_Quiet);
        if (ExistingPlay && ExistingMenu) return !ExistingPlay->GetMappings().IsEmpty() && !ExistingMenu->GetMappings().IsEmpty();
        auto* Mapping = NewObject<UInputMappingContext>(CreatePackage(PlayPath), TEXT("IMC_Explore"), RF_Public | RF_Standalone);
        auto* Menu = NewObject<UInputMappingContext>(CreatePackage(MenuPath), TEXT("IMC_Menu"), RF_Public | RF_Standalone);
        TMap<EVaultControl, UInputAction*> Actions;
        bool bOk = true;
        const auto Add = [&](EVaultControl Control, EInputActionValueType Type, const FKey& Key, const FKey& Negative = EKeys::Invalid)
        {
            const FString Name = TEXT("IA_") + StaticEnum<EVaultControl>()->GetNameStringByValue(int64(Control));
            const FString Path = TEXT("/Game/Course/Input/") + Name;
            UInputAction* Action = LoadObject<UInputAction>(nullptr, *(Path + TEXT(".") + Name), nullptr, LOAD_Quiet | LOAD_NoWarn);
            const bool bNew = !Action;
            if (bNew) Action = NewObject<UInputAction>(CreatePackage(*Path), *Name, RF_Public | RF_Standalone);
            Action->ValueType = Type;
            Action->bTriggerWhenPaused = Control == EVaultControl::Settings || Control == EVaultControl::Inventory;
            if (Control == EVaultControl::Interact && bNew)
                Action->Triggers.Add(NewObject<UVaultPressTrigger>(Action));
            if (bNew && !SaveCourseAsset(*Action)) bOk = false;
            Actions.Add(Control, Action);
            UInputMappingContext* Target = (Control >= EVaultControl::Inventory && Control <= EVaultControl::Settings)
                || Control >= EVaultControl::QuickSave ? Menu : Mapping;
            Target->MapKey(Action, Key);
            if (Negative.IsValid())
            {
                Mapping->MapKey(Action, Negative).Modifiers.Add(NewObject<UInputModifierNegate>(Mapping));
            }
        };
    
        Add(EVaultControl::Forward, EInputActionValueType::Axis1D, EKeys::W, EKeys::S);
        Add(EVaultControl::Right, EInputActionValueType::Axis1D, EKeys::D, EKeys::A);
        Add(EVaultControl::Look, EInputActionValueType::Axis2D, EKeys::Mouse2D);
        Add(EVaultControl::GamepadLook, EInputActionValueType::Axis2D, EKeys::Gamepad_Right2D);
        const auto AddStick = [&](EVaultControl Control, const FKey& Axis)
        {
            auto& Entry = Mapping->MapKey(Actions[Control], Axis);
            Entry.Modifiers.Add(NewObject<UInputModifierDeadZone>(Mapping));
        };
        AddStick(EVaultControl::Forward, EKeys::Gamepad_LeftY);
        AddStick(EVaultControl::Right, EKeys::Gamepad_LeftX);
        Add(EVaultControl::Zoom, EInputActionValueType::Axis1D, EKeys::MouseWheelAxis);
        Add(EVaultControl::Jump, EInputActionValueType::Boolean, EKeys::SpaceBar);
        Add(EVaultControl::Sprint, EInputActionValueType::Boolean, EKeys::LeftShift);
        Add(EVaultControl::Melee, EInputActionValueType::Boolean, EKeys::LeftMouseButton);
        Add(EVaultControl::Heavy, EInputActionValueType::Boolean, EKeys::RightMouseButton);
        Add(EVaultControl::Bolt, EInputActionValueType::Boolean, EKeys::Q);
        Add(EVaultControl::Dash, EInputActionValueType::Boolean, EKeys::E);
        Mapping->MapKey(Actions[EVaultControl::Dash], EKeys::LeftAlt);
        Add(EVaultControl::Heal, EInputActionValueType::Boolean, EKeys::R);
        Add(EVaultControl::Guard, EInputActionValueType::Boolean, EKeys::F);
        Mapping->MapKey(Actions[EVaultControl::Guard], EKeys::LeftControl);
        Add(EVaultControl::Inventory, EInputActionValueType::Boolean, EKeys::Tab);
        Add(EVaultControl::Character, EInputActionValueType::Boolean, EKeys::C);
        Add(EVaultControl::Map, EInputActionValueType::Boolean, EKeys::M);
        Add(EVaultControl::Settings, EInputActionValueType::Boolean, EKeys::Escape);
        Add(EVaultControl::UseFirst, EInputActionValueType::Boolean, EKeys::One);
        Add(EVaultControl::UseSecond, EInputActionValueType::Boolean, EKeys::Two);
        Add(EVaultControl::UseThird, EInputActionValueType::Boolean, EKeys::Three);
        Add(EVaultControl::UseFourth, EInputActionValueType::Boolean, EKeys::Four);
    
        const TPair<EVaultControl, FKey> GamepadButtons[] = {
            {EVaultControl::Jump, EKeys::Gamepad_FaceButton_Bottom},
            {EVaultControl::Sprint, EKeys::Gamepad_LeftThumbstick},
            {EVaultControl::Melee, EKeys::Gamepad_RightTrigger},
            {EVaultControl::Heavy, EKeys::Gamepad_LeftTrigger},
            {EVaultControl::Bolt, EKeys::Gamepad_FaceButton_Left},
            {EVaultControl::Dash, EKeys::Gamepad_FaceButton_Right},
            {EVaultControl::Heal, EKeys::Gamepad_FaceButton_Top},
            {EVaultControl::Guard, EKeys::Gamepad_LeftShoulder},
            {EVaultControl::Inventory, EKeys::Gamepad_RightShoulder},
            {EVaultControl::Map, EKeys::Gamepad_Special_Left},
            {EVaultControl::Settings, EKeys::Gamepad_Special_Right}
        };
        for (const auto& Button : GamepadButtons)
        {
            (Button.Key >= EVaultControl::Inventory ? Menu : Mapping)->MapKey(Actions[Button.Key], Button.Value);
        }
        Add(EVaultControl::Crouch, EInputActionValueType::Boolean, EKeys::V);
        Add(EVaultControl::Interact, EInputActionValueType::Boolean, EKeys::G);
        Add(EVaultControl::QuickSave, EInputActionValueType::Boolean, EKeys::F5);
        Add(EVaultControl::NextSlot, EInputActionValueType::Boolean, EKeys::F6);
        Add(EVaultControl::QuickLoad, EInputActionValueType::Boolean, EKeys::F9);
        return bOk && SaveCourseAsset(*Mapping, !ExistingPlay) && SaveCourseAsset(*Menu, !ExistingMenu);
    }

    bool EnsureVaultTable()
    {
        UScriptStruct* RowType = LoadObject<UScriptStruct>(nullptr, TEXT("/Script/RuneVault.VaultItemRow"));
        if (!RowType)
        {
            UE_LOG(LogTemp, Error, TEXT("VaultCourseAssets could not resolve VaultItemRow"));
            return false;
        }
        UDataTable* Table = LoadObject<UDataTable>(nullptr, *CourseObjectPath(ItemTablePackage), nullptr,
            LOAD_NoWarn | LOAD_Quiet);
        const bool bNewTable = Table == nullptr;
        if (Table && Table->GetRowStruct() != RowType)
        {
            UE_LOG(LogTemp, Error, TEXT("VaultCourseAssets existing study table has an incompatible row struct"));
            return false;
        }

        FString Csv;
        const FString Source = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Data/Items.csv"));
        if (!FFileHelper::LoadFileToString(Csv, *Source))
        {
            UE_LOG(LogTemp, Error, TEXT("VaultCourseAssets could not read %s"), *Source);
            return false;
        }

        if (bNewTable)
        {
            UPackage* Package = CreatePackage(ItemTablePackage);
            Table = NewObject<UDataTable>(Package, TEXT("DT_VaultItemStudy"), RF_Public | RF_Standalone);
            Table->RowStruct = RowType;
        }
        const TArray<FString> Problems = Table->CreateTableFromCSVString(Csv);
        for (const FString& Problem : Problems)
        {
            UE_LOG(LogTemp, Error, TEXT("VaultCourseAssets table: %s"), *Problem);
        }
        return Problems.IsEmpty() && !Table->GetRowMap().IsEmpty() && SaveCourseAsset(*Table, bNewTable);
    }
}

UVaultCourseAssetsCommandlet::UVaultCourseAssetsCommandlet()
{
    IsEditor = true;
    IsClient = false;
    IsServer = false;
    LogToConsole = true;
}

int32 UVaultCourseAssetsCommandlet::Main(const FString& Params)
{
    if (FParse::Param(*Params, TEXT("MemoryLesson"))) return VaultMemoryLesson::Run() ? 0 : 1;
    const bool bExplorerReady = EnsureVaultExplorer();
    const bool bTableReady = EnsureVaultTable();
    const bool bMaterialReady = EnsureVaultMaterial();
    return GenerateEncounterLesson() && GenerateGuardLesson() && GenerateInputLesson() && GenerateVaultWidgetAssets() && GenerateVaultAnimAssets() && bExplorerReady && bTableReady && bMaterialReady ? 0 : 1;
}
