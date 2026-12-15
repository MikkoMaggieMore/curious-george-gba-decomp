// The side-scrolling screen and the level screen (0x08027b1c..0x08027bd4,
// 0x0802dc98..0x0802e698), and the player holder (0x0804bdb8 / 0x0804bdd4).
// Hand-converted from the ROM.
#include "game/play_screen.hpp"
#include "game/display.hpp"
#include "game/fades.hpp"
#include "game/physics.hpp"
#include "game/side_scrolling_pickup.hpp"
#include "game/side_scrolling_player.hpp"
#include "game/sound.hpp"
#include "game/world.hpp"
#include "game/world_map.hpp"

namespace game {

PlayerRef* gPlayerRef = nullptr;
CollisionClass* gCollisionClass2b80 = nullptr;

namespace {
void CreatePlayerRef() { gPlayerRef = new PlayerRef{nullptr}; }  // 0x0804bdb8
void DestroyPlayerRef() { delete gPlayerRef; }                   // 0x0804bdd4

void SetHandler(CollisionClass* cls, const CollisionClass* other, u32 member,
                void (*thunk)(Entity*, HitBox*, Entity*, HitBox*,
                             const CollisionClass::Handler*)) {
    CollisionClass::Handler& h = cls->handlers[other->id];
    h.member[0] = member;
    h.member[1] = 4;
    h.call = thunk;
}

// The handlers creatures have: against creatures (member index 0x1c) and
// against the 0x02002b80 class (index 0x20); platforms against creatures
// (index 0x1c). Each lookup registers the class first if it is missing.
void SetUpCollisionClasses() {
    CollisionManager* c = gCollision;
    SetHandler(c->RegisterClass(&CollisionManager::kCreatureTag),
               c->RegisterClass(&CollisionManager::kCreatureTag), 0x1c0000, &CollisionThunkA);
    SetHandler(c->RegisterClass(&CollisionManager::kCreatureTag),
               c->RegisterClass(&gCollisionClass2b80), 0x200000, &CollisionThunkB);
    SetHandler(c->RegisterClass(&CollisionManager::kPlatformTag),
               c->RegisterClass(&CollisionManager::kCreatureTag), 0x1c0000, &CollisionThunkC);
}

void FinishFrame() {
    FlushKilledObjects();
    DrawSprites();
    gDisplay->RespawnRefresh();
}
}  // namespace

// ---------------------------------------------------------------- SideScrollingScreen
void SideScrollingScreen::SetUpLevel() {
    unknown_7c_ = 0;
    CreatePlayerRef();
    PhysicsWorld::Create();
    CollisionManager::Create();
    SetUpCollisionClasses();
    PersistentObjects::Create();
    ResetLevelStart();
    ResetLevelBounds();
}

// Load the level and its map around the start point, make the player, and
// run the first frame. With restartAt, the start point moves there once the
// level's objects are loaded: loading the StartPosition object sets the
// level's own start, which must not win over the checkpoint.
static void LoadLevel(SideScrollingScreen* screen, u32 level,
                      void (SideScrollingScreen::*createPlayer)(Fixed, Fixed, u8, u8, u8, u8),
                      const Entity::Position* restartAt = nullptr) {
    Level::Create();
    gLevel->Begin(SideScrollingClassTable(), 6, 6);
    gLevel->LoadGroup(level, 0xffff, 0, true);  // streamed (0x0802df2c, 0x0802e30c)
    gLevel->setViewLayer(StartLayer());
    if (restartAt) {
        SetRespawnPixelX(u16(restartAt->x >> 8));
        SetRespawnPixelY(u16(restartAt->y >> 8));
        SetStartValue16(1);
    }
    gDisplay->LoadMap(1, level, RespawnPixelX() - 120, RespawnPixelY() - 80, true);
    const BackgroundLayer* map = gDisplay->map.layers[StartLayer()];
    SetLevelBoundsIfUnset(0, 0, u16(map->MapWidthBlocks() << 5), u16(map->MapHeightBlocks() << 5));
    Camera::Create();
    gCamera->Init(StartLayer(), ToFixed(RespawnPixelX()), ToFixed(RespawnPixelY()));
    (screen->*createPlayer)(ToFixed(RespawnPixelX()), ToFixed(RespawnPixelY()), u8(StartLayer()),
                            StartValue16(), StartValue14(), LevelStartFlag());
    gLevel->SpawnGroup(0);
    FinishFrame();
    gPhysics->Update();
}

void SideScrollingScreen::Start(u32 level) {
    SetUpLevel();
    PlacedAreaFade::ResetLevel();
    LoadLevel(this, level, &SideScrollingScreen::CreatePlayer);
    PlayScreen::Start(level);
    UpdateObjectsNow();
    gScreenFader->FadeToNormal(30);
    gScreenFader->WaitForFade();
    KeyDoubleTaps::Create();
    EffectPool::Create();
    ClearCollected();
}

// Start again at (x, y), George's checkpoint: the start point moves there.
void SideScrollingScreen::Restart(u32 level, Fixed x, Fixed y) {
    SetUpLevel();
    const Entity::Position at = {x, y};
    LoadLevel(this, level, &SideScrollingScreen::CreatePlayer, &at);
    ApplyMusicVolume(MusicVolumeSetting());
    StepVolumeFades();
    PlayLevelMusic(u8(level));
    PlayScreen::Start(level);
    OnStart();
    gScreenFader->FadeToNormal(30);
    gScreenFader->WaitForFade();
    KeyDoubleTaps::Create();
    EffectPool::Create();
}

void SideScrollingScreen::Stop(bool clearScore) {
    PlayScreen::Stop(clearScore);
    StopSong();
    KeyDoubleTaps::Destroy();
    if (!gScreenFader->ColourFadeDone()) {
        gScreenFader->FadeToColour(30, 0);
        gScreenFader->WaitForFade();
    }
    EffectPool::Destroy();
    ForgetPlayer();
    gPersistentObjects->KillAll();
    gCamera->ReleaseTarget();
    Camera::Destroy();
    gLevel->End();
    FlushKilledObjects();
    DrawSprites();
    RunTasks();
    gDisplay->RespawnRefresh();
    WaitForVBlank();
    Level::Destroy();
    PersistentObjects::Destroy();
    gDisplay->UnloadMap();
    CollisionManager::Destroy();
    PhysicsWorld::Destroy();
    DestroyPlayerRef();
}

void SideScrollingScreen::Update() {
    gEffects->Update();
    gKeyDoubleTaps->Update();
    SideScrollingPickup::Tick();
    gPhysics->Update();
    gCollision->EndFrame();
    gCamera->Update();
    PlayScreen::Update();
}

// Background layer 0 is blended over the others by the area-fade level.
void SideScrollingScreen::OnStart() {
    SetBlendMode(1);
    SetBlendLayer(0, 1);
    SetBlendLayer(1, 2);
    SetBlendLayer(2, 2);
    SetBlendLayer(3, 2);
    SetBlendSprites(2);
    SetBlendAlpha(u8(PlacedAreaFade::Level()), u8(16 - PlacedAreaFade::Level()));
}

// ---------------------------------------------------------------- LevelScreen
PlayScreen* NewLevelScreen() { return new LevelScreen; }

bool LevelScreen::ShouldSpawnGroup(u16 slot, u8) {
    gLevel->LoadGroup(0x36, 0, slot, false);
    return true;
}

void LevelScreen::CreatePlayer(Fixed x, Fixed y, u8 layer, u8, u8 startValue14, u8 startFlag17) {
    gPlayerRef->player = new (PoolAlloc(SizedFor<SideScrollingPlayer, 0x1c4>()))
        SideScrollingPlayer(x, y, layer, startValue14, startFlag17);
    Entity::Position p;
    gPlayerRef->player->vf0B(&p);
    gCamera->SnapTo(p);
}

void LevelScreen::ForgetPlayer() { gPlayerRef->player = nullptr; }

}  // namespace game
