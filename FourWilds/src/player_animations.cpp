#include <player_animations.h>

#include <fourwilds_common.h>

using namespace Thane;

Str( Idle                   );
Str( Walk                   );

Str( PlayerIdleFramesNorth  );
Str( PlayerIdleFramesWest   );
Str( PlayerIdleFramesSouth  );

Str( PlayerWalkFramesNorth  );
Str( PlayerWalkFramesWest   );
Str( PlayerWalkFramesSouth  );

Str( PlayerIdleAnimSequence );
Str( PlayerWalkAnimSequence );
Str( PlayerAnimSet          );

namespace Player {
    namespace AnimationFiles {
        constexpr char Idle[]         = "animations/Player/PlayerIdle/IdleAnimSequence.thebble";
        constexpr char Walk[]         = "animations/Player/PlayerWalk/WalkAnimSequence.thebble";
        constexpr char StateMachine[] = "animations/Player/PlayerStateMachine.thebble";
    }

    static constexpr int s_DirectionCount = 4;
    static constexpr float s_IdleFramesPerSecond = 5.0f;
    static constexpr float s_WalkFramesPerSecond = 10.0f;
    static constexpr float s_SlowestWalk = 0.1f;

    static Ref<AnimSequence> MakeSequence(const std::string& codeName, float framesPerSecond, const std::string& north, const std::string& west, const std::string& south) {
        Ref<Flipbook> westFrames = AssetManager::Load<Flipbook>(west);

        Ref<AnimSequence> sequence = CreateRef<AnimSequence>(s_DirectionCount);
        sequence->SetCodeName(codeName);
        sequence->SetFramesPerSecond(framesPerSecond);

        sequence->SetDirection(Direction::East, westFrames, true);
        sequence->SetDirection(Direction::North, AssetManager::Load<Flipbook>(north));
        sequence->SetDirection(Direction::West, westFrames);
        sequence->SetDirection(Direction::South, AssetManager::Load<Flipbook>(south));

        return sequence;
    }

    void SaveAnimations() {
        Ref<AnimSequence> idle = MakeSequence(Str::PlayerIdleAnimSequence, s_IdleFramesPerSecond, Str::PlayerIdleFramesNorth, Str::PlayerIdleFramesWest, Str::PlayerIdleFramesSouth);
        Ref<AnimSequence> walk = MakeSequence(Str::PlayerWalkAnimSequence, s_WalkFramesPerSecond, Str::PlayerWalkFramesNorth, Str::PlayerWalkFramesWest, Str::PlayerWalkFramesSouth);
        walk->AddNotify(1, Str::Step);
        walk->AddNotify(4, Str::Step);

        AssetManager::Save(idle, AnimationFiles::Idle);
        AssetManager::Save(walk, AnimationFiles::Walk);

        Ref<AnimSet> moves = CreateRef<AnimSet>();
        moves->SetCodeName(Str::PlayerAnimSet);
        moves->AddSequence(Str::Idle, idle);
        moves->AddSequence(Str::Walk, walk);

        Ref<AnimStateMachine> stateMachine = CreateRef<AnimStateMachine>(moves);
        stateMachine->AddState(Str::Idle, Str::Idle);
        stateMachine->AddState(Str::Walk, Str::Walk);
        stateMachine->AddTransition(Str::Idle, Str::Walk).When(Str::Speed, AnimCompare::Greater, s_SlowestWalk);
        stateMachine->AddTransition(Str::Walk, Str::Idle).When(Str::Speed, AnimCompare::LessEqual, s_SlowestWalk);

        AssetManager::Save(stateMachine, AnimationFiles::StateMachine);
    }
}
