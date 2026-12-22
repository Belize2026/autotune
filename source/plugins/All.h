#pragma once
// Every plugin built on source/fx, for the test program.
#include "plugins/PixelCrush.h"
#include "plugins/Glitter.h"
#include "plugins/RaveGate.h"
#include "plugins/TimeWarp.h"
#include "plugins/PumpIt.h"
#include "plugins/Wobble.h"
#include "plugins/NightcoreMachine.h"
#include "plugins/RoomCleaner.h"
#include "plugins/OldInternet.h"
#include "plugins/BigStack.h"
#include "plugins/HardKick.h"
#include "plugins/DreamVerb.h"
#include "plugins/EchoIdol.h"
#include "plugins/ChordGhost.h"
#include "plugins/WideEyes.h"
#include "plugins/DrumEnhancer.h"
#include "plugins/Maxxer.h"
#include "plugins/Dizzy.h"
#include "plugins/MixBuddy.h"
#include "plugins/IdolSynth.h"
#include "plugins/DrumLab.h"
#include "plugins/DropMaker.h"
#include "plugins/HookMachine.h"
#include "plugins/SampleLab.h"
#include "plugins/HarmonySquad.h"
#include "plugins/VoiceSwap.h"
#include "plugins/RobotChoir.h"
#include "plugins/ScreamMachine.h"
#include "plugins/LevelBuddy.h"
#include "plugins/LastWord.h"
#include "plugins/OuchRemover.h"
#include "plugins/ClickFixer.h"
#include "plugins/HumSynth.h"
#include "plugins/BeatboxBuddy.h"
#include "plugins/SceneGuitar.h"
#include "plugins/RaveBox.h"
#include "plugins/Idol808.h"
#include "plugins/AcidIdol.h"
#include "plugins/ToyBox.h"
#include "plugins/RubberToys.h"
#include "plugins/FakeSinger.h"
#include "plugins/BreakMachine.h"
#include "plugins/ChordBuddy.h"
#include "plugins/GameSounds.h"
#include "plugins/PadLab.h"

namespace msg::fx
{
struct Entry { const char* key; const Info& (*info)(); std::unique_ptr<Engine> (*make)(); };
template <typename T> Entry entry (const char* key) { return { key, &T::info, [] () -> std::unique_ptr<Engine> { return std::make_unique<T>(); } }; }

inline std::vector<Entry> allPlugins()
{
    return {
        entry<PixelCrush> ("PixelCrush"), entry<Glitter> ("Glitter"), entry<RaveGate> ("RaveGate"), entry<TimeWarp> ("TimeWarp"),
        entry<PumpIt> ("PumpIt"), entry<Wobble> ("Wobble"), entry<NightcoreMachine> ("NightcoreMachine"), entry<RoomCleaner> ("RoomCleaner"),
        entry<OldInternet> ("OldInternet"), entry<BigStack> ("BigStack"), entry<HardKick> ("HardKick"), entry<DreamVerb> ("DreamVerb"),
        entry<EchoIdol> ("EchoIdol"), entry<ChordGhost> ("ChordGhost"), entry<WideEyes> ("WideEyes"), entry<DrumEnhancer> ("DrumEnhancer"),
        entry<Maxxer> ("Maxxer"), entry<Dizzy> ("Dizzy"), entry<MixBuddy> ("MixBuddy"),
        entry<IdolSynth> ("IdolSynth"), entry<DrumLab> ("DrumLab"), entry<DropMaker> ("DropMaker"), entry<HookMachine> ("HookMachine"), entry<SampleLab> ("SampleLab"),
        entry<HarmonySquad> ("HarmonySquad"),
        entry<VoiceSwap> ("VoiceSwap"),
        entry<RobotChoir> ("RobotChoir"),
        entry<ScreamMachine> ("ScreamMachine"),
        entry<LevelBuddy> ("LevelBuddy"),
        entry<LastWord> ("LastWord"),
        entry<OuchRemover> ("OuchRemover"),
        entry<ClickFixer> ("ClickFixer"),
        entry<HumSynth> ("HumSynth"),
        entry<BeatboxBuddy> ("BeatboxBuddy"),
        entry<SceneGuitar> ("SceneGuitar"),
        entry<RaveBox> ("RaveBox"),
        entry<Idol808> ("Idol808"),
        entry<AcidIdol> ("AcidIdol"),
        entry<ToyBox> ("ToyBox"),
        entry<RubberToys> ("RubberToys"),
        entry<FakeSinger> ("FakeSinger"),
        entry<BreakMachine> ("BreakMachine"),
        entry<ChordBuddy> ("ChordBuddy"),
        entry<GameSounds> ("GameSounds"),
        entry<PadLab> ("PadLab"),
    };
}
} // namespace msg::fx
