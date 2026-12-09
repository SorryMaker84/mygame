#include "VaultCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "UObject/ConstructorHelpers.h"
#include "VaultAnim.h"
#include "VaultGameMode.h"
#include "VaultHUD.h"
#include "VaultMovementComponent.h"
#include "VaultPlayerController.h"
#include "VaultPlayerState.h"
#include "VaultPickup.h"
#include "VaultEncounter.h"
#include "VaultSaveSubsystem.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "Perception/AISense_Hearing.h"

AVaultCharacter::AVaultCharacter(const FObjectInitializer& Initializer)
    : Super(Initializer.SetDefaultSubobjectClass<UVaultMovementComponent>(CharacterMovementComponentName))
{
    bReplicates = true;
    bUseControllerRotationYaw = false;
    GetCharacterMovement()->bOrientRotationToMovement = true;
    GetCharacterMovement()->RotationRate = FRotator(0.f, 580.f, 0.f);
    GetCharacterMovement()->MaxWalkSpeed = 460.f;
    GetCharacterMovement()->GetNavAgentPropertiesRef().bCanCrouch = true;
    GetCharacterMovement()->MaxWalkSpeedCrouched = 205.f;
    GetCapsuleComponent()->SetGenerateOverlapEvents(true);

    Combat = CreateDefaultSubobject<UVaultCombatComponent>(TEXT("Abilities"));
    Combat->TeamId = 0;
    Motion = CreateDefaultSubobject<UVaultAnimMotionComponent>(TEXT("Motion"));

    Fallback = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FallbackBody"));
    Fallback->SetupAttachment(GetCapsuleComponent());
    Fallback->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Fallback->SetRelativeScale3D(FVector(0.5, 0.5, 1.1));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Shape(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (Shape.Succeeded())
    {
        Fallback->SetStaticMesh(Shape.Object);
    }

    Arm = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraArm"));
    Arm->SetupAttachment(GetCapsuleComponent());
    Arm->TargetArmLength = 410.f;
    Arm->SocketOffset = FVector(0.f, 32.f, 68.f);
    Arm->bUsePawnControlRotation = true;
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    Camera->SetupAttachment(Arm, USpringArmComponent::SocketName);
    Camera->SetFieldOfView(76.f);
}

void AVaultCharacter::BeginPlay()
{
    Super::BeginPlay();
    Motion->AttachVisual(Fallback);
    Combat->OnVitalsChanged.AddUniqueDynamic(this, &AVaultCharacter::OnVitalsChanged);
    Combat->OnActionPerformed.AddUniqueDynamic(this, &AVaultCharacter::OnActionPerformed);
    Combat->OnDefeated.AddUniqueDynamic(this, &AVaultCharacter::OnDefeated);
    InitializeCombat();
    LastObservedHealth = Combat->GetHealth();
}

void AVaultCharacter::PossessedBy(AController* NewController)
{
    Super::PossessedBy(NewController);
    InitializeCombat();
}

void AVaultCharacter::OnRep_PlayerState()
{
    Super::OnRep_PlayerState();
    InitializeCombat();
}

void AVaultCharacter::InitializeCombat()
{
    Combat->Initialize();
    if (HasAuthority())
    {
        if (const AVaultPlayerState* State = GetVaultPlayerState())
        {
            State->ApplyBuild(*Combat);
        }
    }
}

UAbilitySystemComponent* AVaultCharacter::GetAbilitySystemComponent() const
{
    return Combat;
}

AVaultPlayerState* AVaultCharacter::GetVaultPlayerState() const
{
    return GetPlayerState<AVaultPlayerState>();
}

void AVaultCharacter::BuildInput()
{
    if (Mapping)
    {
        return;
    }

    Mapping = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/Course/Input/IMC_Explore.IMC_Explore"));
    MenuMapping = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/Course/Input/IMC_Menu.IMC_Menu"));
    for (const UInputMappingContext* Context : {Mapping.Get(), MenuMapping.Get()})
    {
        if (!Context) continue;
        for (const auto& Binding : Context->GetMappings())
        {
            if (!Binding.Action) continue;
            FString Name = Binding.Action->GetName();
            if (!Name.RemoveFromStart(TEXT("IA_"))) continue;
            const int64 Id = StaticEnum<EVaultControl>()->GetValueByNameString(Name);
            if (Id != INDEX_NONE) Actions.Add(static_cast<EVaultControl>(Id), Binding.Action);
        }
    }
    UE_LOG(LogTemp, Display, TEXT("Vault input assets: %d actions, explore + menu"), Actions.Num());
}

void AVaultCharacter::PawnClientRestart()
{
    Super::PawnClientRestart();
    BuildInput();
    RemoveInput();
    const auto* PC = Cast<APlayerController>(GetController());
    ULocalPlayer* Local = PC ? PC->GetLocalPlayer() : nullptr;
    if (Local)
    {
        auto* Subsystem = Local->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();
        if (Subsystem)
        {
            MappedSubsystem = Subsystem;
            Subsystem->AddMappingContext(Mapping, 0);
            Subsystem->AddMappingContext(MenuMapping, 10);
        }
    }
    InitializeCombat();
}

void AVaultCharacter::RemoveInput()
{
    if (auto* Subsystem = MappedSubsystem.Get())
    {
        Subsystem->RemoveMappingContext(Mapping);
        Subsystem->RemoveMappingContext(MenuMapping);
        MappedSubsystem.Reset();
    }
}

void AVaultCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
    RemoveInput();
    Super::EndPlay(Reason);
}

void AVaultCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInput)
{
    Super::SetupPlayerInputComponent(PlayerInput);
    BuildInput();
    auto* Input = CastChecked<UEnhancedInputComponent>(PlayerInput);
    for (const auto& Entry : Actions)
    {
        const EVaultControl Control = Entry.Key;
        const bool bAxis = Control <= EVaultControl::Zoom;
        Input->BindAction(Entry.Value, bAxis ? ETriggerEvent::Triggered : ETriggerEvent::Started,
            this, &AVaultCharacter::InputTriggered, Control);
        if (Control == EVaultControl::Sprint || Control == EVaultControl::Jump)
        {
            Input->BindAction(Entry.Value, ETriggerEvent::Completed, this, &AVaultCharacter::InputCompleted, Control);
            Input->BindAction(Entry.Value, ETriggerEvent::Canceled, this, &AVaultCharacter::InputCompleted, Control);
        }
    }
}

void AVaultCharacter::InputTriggered(const FInputActionValue& Value, EVaultControl Control)
{
    auto* PC = Cast<AVaultPlayerController>(GetController());
    if (PC)
    {
        switch (Control)
        {
        case EVaultControl::Inventory: PC->OpenPanel(EVaultMenuPanel::Inventory); return;
        case EVaultControl::Character: PC->OpenPanel(EVaultMenuPanel::Character); return;
        case EVaultControl::Map: PC->OpenPanel(EVaultMenuPanel::Map); return;
        case EVaultControl::Settings: PC->OpenPanel(EVaultMenuPanel::Settings); return;
        default: break;
        }
    }
    if (!Combat->IsAlive() || (PC && PC->BlocksGameplayInput()))
    {
        return;
    }

    if (Control == EVaultControl::Forward || Control == EVaultControl::Right)
    {
        const FRotator Yaw(0.f, GetControlRotation().Yaw, 0.f);
        AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(Control == EVaultControl::Forward ? EAxis::X : EAxis::Y), Value.Get<float>());
        return;
    }

    switch (Control)
    {
    case EVaultControl::Look:
        {
            const FVector2D Delta = Value.Get<FVector2D>();
            const float Scale = PC ? PC->GetLookSensitivity() : 1.f;
            AddControllerYawInput(Delta.X * Scale);
            // Mouse2D already reports upward mouse movement as positive Y.
            AddControllerPitchInput(Delta.Y * Scale);
            break;
        }
    case EVaultControl::GamepadLook:
        {
            constexpr float DeadZone = 0.18f;
            const FVector2D Stick = Value.Get<FVector2D>();
            const float Magnitude = FMath::Min(1.f, static_cast<float>(Stick.Size()));
            if (Magnitude > DeadZone)
            {
                const float Scale = (PC ? PC->GetLookSensitivity() : 1.f) * GetWorld()->GetDeltaSeconds() * 130.f;
                const FVector2D Delta = Stick.GetSafeNormal() * ((Magnitude - DeadZone) / (1.f - DeadZone)) * Scale;
                AddControllerYawInput(Delta.X);
                AddControllerPitchInput(Delta.Y);
            }
            break;
        }
    case EVaultControl::Zoom: Arm->TargetArmLength = FMath::Clamp(Arm->TargetArmLength - Value.Get<float>() * 44.f, 270.f, 650.f); break;
    case EVaultControl::Crouch:
        if (bIsCrouched) UnCrouch(); else Crouch();
        break;
    case EVaultControl::Interact: ServerInteract(); break;
    case EVaultControl::QuickSave:
    case EVaultControl::QuickLoad:
        if (PC) PC->QuickCheckpoint(Control == EVaultControl::QuickLoad);
        break;
    case EVaultControl::NextSlot:
        if (PC) PC->CycleCheckpointSlot();
        break;
    case EVaultControl::Jump: Jump(); break;
    case EVaultControl::Sprint: CastChecked<UVaultMovementComponent>(GetCharacterMovement())->SetSprinting(true); break;
    case EVaultControl::Melee: Combat->UseAction(EVaultAction::Melee); break;
    case EVaultControl::Heavy: Combat->UseAction(EVaultAction::Heavy); break;
    case EVaultControl::Bolt: Combat->UseAction(PC && PC->SpellsSwapped() ? EVaultAction::Heal : EVaultAction::Bolt); break;
    case EVaultControl::Dash: Combat->UseAction(EVaultAction::Dash); break;
    case EVaultControl::Heal: Combat->UseAction(PC && PC->SpellsSwapped() ? EVaultAction::Bolt : EVaultAction::Heal); break;
    case EVaultControl::Guard: Combat->UseAction(EVaultAction::Guard); break;
    case EVaultControl::UseFirst:
    case EVaultControl::UseSecond:
    case EVaultControl::UseThird:
    case EVaultControl::UseFourth:
        if (PC)
        {
            PC->UseInventoryIndex(static_cast<int32>(Control) - static_cast<int32>(EVaultControl::UseFirst));
        }
        break;
    default: break;
    }
}

void AVaultCharacter::InputCompleted(const FInputActionValue&, EVaultControl Control)
{
    if (Control == EVaultControl::Sprint)
    {
        CastChecked<UVaultMovementComponent>(GetCharacterMovement())->SetSprinting(false);
    }
    else if (Control == EVaultControl::Jump)
    {
        StopJumping();
    }
}

void AVaultCharacter::OnVitalsChanged()
{
    const float Health = Combat->GetHealth();
    if (HasAuthority() && LastObservedHealth > Health && Health > 0.f)
    {
        Motion->PlayAction(EVaultAnimAction::Hit);
    }
    float Fraction = 0.f;
    const bool bLow = UVaultLessonLibrary::EvaluateLowHealth(Health, Combat->GetMaxHealth(), Fraction);
    if (bLow && !bLowHealth)
    {
        BP_OnLowHealth(Fraction);
        if (auto* PC = Cast<AVaultPlayerController>(GetController()); PC && PC->IsLocalController())
            PC->ShowVaultFeedback(FText::FromString(PC->SpellsSwapped() ? TEXT("生命垂危，按 Q 治疗或使用药剂。") : TEXT("生命垂危，按 R 治疗或使用药剂。")));
    }
    bLowHealth = bLow;
    LastObservedHealth = Health;
    BP_OnVaultVitalsChanged();
}

void AVaultCharacter::BP_OnVaultVitalsChanged_Implementation()
{
    UE_LOG(LogTemp, Verbose, TEXT("Native vault health: %.1f"), Combat->GetHealth());
}

void AVaultCharacter::OnActionPerformed(EVaultAction Action)
{
    if (!HasAuthority())
    {
        return;
    }
    UAISense_Hearing::ReportNoiseEvent(GetWorld(), GetActorLocation(), 1.f, this, 650.f);
    switch (Action)
    {
    case EVaultAction::Melee: Motion->PlayAction(EVaultAnimAction::Melee); break;
    case EVaultAction::Heavy: Motion->PlayAction(EVaultAnimAction::Heavy); break;
    case EVaultAction::Bolt: Motion->PlayAction(EVaultAnimAction::Bolt); break;
    case EVaultAction::Dash: Motion->PlayAction(EVaultAnimAction::Dash); break;
    case EVaultAction::Heal: Motion->PlayAction(EVaultAnimAction::Heal); break;
    case EVaultAction::Guard: Motion->PlayAction(EVaultAnimAction::Guard); break;
    default: break;
    }
}

void AVaultCharacter::OnDefeated(AActor*)
{
    if (!HasAuthority())
    {
        return;
    }
    GetCharacterMovement()->DisableMovement();
    Motion->PlayAction(EVaultAnimAction::Death);
    if (AVaultGameMode* Mode = GetWorld()->GetAuthGameMode<AVaultGameMode>())
    {
        Mode->OnPlayerDefeated(*this);
    }
}

void AVaultCharacter::ServerInteract_Implementation()
{
    if (!Combat->IsAlive()) return;
    const FVector Origin = GetActorLocation();
    const FVector Forward = FRotator(0, GetControlRotation().Yaw, 0).Vector();
    AVaultPickup* Best = nullptr;
    double BestDistance = 260.0;
    for (TActorIterator<AVaultPickup> It(GetWorld()); It; ++It)
    {
        const FVector Offset = It->GetActorLocation() - Origin;
        if (Offset.Size() >= BestDistance || FVector::DotProduct(Forward, Offset.GetSafeNormal2D()) < 0.55) continue;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(VaultReach), true, this);
        Query.AddIgnoredActor(*It);
        if (GetWorld()->LineTraceTestByChannel(Origin, It->GetActorLocation(), ECC_Visibility, Query)) continue;
        Best = *It;
        BestDistance = Offset.Size();
    }
    if (Best) Best->Collect(this);
    else if (auto* PC = Cast<AVaultPlayerController>(GetController()))
        PC->ShowVaultFeedback(FText::FromString(TEXT("面向附近的物品，靠近后再按 G。")));
}
