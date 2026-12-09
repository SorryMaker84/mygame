#pragma once

#include "CoreMinimal.h"
#include "InputAction.h"
#include "UObject/GCObject.h"
#include "UObject/GarbageCollection.h"

// An isolated commandlet exercise. Never force a full collection during a game.
namespace VaultMemoryLesson
{
class FOwner final : public FGCObject
{
public:
    TObjectPtr<UObject> Held;
    virtual FString GetReferencerName() const override { return TEXT("VaultMemoryLesson"); }
    virtual void AddReferencedObjects(FReferenceCollector& Collector) override
    {
        Collector.AddReferencedObject(Held);
    }
};

struct FClock : public TSharedFromThis<FClock>
{
    struct FEntry { double At; TFunction<void()> Callback; };
    TArray<FEntry> Entries;
    double Time = 0;
    void Advance(double Seconds)
    {
        Time += Seconds;
        TArray<FEntry> Pending = MoveTemp(Entries);
        for (FEntry& Job : Pending)
        {
            if (Job.At <= Time) Job.Callback();
            else Entries.Add(MoveTemp(Job));
        }
    }
};

inline bool Run()
{
    FOwner Owner;
    Owner.Held = NewObject<UInputAction>();
    TWeakObjectPtr<UObject> Tracked(Owner.Held);
    TWeakObjectPtr<UObject> Rooted(NewObject<UInputAction>());
    Rooted->AddToRoot();
    CollectGarbage(RF_NoFlags, true);
    const bool bHeld = Tracked.IsValid() && Rooted.IsValid();
    if (Rooted.IsValid()) Rooted->RemoveFromRoot();
    Owner.Held = nullptr;
    CollectGarbage(RF_NoFlags, true);

    TSharedPtr<FClock> Clock = MakeShared<FClock>();
    TWeakPtr<FClock> Weak(Clock);
    int32 Calls = 0;
    Clock->Entries.Add({1.0, [Weak, &Calls]() { if (Weak.Pin()) ++Calls; }});
    Clock->Advance(0.5);
    if (Calls != 0) return false;
    Clock->Advance(0.5);
    Clock->Advance(1.0);
    Clock->Entries.Add({5.0, [Weak]() { (void)Weak.Pin(); }});
    Clock.Reset();
    const bool bOk = bHeld && !Tracked.IsValid() && !Rooted.IsValid() && Calls == 1 && !Weak.IsValid();
    UE_LOG(LogTemp, Display, TEXT("VaultMemoryLesson %s: GC roots, FGCObject, weak timer ownership"), bOk ? TEXT("PASS") : TEXT("FAIL"));
    return bOk;
}
}
