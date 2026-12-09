#include "VaultAnimAssets.h"

#include "Animation/AnimBlueprint.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/BlendSpace1D.h"
#include "AnimationGraph.h"
#include "AnimationStateGraph.h"
#include "AnimationStateMachineGraph.h"
#include "AnimationTransitionGraph.h"
#include "AnimGraphNode_BlendSpacePlayer.h"
#include "AnimGraphNode_Root.h"
#include "AnimGraphNode_SequencePlayer.h"
#include "AnimGraphNode_Slot.h"
#include "AnimGraphNode_StateMachine.h"
#include "AnimGraphNode_TransitionResult.h"
#include "AnimStateEntryNode.h"
#include "AnimStateNode.h"
#include "AnimStateTransitionNode.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraph/EdGraphSchema.h"
#include "Engine/SkeletalMesh.h"
#include "Factories/AnimBlueprintFactory.h"
#include "HAL/FileManager.h"
#include "K2Node_CallFunction.h"
#include "K2Node_VariableGet.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/CompilerResultsLog.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UObject/SavePackage.h"
#include "UObject/UnrealType.h"
#include "VaultAnim.h"

namespace
{
constexpr TCHAR BlendPackage[] = TEXT("/Game/Course/Animation/BS_VaultGroundSpeed");
constexpr TCHAR BlueprintPackage[] = TEXT("/Game/Course/Animation/ABP_VaultExplorer");
constexpr TCHAR MeleePackage[] = TEXT("/Game/Course/Animation/AM_VaultMelee");
const FName ActionSlot(TEXT("DefaultSlot"));

template <typename AssetType>
AssetType* LoadExisting(const TCHAR* Package)
{
    if (!FPackageName::DoesPackageExist(Package))
    {
        return nullptr;
    }
    const FString Object = FString(Package) + TEXT(".") + FPackageName::GetShortName(Package);
    return LoadObject<AssetType>(nullptr, *Object);
}

bool SaveAsset(UObject& Asset)
{
    UPackage* Package = Asset.GetOutermost();
    const FString File = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(File), true);
    FAssetRegistryModule::AssetCreated(&Asset);
    Package->MarkPackageDirty();
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    if (!UPackage::SavePackage(Package, &Asset, *File, Args))
    {
        return false;
    }
    UE_LOG(LogTemp, Display, TEXT("VaultAnimation saved %s"), *Package->GetName());
    return true;
}

UBlendSpace1D* MakeGroundBlend(USkeletalMesh& Mesh, UAnimSequence& Idle, UAnimSequence& Walk, UAnimSequence& Run)
{
    if (UBlendSpace1D* Existing = LoadExisting<UBlendSpace1D>(BlendPackage))
    {
        return Existing;
    }
    auto* Blend = NewObject<UBlendSpace1D>(CreatePackage(BlendPackage), TEXT("BS_VaultGroundSpeed"), RF_Public | RF_Standalone);
    Blend->SetSkeleton(Mesh.GetSkeleton());
    Blend->SetPreviewMesh(&Mesh);
    const auto* Parameters = FindFProperty<FStructProperty>(UBlendSpace::StaticClass(), TEXT("BlendParameters"));
    if (!Parameters)
    {
        return nullptr;
    }
    auto& Speed = *Parameters->ContainerPtrToValuePtr<FBlendParameter>(Blend, 0);
    Speed.DisplayName = TEXT("Ground Speed (cm/s)");
    Speed.Min = 0.0f;
    Speed.Max = 700.0f;
    if (Blend->AddSample(&Idle, FVector::ZeroVector) == INDEX_NONE ||
        Blend->AddSample(&Walk, FVector(185, 0, 0)) == INDEX_NONE ||
        Blend->AddSample(&Run, FVector(460, 0, 0)) == INDEX_NONE)
    {
        return nullptr;
    }
    Blend->ResampleData();
    return SaveAsset(*Blend) ? Blend : nullptr;
}

bool MakeMeleeMontage(USkeletalMesh& Mesh, UAnimSequence& Melee)
{
    if (LoadExisting<UAnimMontage>(MeleePackage))
    {
        return true;
    }
    UAnimMontage* Source = UAnimMontage::CreateSlotAnimationAsDynamicMontage(&Melee, ActionSlot, 0.06f, 0.09f);
    if (!Source)
    {
        return false;
    }
    UAnimMontage* Montage = DuplicateObject<UAnimMontage>(Source, CreatePackage(MeleePackage), TEXT("AM_VaultMelee"));
    Montage->ClearFlags(RF_Transient);
    Montage->SetFlags(RF_Public | RF_Standalone);
    Montage->SetPreviewMesh(&Mesh);
    Montage->InitializeNotifyTrack();
    auto* Feedback = NewObject<UVaultAnimNotify>(Montage);
    Feedback->Action = EVaultAnimAction::Melee;
    FAnimNotifyEvent& Event = Montage->Notifies.AddDefaulted_GetRef();
    Event.NotifyName = TEXT("VaultFeedback");
    Event.Notify = Feedback;
    Event.bTriggerOnDedicatedServer = false;
    Event.Link(Montage, Montage->GetPlayLength() * 0.28f);
    Montage->SortNotifies();
    Montage->RefreshCacheData();
    return SaveAsset(*Montage);
}

bool Connect(UEdGraph& Graph, UEdGraphPin* Output, UEdGraphPin* Input, const TCHAR* Description)
{
    if (Output && Input && Graph.GetSchema()->TryCreateConnection(Output, Input))
    {
        return true;
    }
    UE_LOG(LogTemp, Error, TEXT("VaultAnimation could not connect %s in %s"), Description, *Graph.GetName());
    return false;
}

UEdGraphPin* FirstOutput(const UEdGraphNode& Node)
{
    for (UEdGraphPin* Pin : Node.Pins)
    {
        if (Pin->Direction == EGPD_Output)
        {
            return Pin;
        }
    }
    return nullptr;
}

UEdGraphPin* AddRead(UEdGraph& Graph, FName Property, int32 X, int32 Y)
{
    FGraphNodeCreator<UK2Node_VariableGet> Creator(Graph);
    auto* Node = Creator.CreateNode(false);
    Node->VariableReference.SetSelfMember(Property);
    Node->NodePosX = X;
    Node->NodePosY = Y;
    Creator.Finalize();
    return Node->FindPin(Property, EGPD_Output);
}

UAnimStateNode* AddState(UAnimationStateMachineGraph& Graph, const TCHAR* Name, int32 X, int32 Y)
{
    FGraphNodeCreator<UAnimStateNode> Creator(Graph);
    auto* State = Creator.CreateNode(false);
    State->NodePosX = X;
    State->NodePosY = Y;
    Creator.Finalize();
    State->OnRenameNode(Name);
    return State;
}

bool AddSequence(UAnimStateNode& State, UAnimSequence& Clip, bool bLoop)
{
    UEdGraph& Graph = *State.GetBoundGraph();
    FGraphNodeCreator<UAnimGraphNode_SequencePlayer> Creator(Graph);
    auto* Player = Creator.CreateNode(false);
    Player->Node.SetSequence(&Clip);
    Player->Node.SetLoopAnimation(bLoop);
    Player->NodePosX = -320;
    Creator.Finalize();
    return Connect(Graph, FirstOutput(*Player), State.GetPoseSinkPinInsideState(), TEXT("sequence to state output"));
}

bool AddGroundBlend(UAnimStateNode& State, UBlendSpace1D& Blend)
{
    UEdGraph& Graph = *State.GetBoundGraph();
    FGraphNodeCreator<UAnimGraphNode_BlendSpacePlayer> Creator(Graph);
    auto* Player = Creator.CreateNode(false);
    Player->Node.SetBlendSpace(&Blend);
    Player->NodePosX = -320;
    Creator.Finalize();
    UEdGraphPin* Speed = AddRead(Graph, GET_MEMBER_NAME_CHECKED(UVaultCourseAnimInstance, GroundSpeed), -620, 0);
    return Connect(Graph, Speed, Player->FindPin(TEXT("X"), EGPD_Input), TEXT("ground speed to sample axis")) &&
        Connect(Graph, FirstOutput(*Player), State.GetPoseSinkPinInsideState(), TEXT("blend space to state output"));
}

bool AddTransition(UAnimationStateMachineGraph& Machine, UAnimStateNode& From, UAnimStateNode& To,
    FName Property, bool bInvert, int32 Priority)
{
    FGraphNodeCreator<UAnimStateTransitionNode> Creator(Machine);
    auto* Transition = Creator.CreateNode(false);
    Transition->CrossfadeDuration = 0.15f;
    Transition->PriorityOrder = Priority;
    Creator.Finalize();
    Transition->CreateConnections(&From, &To);
    auto& Rule = *CastChecked<UAnimationTransitionGraph>(Transition->GetBoundGraph());
    UEdGraphPin* Condition = AddRead(Rule, Property, bInvert ? -520 : -260, 0);
    if (bInvert)
    {
        const auto* Function = UKismetMathLibrary::StaticClass()->FindFunctionByName(
            GET_FUNCTION_NAME_CHECKED(UKismetMathLibrary, Not_PreBool));
        FGraphNodeCreator<UK2Node_CallFunction> NegateCreator(Rule);
        auto* Negate = NegateCreator.CreateNode(false);
        Negate->SetFromFunction(Function);
        Negate->NodePosX = -280;
        NegateCreator.Finalize();
        if (!Connect(Rule, Condition, Negate->FindPin(TEXT("A"), EGPD_Input), TEXT("state condition to NOT")))
        {
            return false;
        }
        Condition = Negate->FindPin(TEXT("ReturnValue"), EGPD_Output);
    }
    return Connect(Rule, Condition, Rule.GetResultNode()->FindPin(TEXT("bCanEnterTransition")), TEXT("transition result"));
}

bool MakeBlueprint(USkeletalMesh& Mesh, UBlendSpace1D& Blend, UAnimSequence& Fall, UAnimSequence& Death)
{
    if (const auto* Existing = LoadExisting<UAnimBlueprint>(BlueprintPackage))
    {
        return Existing->GeneratedClass && Existing->GeneratedClass->IsChildOf(UVaultCourseAnimInstance::StaticClass());
    }
    auto* Factory = NewObject<UAnimBlueprintFactory>();
    Factory->ParentClass = UVaultCourseAnimInstance::StaticClass();
    Factory->TargetSkeleton = Mesh.GetSkeleton();
    Factory->PreviewSkeletalMesh = &Mesh;
    auto* Blueprint = Cast<UAnimBlueprint>(Factory->FactoryCreateNew(UAnimBlueprint::StaticClass(),
        CreatePackage(BlueprintPackage), TEXT("ABP_VaultExplorer"), RF_Public | RF_Standalone, nullptr, GWarn));
    if (!Blueprint)
    {
        return false;
    }
    UAnimationGraph* Graph = nullptr;
    for (UEdGraph* FunctionGraph : Blueprint->FunctionGraphs)
    {
        if (FunctionGraph->GetFName() == TEXT("AnimGraph"))
        {
            Graph = Cast<UAnimationGraph>(FunctionGraph);
            break;
        }
    }
    if (!Graph)
    {
        return false;
    }
    TArray<UAnimGraphNode_Root*> Roots;
    Graph->GetNodesOfClass(Roots);
    if (Roots.Num() != 1)
    {
        return false;
    }
    FGraphNodeCreator<UAnimGraphNode_StateMachine> MachineCreator(*Graph);
    auto* Machine = MachineCreator.CreateNode(false);
    Machine->NodePosX = -600;
    MachineCreator.Finalize();

    FGraphNodeCreator<UAnimGraphNode_Slot> SlotCreator(*Graph);
    auto* Slot = SlotCreator.CreateNode(false);
    Slot->Node.SlotName = ActionSlot;
    Slot->Node.bAlwaysUpdateSourcePose = true;
    Slot->NodePosX = -300;
    SlotCreator.Finalize();
    if (!Connect(*Graph, FirstOutput(*Machine), Slot->FindPin(TEXT("Source")), TEXT("locomotion to action slot")) ||
        !Connect(*Graph, FirstOutput(*Slot), Roots[0]->FindPin(TEXT("Result")), TEXT("action slot to output pose")))
    {
        return false;
    }

    UAnimationStateMachineGraph& States = *Machine->EditorStateMachineGraph;
    auto* Ground = AddState(States, TEXT("Grounded"), 215, 0);
    auto* Air = AddState(States, TEXT("Airborne"), 470, 0);
    auto* Defeated = AddState(States, TEXT("Defeated"), 345, 200);
    const FName Falling = GET_MEMBER_NAME_CHECKED(UVaultCourseAnimInstance, bInAir);
    const FName Down = GET_MEMBER_NAME_CHECKED(UVaultCourseAnimInstance, bIsDefeated);
    if (!Connect(States, States.EntryNode->GetOutputPin(), Ground->GetInputPin(), TEXT("entry to grounded")) ||
        !AddGroundBlend(*Ground, Blend) || !AddSequence(*Air, Fall, true) || !AddSequence(*Defeated, Death, false) ||
        !AddTransition(States, *Ground, *Defeated, Down, false, 0) ||
        !AddTransition(States, *Air, *Defeated, Down, false, 0) ||
        !AddTransition(States, *Ground, *Air, Falling, false, 1) ||
        !AddTransition(States, *Air, *Ground, Falling, true, 1) ||
        !AddTransition(States, *Defeated, *Ground, Down, true, 1))
    {
        return false;
    }
    FCompilerResultsLog Results;
    FKismetEditorUtilities::CompileBlueprint(Blueprint, EBlueprintCompileOptions::None, &Results);
    return Results.NumErrors == 0 && Blueprint->Status != BS_Error && SaveAsset(*Blueprint);
}
}

bool GenerateVaultAnimAssets()
{
    auto* Mesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
    auto* Idle = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle"));
    auto* Walk = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Walk/MF_Unarmed_Walk_Fwd.MF_Unarmed_Walk_Fwd"));
    auto* Run = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Fwd.MF_Unarmed_Jog_Fwd"));
    auto* Fall = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Fall_Loop.MM_Fall_Loop"));
    auto* Death = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Death/MM_Death_Front_01.MM_Death_Front_01"));
    auto* Melee = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01.MM_Attack_01"));
    if (!Mesh || !Mesh->GetSkeleton() || !Idle || !Walk || !Run || !Fall || !Death || !Melee)
    {
        UE_LOG(LogTemp, Error, TEXT("VaultAnimation missing Manny skeleton or source animation clips"));
        return false;
    }
    UBlendSpace1D* Blend = MakeGroundBlend(*Mesh, *Idle, *Walk, *Run);
    return Blend && MakeMeleeMontage(*Mesh, *Melee) && MakeBlueprint(*Mesh, *Blend, *Fall, *Death);
}
