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
#include "plugins/HotSauce.h"
#include "plugins/SceneAmp.h"
#include "plugins/BuildUp.h"
#include "plugins/SliceShuffle.h"
#include "plugins/SayAh.h"
#include "plugins/FreezeFrame.h"
#include "plugins/SpinMe.h"
#include "plugins/ScratchIt.h"
#include "plugins/AlienRadio.h"
#include "plugins/WhereAmI.h"
#include "plugins/LoopPedal.h"
#include "plugins/EasyEq.h"
#include "plugins/EasySqueeze.h"
#include "plugins/CarTest.h"
#include "plugins/MakeRoom.h"
#include "plugins/PitchMirror.h"
#include "plugins/VibeMatch.h"
#include "plugins/KeyBuddy.h"
#include "plugins/SpeedShop.h"
#include "plugins/LyricPad.h"
#include "plugins/SadPiano.h"
#include "plugins/NoteSurgeon.h"
#include "plugins/RobotPopstar.h"
#include "plugins/HypeCrew.h"
#include "plugins/VoiceCrack.h"
#include "plugins/BreatheIn.h"
#include "plugins/Stardust.h"
#include "plugins/AnythingKeys.h"
#include "plugins/FlipIt.h"
#include "plugins/DrumSwap.h"
#include "plugins/ArpAttack.h"
#include "plugins/MonsterGrowl.h"
#include "plugins/KickFactory.h"
#include "plugins/HatTrick.h"
#include "plugins/DramaQueen.h"
#include "plugins/SlapHappy.h"
#include "plugins/Doodle.h"
#include "plugins/FingerPaint.h"
#include "plugins/SplitPersonality.h"
#include "plugins/SwingSet.h"
#include "plugins/RainyDay.h"
#include "plugins/Oops.h"
#include "plugins/SideBySide.h"
#include "plugins/ReadyToUpload.h"
#include "plugins/SongMap.h"
#include "plugins/BackMeUp.h"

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
        entry<HotSauce> ("HotSauce"),
        entry<SceneAmp> ("SceneAmp"),
        entry<BuildUp> ("BuildUp"),
        entry<SliceShuffle> ("SliceShuffle"),
        entry<SayAh> ("SayAh"),
        entry<FreezeFrame> ("FreezeFrame"),
        entry<SpinMe> ("SpinMe"),
        entry<ScratchIt> ("ScratchIt"),
        entry<AlienRadio> ("AlienRadio"),
        entry<WhereAmI> ("WhereAmI"),
        entry<LoopPedal> ("LoopPedal"),
        entry<EasyEq> ("EasyEq"),
        entry<EasySqueeze> ("EasySqueeze"),
        entry<CarTest> ("CarTest"),
        entry<MakeRoom> ("MakeRoom"),
        entry<PitchMirror> ("PitchMirror"),
        entry<VibeMatch> ("VibeMatch"),
        entry<KeyBuddy> ("KeyBuddy"),
        entry<SpeedShop> ("SpeedShop"),
        entry<LyricPad> ("LyricPad"),
        entry<SadPiano> ("SadPiano"),
        entry<NoteSurgeon> ("NoteSurgeon"),
        entry<RobotPopstar> ("RobotPopstar"),
        entry<HypeCrew> ("HypeCrew"),
        entry<VoiceCrack> ("VoiceCrack"),
        entry<BreatheIn> ("BreatheIn"),
        entry<Stardust> ("Stardust"),
        entry<AnythingKeys> ("AnythingKeys"),
        entry<FlipIt> ("FlipIt"),
        entry<DrumSwap> ("DrumSwap"),
        entry<ArpAttack> ("ArpAttack"),
        entry<MonsterGrowl> ("MonsterGrowl"),
        entry<KickFactory> ("KickFactory"),
        entry<HatTrick> ("HatTrick"),
        entry<DramaQueen> ("DramaQueen"),
        entry<SlapHappy> ("SlapHappy"),
        entry<Doodle> ("Doodle"),
        entry<FingerPaint> ("FingerPaint"),
        entry<SplitPersonality> ("SplitPersonality"),
        entry<SwingSet> ("SwingSet"),
        entry<RainyDay> ("RainyDay"),
        entry<Oops> ("Oops"),
        entry<SideBySide> ("SideBySide"),
        entry<ReadyToUpload> ("ReadyToUpload"),
        entry<SongMap> ("SongMap"),
        entry<BackMeUp> ("BackMeUp"),
    };
}
} // namespace msg::fx
