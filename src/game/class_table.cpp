// The side-scrolling levels' class table (0x0806a828, returned by 0x080033cc)
// and the empty saved-state hooks some classes register (size / default:
// 0x0801f5b4 / 0x0801f5b8, 0x08002574 / 0x08002578, 0x08020ca8 / 0x08020cac,
// 0x08021358 / 0x0802135c, 0x08021e04 / 0x08021e08, 0x08023e24 / 0x08023e28,
// 0x08024994 / 0x08024998, 0x0802491c / 0x08024920, 0x080246c0 / 0x080246c4;
// SideScrollingEndLevel's 0x0802da0c / 0x0802da10). Hand-converted from the ROM.
#include "game/actions.hpp"
#include "game/anim.hpp"
#include "game/cutscene.hpp"
#include "game/dialogue.hpp"
#include "game/fades.hpp"
#include "game/hud.hpp"
#include "game/logic.hpp"
#include "game/placed_timer.hpp"
#include "game/side_scrolling_chase.hpp"
#include "game/side_scrolling_curious.hpp"
#include "game/side_scrolling_damagable.hpp"
#include "game/side_scrolling_misc.hpp"
#include "game/side_scrolling_npc.hpp"
#include "game/side_scrolling_pickup.hpp"
#include "game/side_scrolling_platform.hpp"
#include "game/side_scrolling_props.hpp"
#include "game/side_scrolling_trap.hpp"
#include "game/sound.hpp"
#include "game/structure_event.hpp"
#include "game/text.hpp"
#include "game/triggers.hpp"
#include "game/ui.hpp"
#include "game/world_map.hpp"

namespace game {

namespace {
// Several classes register "no saved state" with these two (each class has its
// own copy in the ROM, at the addresses above and four bytes later).
u32 NoState() { return 0; }
void NoDefault(const PlacedObjectDef*, void*) {}

template <class T> u32 StateSize() { return T::SavedStateSize(); }
template <class T, class S> void Default(const PlacedObjectDef* def, void* out) {
    T::DefaultState(def, static_cast<S*>(out));
}

// SideScrollingEndLevel keeps one byte: whether it was reached.
u32 EndLevelStateSize() { return 4; }  // 0x0802da0c
void EndLevelDefault(const PlacedObjectDef*, void* out) { *static_cast<u8*>(out) = 0; }  // 0x0802da10

const PlacedClassEntry kSideScrollingClasses[] = {
    {"StartPosition", nullptr, &LoadStartPosition, nullptr},
    {"RespawnPosition", &NoState, &NoDefault, &RespawnPosition::Create},
    {"Waypoint", nullptr, nullptr, &Waypoint::Create},
    {"UI_MessageBox", nullptr, nullptr, &PlacedMessageBox::Create},
    {"UI_Button", nullptr, nullptr, &UIButton::Create},
    {"UI_StructureEvent", nullptr, nullptr, &StructureEvent::Create},
    {"UI_MapSteppingStone", nullptr, nullptr, &UIMapSteppingStone::Create},
    {"UI_LayerScroll", &StateSize<UILayerScroll>, &Default<UILayerScroll, UILayerScroll::State>,
     &UILayerScroll::Create},
    {"PlacedAnimation", &StateSize<PlacedAnimation>,
     &Default<PlacedAnimation, PlacedAnimation::State>, &PlacedAnimation::Create},
    {"UI_KeypadObserver", nullptr, nullptr, &UIKeypadObserver::Create},
    {"UI_PasswordCharacter", nullptr, nullptr, &UIPasswordCharacter::Create},
    {"UI_PasswordWatcher", nullptr, nullptr, &UIPasswordWatcher::Create},
    {"FadeAction", nullptr, nullptr, &FadeAction::Create},
    {"FadeToColourAction", nullptr, nullptr, &FadeToColourAction::Create},
    {"PalCycleAction", nullptr, nullptr, &PalCycleAction::Create},
    {"MsgDrivenGauge", nullptr, nullptr, &MsgDrivenGauge::Create},
    {"HUDNumericDisplay", nullptr, nullptr, &HUDNumericDisplay::Create},
    {"PlacedTimer", &NoState, &NoDefault, &PlacedTimer::Create},
    {"Spawner", nullptr, nullptr, &Spawner::Create},
    {"Hint", &NoState, &NoDefault, &Hint::Create},
    {"Accumulator", &NoState, &NoDefault, &Accumulator::Create},
    {"Toggle", nullptr, nullptr, &Toggle::Create},
    {"Platform", nullptr, nullptr, &SideScrollingPlatform::Create},
    {"TriggerBox", &StateSize<TriggerBox>, &Default<TriggerBox, u8>, &TriggerBox::Create},
    {"LogicSwitch", &StateSize<LogicSwitch>, &Default<LogicSwitch, u8>, &LogicSwitch::Create},
    {"LevelCompleteAction", nullptr, nullptr, &LevelCompleteAction::Create},
    {"Pickup", nullptr, nullptr, &SideScrollingPickup::Create},
    {"TransformPlayerAction", nullptr, nullptr, &TransformPlayerAction::Create},
    {"PushAction", nullptr, nullptr, &PushAction::Create},
    {"ScreenReferenceBox", nullptr, nullptr, nullptr},
    {"POG_GenerateBox", nullptr, nullptr, &POG_GenerateBox::Create},
    {"CameraRegion", nullptr, nullptr, &CameraRegion::Create},
    {"AreaFade", nullptr, nullptr, &PlacedAreaFade::Create},
    {"RandomTargetNotifier", &NoState, &NoDefault, &RandomTargetNotifier::Create},
    {"GameVariableAccessor", nullptr, nullptr, &GameVariableAccessor::Create},
    {"NPC", &StateSize<SideScrollingNPC>, &Default<SideScrollingNPC, u8>, &SideScrollingNPC::Create},
    {"NPCFriendly", nullptr, nullptr, &NPCFriendly::Create},
    {"Rope_SS", &StateSize<SideScrollingRope>, &Default<SideScrollingRope, u8>,
     &SideScrollingRope::Create},
    {"Chaseable", nullptr, nullptr, &SideScrollingBackgroundChaseable::Create},
    {"AutoWalker", nullptr, nullptr, &SideScrollingAutoWalker::Create},
    {"TextBanner", nullptr, nullptr, &PlacedTextBanner::Create},
    // TutorialStation uses PlayerCutsceneAction's factory function.
    {"TutorialStation", &NoState, &NoDefault, &PlayerCutsceneAction::Create},
    {"PlayerCutsceneAction", nullptr, nullptr, &PlayerCutsceneAction::Create},
    {"SpeechBubble", &NoState, &NoDefault, &PlacedSpeechBubble::Create},
    {"CutSceneEvent", nullptr, nullptr, &CutSceneEvent::Create},
    {"CutsceneManager", &NoState, &NoDefault, &CutsceneManager::Create},
    {"BasicDamagable", &StateSize<SideScrollingBasicDamagable>,
     &Default<SideScrollingBasicDamagable, u8>, &SideScrollingBasicDamagable::Create},
    {"CuriousObject", &StateSize<SideScrollingCuriousObject>,
     &Default<SideScrollingCuriousObject, u8>, &SideScrollingCuriousObject::Create},
    {"Trap", &NoState, &NoDefault, &SideScrollingTrap::Create},
    {"PlacedSong", nullptr, nullptr, &PlacedSong::Create},
    {"PlacedAmbientSound", nullptr, nullptr, &PlacedAmbientSound::Create},
    // DamagePitBox shares TriggerBox's saved state.
    {"DamagePitBox", &StateSize<TriggerBox>, &Default<TriggerBox, u8>, &DamagePitBox::Create},
    {"Balloon", nullptr, nullptr, &SideScrollingBalloon::Create},
    {"Trampoline", nullptr, nullptr, &SideScrollingTrampoline::Create},
    {"SideScrollingRespawn", &StateSize<SideScrollingRespawnPoint>,
     &Default<SideScrollingRespawnPoint, u8>, &SideScrollingRespawnPoint::Create},
    {"SideScrollingEndLevel", &EndLevelStateSize, &EndLevelDefault, &SideScrollingEndLevel::Create},
    {nullptr, nullptr, nullptr, nullptr},
};
}  // namespace

const PlacedClassEntry* SideScrollingClassTable() { return kSideScrollingClasses; }

}  // namespace game
