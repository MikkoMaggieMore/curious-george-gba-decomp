// Cutscene objects, hand-converted from the ROM.
#include "game/cutscene.hpp"
#include "game/world.hpp"

namespace game {

// ---------------------------------------------------------------- CutSceneEvent
const char* const CutSceneEvent::kTypeName = "CutSceneEvent";

// Factory entry "CutSceneEvent" (table 0x0806aae8).
Entity* CutSceneEvent::Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<CutSceneEvent, 0x3c>())) CutSceneEvent(type, def);
}

CutSceneEvent::CutSceneEvent(u16 type, const PlacedObjectDef* def)
    : Entity(type, ToFixed(def->x), ToFixed(def->y), 0x20), def_(static_cast<const CutSceneEventDef*>(def)) {}

CutSceneEvent::~CutSceneEvent() {
    if (observing_ && gPlayerInterface) gPlayerInterface->RemoveObserver(this);
}

bool CutSceneEvent::Run() {
    flags_ |= kFlagActive;
    if (!observing_) {
        gPlayerInterface->AddObserver(this);
        observing_ = true;
    }
    PlayerInterface* player = gPlayerInterface;
    switch (def_->command) {
    case kStandHere:          player->StandAt(GetPosition()); break;
    case kCommand16A:         player->Command16(7, def_->arg); break;
    case kCommand16B:         player->Command16(1, def_->arg); break;
    case kReleaseCamera:      player->ReleaseCamera(); break;
    case kLockCameraHere: {
        const Position p = GetPosition();
        player->LockCameraAt(p.x, p.y);
        break;
    }
    case kMoveCameraHere: {
        const Position p = GetPosition();
        player->MoveCameraTo(p.x, p.y);
        break;
    }
    case kLockCameraInPlace: player->LockCameraHere(); break;
    case kEnterCutscene:      player->EnterCutsceneMode(); break;
    case kExitCutscene:       player->ExitCutsceneMode(); break;
    case kClearBodyFlag:      player->ClearBodyFlag(); break;
    case kSetBodyFlag:        player->SetBodyFlag(); break;
    case kStopSong:           StopSong(); break;
    case kCommand25:          player->Command25(); break;
    case kLevelIntro:         player->StartLevelIntro(); break;
    case kLevelEnd:           player->StartLevelEnd(); break;
    case kGameEnd:            player->StartGameEnd(); break;
    case kFreeze:             player->Freeze(); break;
    case kRocket:             player->StartRocket(); break;
    case kBubble:             player->StartBubble(); break;
    case kCommand31:          player->Command31(); break;
    case kBalloonMinigame:    player->StartBalloonMinigame(); break;
    default:                  return false;  // 9, 22 and anything larger
    }
    return true;
}

// The player finished the command.
void CutSceneEvent::OnEvent08() {
    SendMessageToTargets(&def_->onDone, this, kMsgTrigger);
    if (gPlayerInterface) gPlayerInterface->RemoveObserver(this);
    observing_ = false;
    if (def_->once) {
        flags_ = (flags_ & ~(1u << 3)) | (1u << 1);  // flag bits 1 and 3: meaning unknown
        Kill();
    }
}

}  // namespace game
