"""按阶段生成参考解。只在专用目录写入，永远不要用于自己的作业目录。"""
from pathlib import Path
import argparse, subprocess, shutil
root=Path(__file__).resolve().parents[1]
base=root/'Course/Projects/CodexPickup'
parser=argparse.ArgumentParser()
parser.add_argument('stage',type=int,choices=range(1,16))
parser.add_argument('--run',action='store_true')
parser.add_argument('--engine',default=r'C:\Program Files\Epic Games\UE_5.8')
args=parser.parse_args()
n=args.stage
out=root/'Saved/Workshop'/f'{n:02}'/'RuneVault'
def put(name,s):
    p=out/name
    p.parent.mkdir(parents=True,exist_ok=True)
    if not p.exists() or p.read_text('utf8')!=s:
        p.write_text(s,encoding='utf8')
def read(f):return f.read_text('utf-8-sig')
def src(name,s):put('Source/RuneVault/'+name,s)
for path in ['CodexPickup.uproject','Source/CodexPickup.Target.cs','Source/CodexPickupEditor.Target.cs','Source/CodexPickup/CodexPickup.cpp']:
    put(path.replace('CodexPickup','RuneVault'),read(base/path).replace('CodexPickup','RuneVault').replace('"Plugins": [','"Plugins": [{"Name":"GameplayAbilities","Enabled":true},'))
src('RuneVault.Build.cs',read(root/'Source/RuneVault/RuneVault.Build.cs'))
put('Config/DefaultEngine.ini',read(base/'Config/DefaultEngine.ini').replace('CodexPickup.PickupGameMode','RuneVault.LessonMode'))
put('Config/DefaultInput.ini',read(base/'Config/DefaultInput.ini'))
def add(folder,pattern):
    for p in folder.glob(pattern):
        if p.is_file(): src(p.name,read(p))
small=base/'Source/CodexPickup'
if n>=2:
    lesson=read(root/'Course/01-环境搭建/03-章节案例.md').split(chr(96)*3)
    for file,i in [('RotatingCube.h',1),('RotatingCube.cpp',7)]:
        src(file,lesson[i].replace('MYFIRSTUE5PROJECT_API','RUNEVAULT_API'))
if n>=4:add(small,'PickupCharacter.*')
if n>=5:
    add(small,'PickupToken.*')
    add(small,'PickupGameMode.*')
    add(small,'PickupHUD.*')
    if n==5: src('PickupGameMode.cpp',read(small/'PickupGameMode.cpp').replace('HUDClass = APickupHUD::StaticClass();','HUDClass = AHUD::StaticClass();'))
for threshold,pattern in [(7,'VaultGameState.*'),(10,'VaultEncounter.h'),(12,'VaultAbilityAttributes.*'),(13,'VaultProgress.*'),(14,'VaultSaveSubsystem.*')]:
    if n>=threshold:add(root/'Source/RuneVault',pattern)
if n>=9 and not (out/'Content/Characters').exists():shutil.copytree(root/'Content/Characters',out/'Content/Characters')
if n>=12:add(root/'Workshop','LessonAbility.*')
if n>=13:put('Content/Data/Items.csv',read(root/'Content/Data/Items.csv'))
if n==15:
    # 在复制回调验证远端收到的本轮状态，不从客户端访问 GameMode。
    src('VaultGameState.cpp',read(root/'Source/RuneVault/VaultGameState.cpp').replace('#include "VaultGameState.h"', '#include "VaultGameState.h"\n#include "Misc/CommandLine.h"\n#include "Misc/Parse.h"').replace('void AVaultGameState::OnRep_Status()\n{', '''void AVaultGameState::OnRep_Status()
{
    if (GetNetMode()==NM_Client && Status.TeamScore==37 && FParse::Param(FCommandLine::Get(),TEXT("LessonPeer")))
    {
        UE_LOG(LogTemp,Display,TEXT("Lesson peer PASS"));
    }'''))
parent='APickupGameMode'  if n>=5 else 'AGameModeBase'
header='PickupGameMode.h' if n>=5 else 'GameFramework/GameModeBase.h'
src('LessonMode.h',f'''#pragma once
#include "CoreMinimal.h"
#include "{header}"
#include "LessonMode.generated.h"
UCLASS()
class ALessonMode : public {parent}
{{
    GENERATED_BODY()
public:
    ALessonMode();
    virtual void StartPlay() override;
}};
''')
parts=(read(root/'Workshop/Steps.cpp.txt')+'\n'+read(root/'Workshop/Play.cpp.txt')).split('// STAGE ')[1:]
pieces=[p.split('\n',1)[1] for p in parts if int(p.split('\n',1)[0])<=n]
includes='\n'.join(line for p in pieces for line in p.splitlines() if line.startswith('#include'))
body='\n'.join(line for p in pieces for line in p.splitlines() if not line.startswith('#include'))
setup=''
if n>=3:setup+='    DefaultPawnClass = ADefaultPawn::StaticClass();\n'
if n>=4:setup='    DefaultPawnClass = APickupCharacter::StaticClass();\n'
if n>=7:setup+='    GameStateClass = AVaultGameState::StaticClass();\n'
if n==15:
    body=body.replace('Run.TeamScore = GetScore();','Run.TeamScore = FParse::Param(FCommandLine::Get(), TEXT("LessonHost")) ? 37 : GetScore();')
src('LessonMode.cpp','''#include "LessonMode.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HAL/PlatformMisc.h"
'''+includes+'''
ALessonMode::ALessonMode()
{
'''+setup+'''}
void ALessonMode::StartPlay()
{
    Super::StartPlay();
    const bool Test = FParse::Param(FCommandLine::Get(), TEXT("LessonTest"));
    FTimerHandle Handle;
    GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this,[this,Test]()
    {
        auto* PC = GetWorld()->GetFirstPlayerController();
        if (!PC || !PC->GetPawn()) { UE_LOG(LogTemp,Error,TEXT("Missing pawn")); return; }
        APawn* Hero = PC->GetPawn();
        bool OK = Hero->GetWorld() == GetWorld();
'''+body+'''
        if (Test)
        {
            UE_LOG(LogTemp,Display,TEXT("Lesson '''+str(n)+''' %s"),OK ? TEXT("PASS") : TEXT("FAIL"));
            FPlatformMisc::RequestExitWithStatus(false,OK ? 0 : 1);
        }
    }),0.3f,false);
}
''')
project=out/'RuneVault.uproject'
print(project,flush=True)
if args.run:
    engine=Path(args.engine)/'Engine'
    log=out.parent/'Build.log'
    with log.open('w') as dest:
        subprocess.run([engine/'Build/BatchFiles/Build.bat','RuneVaultEditor','Win64','Development',f'-Project={project}','-NoPCH','-DisableUnity','-WaitMutex','-NoHotReload'],stdout=dest,stderr=subprocess.STDOUT,check=True)
    log=out.parent/'Run.log'
    subprocess.run([engine/'Binaries/Win64/UnrealEditor-Cmd.exe',project,'-game','-nullrhi','-unattended','-nosound','-LessonTest','-VaultSmokeTest',f'-abslog={log}'],timeout=180,check=True,creationflags=subprocess.CREATE_NO_WINDOW)
    if f'Lesson {n} PASS' not in read(log):raise RuntimeError(log)
    print(f'Lesson {n} PASS',flush=True)
    if n==15:
        from Peer import test
        test(engine/'Binaries/Win64/UnrealEditor-Cmd.exe',project,out.parent)
