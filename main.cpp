#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <dirent.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <mutex>
#include <pthread.h>
#include <random>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

#include <media/NdkMediaCodec.h>
#include <media/NdkMediaExtractor.h>
#include <media/NdkMediaFormat.h>

// Runtime loader for libmediandk.so (eliminates link-time -lmediandk dependency)
struct DynMediaNdk {
    void* lib = nullptr;
    AMediaExtractor* (*Extractor_new)() = nullptr;
    media_status_t   (*Extractor_delete)(AMediaExtractor*) = nullptr;
    media_status_t   (*Extractor_setDataSourceFd)(AMediaExtractor*, int, off64_t, off64_t) = nullptr;
    size_t           (*Extractor_getTrackCount)(AMediaExtractor*) = nullptr;
    AMediaFormat*    (*Extractor_getTrackFormat)(AMediaExtractor*, size_t) = nullptr;
    media_status_t   (*Extractor_selectTrack)(AMediaExtractor*, size_t) = nullptr;
    ssize_t          (*Extractor_readSampleData)(AMediaExtractor*, uint8_t*, size_t) = nullptr;
    int64_t          (*Extractor_getSampleTime)(AMediaExtractor*) = nullptr;
    bool             (*Extractor_advance)(AMediaExtractor*) = nullptr;

    media_status_t   (*Format_delete)(AMediaFormat*) = nullptr;
    bool             (*Format_getString)(AMediaFormat*, const char*, const char**) = nullptr;
    bool             (*Format_getInt32)(AMediaFormat*, const char*, int32_t*) = nullptr;

    AMediaCodec*     (*Codec_createDecoderByType)(const char*) = nullptr;
    media_status_t   (*Codec_delete)(AMediaCodec*) = nullptr;
    media_status_t   (*Codec_configure)(AMediaCodec*, const AMediaFormat*, ANativeWindow*, AMediaCrypto*, uint32_t) = nullptr;
    media_status_t   (*Codec_start)(AMediaCodec*) = nullptr;
    media_status_t   (*Codec_stop)(AMediaCodec*) = nullptr;
    ssize_t          (*Codec_dequeueInputBuffer)(AMediaCodec*, int64_t) = nullptr;
    uint8_t*         (*Codec_getInputBuffer)(AMediaCodec*, size_t, size_t*) = nullptr;
    media_status_t   (*Codec_queueInputBuffer)(AMediaCodec*, size_t, off_t, size_t, uint64_t, uint32_t) = nullptr;
    ssize_t          (*Codec_dequeueOutputBuffer)(AMediaCodec*, AMediaCodecBufferInfo*, int64_t) = nullptr;
    uint8_t*         (*Codec_getOutputBuffer)(AMediaCodec*, size_t, size_t*) = nullptr;
    media_status_t   (*Codec_releaseOutputBuffer)(AMediaCodec*, size_t, bool) = nullptr;
    AMediaFormat*    (*Codec_getOutputFormat)(AMediaCodec*) = nullptr;

    bool Init()
    {
        if (Extractor_new) return true;
        if (!lib) lib = dlopen("libmediandk.so", RTLD_LAZY);
        if (!lib) return false;

        Extractor_new              = (decltype(Extractor_new))dlsym(lib, "AMediaExtractor_new");
        Extractor_delete           = (decltype(Extractor_delete))dlsym(lib, "AMediaExtractor_delete");
        Extractor_setDataSourceFd  = (decltype(Extractor_setDataSourceFd))dlsym(lib, "AMediaExtractor_setDataSourceFd");
        Extractor_getTrackCount    = (decltype(Extractor_getTrackCount))dlsym(lib, "AMediaExtractor_getTrackCount");
        Extractor_getTrackFormat   = (decltype(Extractor_getTrackFormat))dlsym(lib, "AMediaExtractor_getTrackFormat");
        Extractor_selectTrack      = (decltype(Extractor_selectTrack))dlsym(lib, "AMediaExtractor_selectTrack");
        Extractor_readSampleData   = (decltype(Extractor_readSampleData))dlsym(lib, "AMediaExtractor_readSampleData");
        Extractor_getSampleTime    = (decltype(Extractor_getSampleTime))dlsym(lib, "AMediaExtractor_getSampleTime");
        Extractor_advance          = (decltype(Extractor_advance))dlsym(lib, "AMediaExtractor_advance");

        Format_delete              = (decltype(Format_delete))dlsym(lib, "AMediaFormat_delete");
        Format_getString           = (decltype(Format_getString))dlsym(lib, "AMediaFormat_getString");
        Format_getInt32            = (decltype(Format_getInt32))dlsym(lib, "AMediaFormat_getInt32");

        Codec_createDecoderByType  = (decltype(Codec_createDecoderByType))dlsym(lib, "AMediaCodec_createDecoderByType");
        Codec_delete               = (decltype(Codec_delete))dlsym(lib, "AMediaCodec_delete");
        Codec_configure            = (decltype(Codec_configure))dlsym(lib, "AMediaCodec_configure");
        Codec_start                = (decltype(Codec_start))dlsym(lib, "AMediaCodec_start");
        Codec_stop                 = (decltype(Codec_stop))dlsym(lib, "AMediaCodec_stop");
        Codec_dequeueInputBuffer   = (decltype(Codec_dequeueInputBuffer))dlsym(lib, "AMediaCodec_dequeueInputBuffer");
        Codec_getInputBuffer       = (decltype(Codec_getInputBuffer))dlsym(lib, "AMediaCodec_getInputBuffer");
        Codec_queueInputBuffer     = (decltype(Codec_queueInputBuffer))dlsym(lib, "AMediaCodec_queueInputBuffer");
        Codec_dequeueOutputBuffer  = (decltype(Codec_dequeueOutputBuffer))dlsym(lib, "AMediaCodec_dequeueOutputBuffer");
        Codec_getOutputBuffer      = (decltype(Codec_getOutputBuffer))dlsym(lib, "AMediaCodec_getOutputBuffer");
        Codec_releaseOutputBuffer  = (decltype(Codec_releaseOutputBuffer))dlsym(lib, "AMediaCodec_releaseOutputBuffer");
        Codec_getOutputFormat      = (decltype(Codec_getOutputFormat))dlsym(lib, "AMediaCodec_getOutputFormat");

        return (Extractor_new && Extractor_selectTrack && Codec_createDecoderByType && Codec_start);
    }
} gMediaNdk;
#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>

#include <mod/amlmod.h>
#include <mod/logger.h>
#include <mod/config.h>
#include "isautils.h"

MYMODCFG(net.ahmed.totalmods, TotalMods, 6.2, Ahmed)
BEGIN_DEPLIST()
    ADD_DEPENDENCY_VER(net.rusjj.aml, 1.0.0.6)
    ADD_DEPENDENCY_VER(net.rusjj.gtasa.utils, 1.3.0)
END_DEPLIST()

ISAUtils* sautils = nullptr;

// Native GTASA functions
typedef void* (*FindPlayerPed_t)(int playerIndex);
typedef int (*GetPedRef_t)(void* ped);
typedef int (*GetVehicleRef_t)(void* veh);
typedef float (*FindGroundZForCoord_t)(float x, float y);
struct CVector {
    float x, y, z;
};

#if defined(__aarch64__) || defined(__LP64__)
constexpr bool      kIs64Bit           = true;
constexpr uintptr_t kOffPlacementPos   = 0x08;
constexpr uintptr_t kOffPlaceableMat   = 0x18;
constexpr uintptr_t kOffEntityRwObject = 0x20;
constexpr uintptr_t kOffRsGlobalW      = 0x08;
constexpr uintptr_t kOffRsGlobalH      = 0x0C;
#else
constexpr bool      kIs64Bit           = false;
constexpr uintptr_t kOffPlacementPos   = 0x04;
constexpr uintptr_t kOffPlaceableMat   = 0x14;
constexpr uintptr_t kOffEntityRwObject = 0x18;
constexpr uintptr_t kOffRsGlobalW      = 0x04;
constexpr uintptr_t kOffRsGlobalH      = 0x08;
#endif

typedef void (*SetClumpAlpha_t)(void* clump, int alpha);
typedef void* (*GetVehicle_t)(int handle);
typedef void* (*GetPed_t)(int handle);
typedef bool (*VehIsPedMember_t)(const void* veh, const void* ped);
typedef void* (*FindPlayerVehicle_t)(int playerIndex, bool bRemote);
typedef void (*CPhysical_ApplyCollision_t)(void* self, void* other, void* colPoint, float& impulseA, float& impulseB);
typedef void (*CPhysical_ApplySoftCollision_t)(void* self, void* other, void* colPoint, float& impulseA, float& impulseB);
typedef bool (*CPhysical_ApplyFriction_t)(void* self, void* other, float friction, void* colPoint);
typedef void (*CPhysical_AttachEntityToEntity_t)(void* self, void* targetEntity, CVector offset, CVector rotation);
typedef void (*CPhysical_DettachEntityFromEntity_t)(void* self, float x, float y, float z, bool bCreateCol);
typedef void (*SetWeaponLockOnTarget_t)(void* ped, void* targetEntity);
typedef void (*MarkTarget_t)(int index, CVector pos, uint8_t r, uint8_t g, uint8_t b, uint8_t a, float size, bool bPulsate);
typedef void (*ClearCrossHairImm_t)(int index);
typedef void (*ClearAllCrosshairs_t)();
typedef bool (*PedCanBeTargetted_t)(void* playerPed, void* targetPed);
typedef void* (*FindPedToAttack_t)(void* playerPed);
typedef bool (*CalcScreenCoors_t)(const CVector& worldPos, CVector* outScreenPos, float* outScaleX, float* outScaleY);
typedef bool (*IsTargetingActive_t)();

GetPed_t                fnGetPed                   = nullptr;
SetWeaponLockOnTarget_t Orig_SetWeaponLockOnTarget = nullptr;
MarkTarget_t            Orig_MarkTarget            = nullptr;
ClearCrossHairImm_t     fnClearCrossHairImm        = nullptr;
ClearAllCrosshairs_t    fnClearAllCrosshairs       = nullptr;
PedCanBeTargetted_t     Orig_PedCanBeTargetted     = nullptr;
FindPedToAttack_t       Orig_FindPedToAttack       = nullptr;
CalcScreenCoors_t       fnCalcScreenCoors          = nullptr;
IsTargetingActive_t     fnIsTargetingActive        = nullptr;

void*                   gLockedTargetEntity        = nullptr;
void*                   gAimedVehiclePtr           = nullptr;
int                     gAimedVehicleHandle        = 0;
typedef void (*ClearWeapon_t)(void* ped, int weaponType);
typedef void (*GiveWeapon_t)(void* ped, int weaponType, uint32_t ammo, bool likeUnused);
typedef bool (*CanPickUpWeapon_t)(int weaponType);
typedef int  (*GenerateNewPickup_t)(CVector coors, uint32_t modelId, uint8_t pickupType, uint32_t ammo, uint32_t moneyPerDay, bool isEmpty, char* message);

ClearWeapon_t       fnClearWeapon          = nullptr;
GiveWeapon_t        Orig_GiveWeapon        = nullptr;
CanPickUpWeapon_t   Orig_CanPickUpWeapon   = nullptr;
GenerateNewPickup_t Orig_GenerateNewPickup = nullptr;

struct CRGBA {
    uint8_t r, g, b, a;
    uint32_t ToU32() const {
        return (uint32_t)r | ((uint32_t)g << 8) | ((uint32_t)b << 16) | ((uint32_t)a << 24);
    }
};

typedef void (*Draw2DPolygon_t)(float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4, const CRGBA& color);
typedef void (*CFont_SetScale_t)(float w, float h);
typedef void (*CFont_SetColor_t)(const CRGBA* color);
typedef void (*CFont_SetFontStyle_t)(uint8_t style);
typedef void (*CFont_SetOrientation_t)(uint8_t align);
typedef void (*CFont_SetEdge_t)(int8_t edge);
typedef void (*CFont_SetDropColor_t)(const CRGBA* color);
typedef void (*CFont_SetDropShadowPosition_t)(int8_t pos);
typedef void (*CFont_SetProportional_t)(uint8_t prop);
typedef void (*CFont_SetJustify_t)(uint8_t just);
typedef void (*CFont_SetBackground_t)(uint8_t bg, uint8_t includeWrap);
typedef void (*CFont_SetCentreSize_t)(float size);
typedef void (*CFont_PrintString_t)(float x, float y, uint16_t* text);
typedef void (*CFont_RenderFontBuffer_t)();
typedef void (*AsciiToGxtChar_t)(const char* src, uint16_t* dst);
typedef int (*OS_ScreenDim_t)();
typedef void (*Render2dStuff_t)();
typedef void (*PopVoidFn_t)();
typedef void (*PopAddToPopulation_t)(float minDist, float maxDist, float minDistOnScreen, float maxDistOnScreen);
typedef void (*ExtinguishPoint_t)(void* fireMgr, CVector point, float range);
typedef void (*FightHitCar_t)(void* self, void* ped, void* veh, CVector* hitPos, CVector* hitDir, int16_t compId, uint8_t isKick);

FindPlayerPed_t fnFindPlayerPed = nullptr;
GetPedRef_t fnGetPedRef = nullptr;
GetVehicleRef_t fnGetVehicleRef = nullptr;
FindGroundZForCoord_t fnFindGroundZ = nullptr;
SetClumpAlpha_t fnSetClumpAlpha = nullptr;
GetVehicle_t fnGetVehicle = nullptr;
VehIsPedMember_t fnVehIsDriver = nullptr;
VehIsPedMember_t fnVehIsPassenger = nullptr;
FindPlayerVehicle_t fnFindPlayerVehicle = nullptr;
CPhysical_ApplyCollision_t Orig_ApplyCollisionPhys = nullptr;
CPhysical_ApplySoftCollision_t Orig_ApplySoftCollision = nullptr;
CPhysical_ApplyFriction_t Orig_ApplyFrictionPhys = nullptr;
CPhysical_AttachEntityToEntity_t fnAttachEntityToEntity = nullptr;
CPhysical_DettachEntityFromEntity_t fnDettachEntityFromEntity = nullptr;
CPhysical_DettachEntityFromEntity_t Orig_DettachEntityFromEntity = nullptr;

void* pRsGlobal = nullptr;
OS_ScreenDim_t fnScreenGetWidth = nullptr;
OS_ScreenDim_t fnScreenGetHeight = nullptr;
AsciiToGxtChar_t fnAsciiToGxtChar = nullptr;
Render2dStuff_t Orig_Render2dStuff = nullptr;
bool bRender2dHooked = false;
float* pPedDensityMultiplier = nullptr;
int*   pMaxPedsInUse         = nullptr;
int*   pTotalPeds            = nullptr;
PopVoidFn_t fnManageAllPopulation    = nullptr;
PopAddToPopulation_t fnAddToPopulation = nullptr;
void* pFireManager = nullptr;
ExtinguishPoint_t fnExtinguishPoint = nullptr;
FightHitCar_t Orig_FightHitCar = nullptr;

Draw2DPolygon_t fnDraw2DPolygon = nullptr;
CFont_SetScale_t fnFontSetScale = nullptr;
CFont_SetColor_t fnFontSetColor = nullptr;
CFont_SetFontStyle_t fnFontSetFontStyle = nullptr;
CFont_SetOrientation_t fnFontSetOrientation = nullptr;
CFont_SetEdge_t fnFontSetEdge = nullptr;
CFont_SetDropColor_t fnFontSetDropColor = nullptr;
CFont_SetDropShadowPosition_t fnFontSetDropShadow = nullptr;
CFont_SetProportional_t fnFontSetProportional = nullptr;
CFont_SetJustify_t fnFontSetJustify = nullptr;
CFont_SetBackground_t fnFontSetBackground = nullptr;
CFont_SetCentreSize_t fnFontSetCentreSize = nullptr;
CFont_PrintString_t fnFontPrintString = nullptr;
CFont_RenderFontBuffer_t fnFontRenderBuffer = nullptr;

// ----------------------------------------------------
// Configurable Settings (saved to totalmods.ini)
// ----------------------------------------------------
// 1. Super Carry Mod
bool bCarryEnabled      = true;
bool bNoKnucklesEnabled = true;

// Simple toggle for whether guns can trigger Super Carry (0 = Unarmed/Melee Only, 1 = All Guns Allowed)
bool bCarryWithGuns = false;
const char* kCarryGunModeItems[] = { "Unarmed/Melee Only", "All Guns Allowed" };
int nCarThrowForceIdx = 1; // 0=0.8x, 1=1.4x (default), 2=2.2x, 3=3.5x
int nPedThrowForceIdx = 1; // 0=45, 1=78 (default), 2=110, 3=150

// 2. Super Punch
int nSuperPunchLevel  = 5; // 0 = Off, 1..10 = Power

// 3. Speed Boost
int nSpeedBoostLevel  = 1; // 0 = Off, 1 = Turbo, 2 = Wild

// 4. No Reload & Inf Ammo
bool bNoReloadEnabled = true;

// 5. Landmine
bool bLandmineEnabled = true;

// 6. Speed Meter HUD + Armor
bool bSpeedMeter      = true;

// 7. Heavy Car (Simple ON/OFF)
bool bHeavyCarEnabled = true;

// Standalone Car Magnet (works for any car without needing Dozer Shield)
bool bCarMagnetEnabled  = true;
int  nMagnetLaunchPower = 10; // 0..100 numeric power (default 10)
static char gMagnetPowerStrs[101][8]{};
static const char* kMagnetPowerItems[101]{};
static bool bMagnetPowerStringsInit = false;

// 8. Door Control
bool bDoorControl     = true;

// 9. Auto No-Flip
bool bNoFlipEnabled   = true;

// 10. More Peds & Driving Spawn Fix
bool bMorePedsEnabled = true;
uint64_t gLastPedPopTickMs = 0ULL;
int gOrigMaxPedsInUse = 0;
bool bPedPopRestored = true;

// Setting item labels
const char* kYesNoItems[] = { "FEM_OFF", "FEM_ON" };
const char* kRemoveKnuckItems[] = { "Press to Remove" };
const char* kCarThrowForceItems[] = { "0.8x", "1.4x", "2.2x", "3.5x" };
const char* kPedThrowForceItems[] = { "45", "78", "110", "150" };
const char* kPunchLevelItems[] = {
    "Off (0)", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10"
};
const char* kBoostLevelItems[] = {
    "Off", "Turbo", "Wild"
};

const float kCarForces[] = { 0.8f, 1.4f, 2.2f, 3.5f };
const float kPedForces[] = { 45.0f, 78.0f, 110.0f, 150.0f };
const float kBoostMultipliers[] = { 0.0f, 1.38f, 1.50f };

// ----------------------------------------------------
// State variables & Timers
// ----------------------------------------------------
int carriedCar = 0;
void* carriedCarPtr = nullptr;
int carriedPed = 0;
void* carriedPedPtr = nullptr;
int anchorObj = 0;
int playerActor = 0;
bool bCarryAssetsLoaded = false;
bool bPrevUpDown = false;
bool bPrevDownCarry = false;
void* gSuperPunchHitVehPtr = nullptr;
int gLastSuperPunchVehHandle = 0;
uint64_t gLastSuperPunchVehMs = 0ULL;
bool bIgnoreUpUntilRelease = false;
int nCarryHoldFrames = 0;
const int kDropHoldFrames = 14; // ~0.45s hold on D-pad Up to gently place down

uint64_t lastBoostTimeMs = 0;
uint64_t lastDoorTimeMs = 0;
int lockedPlayerCar = 0;
int prevDrivenDoorCar = 0;
bool bManuallyUnlockedCurCar = false;
int recentUnlockedCar = 0;
uint64_t recentUnlockUntilMs = 0ULL;
uint64_t doorToastExpireMs = 0;
bool bDoorToastLocked = false;
bool bPrevDoorLeft = false;
bool bPrevDoorRight = false;
bool bMineAssetsLoaded = false;

struct LandmineSlot {
    int objHandle = 0;
    uint64_t spawnTimeMs = 0;
    bool spawned = false;
    bool armed = false;
    float plantX = 0.0f;
    float plantY = 0.0f;
    float plantZ = 0.0f;
};
constexpr int kMaxMines = 8;
LandmineSlot mines[kMaxMines];
uint64_t lastPlantTriggerMs = 0;
bool bPrevLeftDpad = false;

bool bDozerActive = false;
bool bPrevDozerCombo = false;
int dozerCar = 0;
int dozerObj1 = 0;
int dozerObj2 = 0;
bool bDozerAssetsLoaded = false;

int   gMagnetCar = 0;
void* gMagnetCarPtr = nullptr;
void* gMagnetHostVehPtr = nullptr;
int   gMagnetCapturableCar = 0;
bool  gMagnetAttached = false;
bool  gAllowMagnetDetach = false;
uintptr_t sAttachedToFieldOffset = 0;
bool  bPrevCircleBtn = false;
bool  bPrevL3Btn = false;
bool  bMagnetBurning = false;
bool  bMagnetExploded = false;
struct ArmedMagnetBomb {
    bool active = false;
    int carHandle = 0;
    int fxHandle = 0;
    uint64_t explodeAtMs = 0ULL;
};
constexpr int kMaxArmedMagnetBombs = 8;
ArmedMagnetBomb gArmedMagnetBombs[kMaxArmedMagnetBombs];
uint64_t gMagnetToastExpireMs = 0ULL;
uint64_t gMagnetCooldownUntilMs = 0ULL;

// ----------------------------------------------------
// SCM Opcodes
// ----------------------------------------------------
const SCRIPT_COMMAND CMD_GET_PLAYER_ACTOR         = { 0x01F5, "iv" };
const SCRIPT_COMMAND CMD_IS_PLAYER_DEFINED      = { 0x0256, "i" };
const SCRIPT_COMMAND CMD_IS_HID_PRESSED         = { 0x0A90, "i" };
const SCRIPT_COMMAND CMD_IS_CURRENT_WEAPON      = { 0x02D8, "ii" };
const SCRIPT_COMMAND CMD_REMOVE_WEAPON          = { 0x0555, "ii" };
const SCRIPT_COMMAND CMD_GET_CURRENT_WEAPON     = { 0x0470, "iv" };
const SCRIPT_COMMAND CMD_GET_AMMO_IN_WEAPON     = { 0x041A, "iiv" };
const SCRIPT_COMMAND CMD_SET_CHAR_AMMO          = { 0x017B, "iii" };
const SCRIPT_COMMAND CMD_IS_ACTOR_DRIVING       = { 0x00DF, "i" };
const SCRIPT_COMMAND CMD_GET_ACTOR_CAR          = { 0x03C0, "iv" };
const SCRIPT_COMMAND CMD_IS_ACTOR_IN_CAR        = { 0x00DB, "ii" };
const SCRIPT_COMMAND CMD_IS_ACTOR_TOUCHING_CAR  = { 0x0547, "ii" };
const SCRIPT_COMMAND CMD_GET_CAR_SPEED          = { 0x02E3, "iv" };
const SCRIPT_COMMAND CMD_SET_CAR_SPEED          = { 0x04BA, "if" };
const SCRIPT_COMMAND CMD_STORE_ACTOR_POS        = { 0x00A0, "ivvv" };
const SCRIPT_COMMAND CMD_GET_CAR_IN_SPHERE      = { 0x073E, "ffffiv" };
const SCRIPT_COMMAND CMD_GET_ACTOR_IN_SPHERE    = { 0x08E5, "ffffv" };
const SCRIPT_COMMAND CMD_IS_CAR_DEFINED         = { 0x056E, "i" };
const SCRIPT_COMMAND CMD_IS_CAR_WRECKED         = { 0x0119, "i" };
const SCRIPT_COMMAND CMD_IS_ACTOR_DEFINED       = { 0x056D, "i" };
const SCRIPT_COMMAND CMD_IS_ACTOR_DEAD          = { 0x0118, "i" };
const SCRIPT_COMMAND CMD_TURN_OFF_ENGINE        = { 0x02D4, "i" };
const SCRIPT_COMMAND CMD_PERFORM_ANIM           = { 0x0812, "issfiiiii" };
const SCRIPT_COMMAND CMD_STORE_OFFSET_ACTOR     = { 0x04C4, "ifffvvv" };
const SCRIPT_COMMAND CMD_SET_CAR_VELOCITY       = { 0x07D5, "iffffff" };
const SCRIPT_COMMAND CMD_SET_CAR_COLLISION      = { 0x099A, "ii" };
const SCRIPT_COMMAND CMD_SET_CAR_LOCKED         = { 0x0519, "ii" };
const SCRIPT_COMMAND CMD_CREATE_OBJECT          = { 0x0107, "ifffv" };
const SCRIPT_COMMAND CMD_DESTROY_OBJECT         = { 0x0108, "i" };
const SCRIPT_COMMAND CMD_SET_OBJ_VISIBILITY     = { 0x0750, "ii" };
const SCRIPT_COMMAND CMD_SET_OBJ_COLLISION      = { 0x0382, "ii" };
const SCRIPT_COMMAND CMD_ATTACH_OBJ_TO_ACTOR    = { 0x069B, "iiffffff" };
const SCRIPT_COMMAND CMD_ATTACH_CAR_TO_OBJ      = { 0x0939, "iiffffff" };
const SCRIPT_COMMAND CMD_CLEAR_ACTOR_TASK       = { 0x0687, "i" };
const SCRIPT_COMMAND CMD_ENABLE_ACTOR_COLLISION = { 0x0619, "ii" };
const SCRIPT_COMMAND CMD_PUT_ACTOR_AT           = { 0x00A1, "ifff" };
const SCRIPT_COMMAND CMD_PUT_ACTOR_NO_GANG      = { 0x08C7, "ifff" };
const SCRIPT_COMMAND CMD_SET_ACTOR_VELOCITY     = { 0x083C, "ifff" };
const SCRIPT_COMMAND CMD_SET_ACTOR_HEALTH       = { 0x0223, "ii" };
const SCRIPT_COMMAND CMD_DIE_HEADSHOTTED        = { 0x0321, "i" };
const SCRIPT_COMMAND CMD_IS_ACTOR_SWIMMING      = { 0x0965, "i" };
const SCRIPT_COMMAND CMD_IS_ACTOR_CROUCHING     = { 0x0597, "i" };
const SCRIPT_COMMAND CMD_REMOVE_ACTOR_REF       = { 0x01C2, "i" };
const SCRIPT_COMMAND CMD_GET_CAMERA_POS         = { 0x068D, "vvv" };
const SCRIPT_COMMAND CMD_GET_CAMERA_TARGET      = { 0x068E, "vvv" };
const SCRIPT_COMMAND CMD_GET_CAR_DRIVER         = { 0x046C, "iv" };
const SCRIPT_COMMAND CMD_SET_ACTOR_LOCKED_CAR   = { 0x039E, "ii" };

const SCRIPT_COMMAND CMD_ACTOR_DAMAGED_BY_ACTOR = { 0x051A, "ii" };
const SCRIPT_COMMAND CMD_ACTOR_HIT_BY_WEAPON    = { 0x031D, "ii" };
const SCRIPT_COMMAND CMD_CLEAR_ACTOR_DAMAGE     = { 0x0467, "i" };
const SCRIPT_COMMAND CMD_CAR_DAMAGED_BY_ACTOR   = { 0x051C, "ii" };
const SCRIPT_COMMAND CMD_CAR_HIT_BY_WEAPON      = { 0x031E, "ii" };
const SCRIPT_COMMAND CMD_CLEAR_CAR_DAMAGE       = { 0x0468, "i" };
const SCRIPT_COMMAND CMD_DAMAGE_CAR_COMP_B      = { 0x073C, "ii" };

const SCRIPT_COMMAND CMD_LOAD_ANIMATION         = { 0x04ED, "s" };
const SCRIPT_COMMAND CMD_IS_ANIM_LOADED         = { 0x04EE, "s" };
const SCRIPT_COMMAND CMD_IS_ACTOR_IN_WATER      = { 0x04AD, "i" };
const SCRIPT_COMMAND CMD_IS_ACTOR_STOPPED       = { 0x02A0, "i" };
const SCRIPT_COMMAND CMD_PERFORM_ANIM_BOMB      = { 0x0605, "issfiiiii" };
const SCRIPT_COMMAND CMD_DOES_OBJECT_EXIST      = { 0x03CA, "i" };
const SCRIPT_COMMAND CMD_STORE_OBJECT_POS       = { 0x01BB, "ivvv" };
const SCRIPT_COMMAND CMD_ANYTHING_IN_CUBE       = { 0x0339, "ffffffiiiii" };
const SCRIPT_COMMAND CMD_ACTOR_COLLIDING_OBJ    = { 0x0179, "ii" };
const SCRIPT_COMMAND CMD_IS_CUTSCENE_LOADED     = { 0x06B9, "" };
const SCRIPT_COMMAND CMD_SOUNDLESS_EXPLOSION    = { 0x0565, "fffi" };
const SCRIPT_COMMAND CMD_CREATE_EXPLOSION       = { 0x0948, "fffif" };

const SCRIPT_COMMAND CMD_IS_DRIVING_BIKE        = { 0x047A, "i" };
const SCRIPT_COMMAND CMD_IS_DRIVING_BOAT        = { 0x04A7, "i" };
const SCRIPT_COMMAND CMD_IS_DRIVING_FLYING      = { 0x04C8, "i" };
const SCRIPT_COMMAND CMD_IS_DRIVING_PLANE       = { 0x04AB, "i" };
const SCRIPT_COMMAND CMD_IS_DRIVING_HELI        = { 0x04A9, "i" };
const SCRIPT_COMMAND CMD_SET_CAR_HEALTH         = { 0x0224, "ii" };
const SCRIPT_COMMAND CMD_GET_CAR_HEALTH         = { 0x0227, "iv" };
const SCRIPT_COMMAND CMD_EXPLODE_CAR            = { 0x020B, "i" };
const SCRIPT_COMMAND CMD_CREATE_FX_ON_CAR       = { 0x066B, "sifffiv" };
const SCRIPT_COMMAND CMD_PLAY_FX_SYSTEM         = { 0x064C, "i" };
const SCRIPT_COMMAND CMD_KILL_FX_SYSTEM         = { 0x0650, "i" };
const SCRIPT_COMMAND CMD_SET_CAR_IMMUNITIES     = { 0x02AC, "iiiiii" };
const SCRIPT_COMMAND CMD_MAKE_CAR_VERY_HEAVY    = { 0x01EC, "ii" };
const SCRIPT_COMMAND CMD_SET_CAR_APPLY_DMG      = { 0x03F5, "ii" };
const SCRIPT_COMMAND CMD_DETACH_CAR             = { 0x0684, "ifffi" };
const SCRIPT_COMMAND CMD_STAY_ON_BIKE           = { 0x08C6, "ii" };
const SCRIPT_COMMAND CMD_TEXT_LETTER_SIZE       = { 0x033F, "ff" };
const SCRIPT_COMMAND CMD_TEXT_ALIGN_RIGHT       = { 0x03E4, "i" };
const SCRIPT_COMMAND CMD_TEXT_RGBA              = { 0x0340, "iiii" };
const SCRIPT_COMMAND CMD_TEXT_FONT              = { 0x0349, "i" };
const SCRIPT_COMMAND CMD_DRAW_TEXT_1NUMBER      = { 0x045A, "ffsi" };
const SCRIPT_COMMAND CMD_PLAY_SOUND             = { 0x018C, "ifff" };
const SCRIPT_COMMAND CMD_SHOW_TEXT_STYLED       = { 0x00BA, "sii" };
const SCRIPT_COMMAND CMD_SET_CAR_DOOR_STATUS    = { 0x020A, "ii" };
const SCRIPT_COMMAND CMD_SET_PED_DENSITY_MULT   = { 0x03DE, "f" };
const SCRIPT_COMMAND CMD_GET_CAR_Y_ANGLE        = { 0x06BE, "iv" };
const SCRIPT_COMMAND CMD_GET_JOYSTICK_OFFSET    = { 0x0494, "ivvvv" };
const SCRIPT_COMMAND CMD_SET_CAR_ROT_VELOCITY   = { 0x07DB, "ifff" };
const SCRIPT_COMMAND CMD_ATTACH_OBJ_TO_CAR      = { 0x0681, "iiffffff" };
const SCRIPT_COMMAND CMD_DETACH_OBJECT          = { 0x0682, "ifffi" };

uint64_t GetNowMs()
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000ULL + (uint64_t)(ts.tv_nsec / 1000000ULL);
}

// ----------------------------------------------------
// 1. Super Carry Functions
// ----------------------------------------------------
void SetVehicleAlpha(void* vehPtr, int alpha)
{
    if (!vehPtr || !fnSetClumpAlpha) return;
    void* clump = *(void**)((uintptr_t)vehPtr + kOffEntityRwObject);
    if (clump)
    {
        fnSetClumpAlpha(clump, alpha);
    }
}

void OnRenderVehicle(void* vehPtr)
{
    if (carriedCarPtr != nullptr && vehPtr == carriedCarPtr)
    {
        SetVehicleAlpha(vehPtr, 64); // 75% transparent while carried
    }
}

void DrawRect2D(float x, float y, float w, float h, const CRGBA& col)
{
    if (!fnDraw2DPolygon) return;
    // GTA:SA CSprite2d::DrawRect calls Draw2DPolygon with (TL, TR, BL, BR)
    fnDraw2DPolygon(x, y, x + w, y, x, y + h, x + w, y + h, col);
}

void DrawPadlockIcon(float cx, float cy, float sz, bool locked, const CRGBA& accentCol, const CRGBA& bgCol)
{
    // Lock body
    float bodyW = sz * 0.86f;
    float bodyH = sz * 0.62f;
    float bodyX = cx - bodyW * 0.5f;
    float bodyY = cy - bodyH * 0.15f;
    DrawRect2D(bodyX, bodyY, bodyW, bodyH, accentCol);

    // Keyhole cutout inside lock body
    float khW = sz * 0.16f;
    float khH = sz * 0.24f;
    DrawRect2D(cx - khW * 0.5f, bodyY + bodyH * 0.32f, khW, khH, bgCol);

    // Shackle (closed U-loop when locked; lifted & open on the right when unlocked)
    float shackleW = sz * 0.56f;
    float shackleH = sz * 0.44f;
    float thick    = sz * 0.13f;
    float shackleX = cx - shackleW * 0.5f;
    float liftY    = locked ? 0.0f : (sz * 0.20f);
    float shackleY = bodyY - shackleH + (thick * 0.4f) - liftY;

    // Top bar of shackle
    DrawRect2D(shackleX, shackleY, shackleW, thick, accentCol);
    // Left arm of shackle (anchored)
    DrawRect2D(shackleX, shackleY, thick, shackleH + liftY, accentCol);
    // Right arm of shackle (full height when locked; lifted gap when unlocked)
    float rightArmH = locked ? shackleH : (shackleH * 0.52f);
    DrawRect2D(shackleX + shackleW - thick, shackleY, thick, rightArmH, accentCol);
}

void DrawMagnetIcon2D(float cx, float cy, float sz, const CRGBA& col)
{
    // Unified pure-white U-shaped magnet drawn with 2D polygons
    float legW = sz * 0.24f;
    float legH = sz * 0.64f;
    float spanW = sz * 0.76f;
    float leftX = cx - spanW * 0.5f;
    float rightX = cx + spanW * 0.5f - legW;
    float topY = cy - sz * 0.44f;
    float botArchY = topY + legH;
    float archH = sz * 0.24f;

    DrawRect2D(leftX, topY, legW, legH, col);
    DrawRect2D(rightX, topY, legW, legH, col);
    DrawRect2D(leftX, botArchY, spanW, archH, col);
}

void DrawSmallMagnetHud(int screenW, int screenH, float scale, uint64_t nowMs)
{
    if (!bCarMagnetEnabled) return;
    bool hasCapturable = (!gMagnetAttached && gMagnetCapturableCar != 0);
    if (!gMagnetAttached && !hasCapturable && nowMs >= gMagnetToastExpireMs) return;

    float alphaFactor = 1.0f;
    if (!gMagnetAttached && !hasCapturable && nowMs < gMagnetToastExpireMs)
    {
        uint64_t rem = gMagnetToastExpireMs - nowMs;
        if (rem < 250ULL) alphaFactor = (float)rem / 250.0f;
    }

    float s = scale * 0.95f;
    if (s < 0.72f) s = 0.72f;

    bool hasFont = (fnFontPrintString != nullptr && fnFontRenderBuffer != nullptr);
    const char* statusTxt = gMagnetAttached ? (bMagnetBurning ? "MAGNET: BURNING!" : (bMagnetExploded ? "MAGNET: BLAST [L3]" : "MAGNET: LOCK [L3]")) : "MAGNET: GRAB [O]";
    float pillW = hasFont ? (252.0f * s) : (48.0f * s);
    float pillH = 44.0f * s;
    float pillX = 10.0f * scale;
    float pillY = (float)screenH * 0.028f;
    float border = 1.8f * s;

    uint8_t bgA    = (uint8_t)(205.0f * alphaFactor);
    uint8_t whiteA = (uint8_t)(255.0f * alphaFactor);

    CRGBA bgCol    = { 12, 14, 18, bgA };
    CRGBA whiteCol = { 255, 255, 255, whiteA };

    DrawRect2D(pillX - border, pillY - border, pillW + border * 2.0f, pillH + border * 2.0f, whiteCol);
    DrawRect2D(pillX, pillY, pillW, pillH, bgCol);

    float iconSz = 24.0f * s;
    float iconCx = pillX + (20.0f * s);
    float iconCy = pillY + (pillH * 0.50f);
    DrawMagnetIcon2D(iconCx, iconCy, iconSz, whiteCol);

    if (hasFont)
    {
        uint16_t u16Msg[32]{};
        if (fnAsciiToGxtChar)
        {
            fnAsciiToGxtChar(statusTxt, u16Msg);
        }
        else
        {
            for (int i = 0; statusTxt[i] && i < 30; ++i)
                u16Msg[i] = (uint16_t)(uint8_t)statusTxt[i];
        }

        if (fnFontSetScale)        fnFontSetScale(0.70f * s, 1.38f * s);
        if (fnFontSetFontStyle)    fnFontSetFontStyle(2);
        if (fnFontSetOrientation)  fnFontSetOrientation(1);
        if (fnFontSetJustify)      fnFontSetJustify(0);
        if (fnFontSetProportional) fnFontSetProportional(1);
        if (fnFontSetBackground)   fnFontSetBackground(0, 0);
        if (fnFontSetEdge)         fnFontSetEdge(1);
        if (fnFontSetDropShadow)   fnFontSetDropShadow(0);
        CRGBA dropCol = { 0, 0, 0, whiteA };
        if (fnFontSetDropColor)    fnFontSetDropColor(&dropCol);
        if (fnFontSetColor)        fnFontSetColor(&whiteCol);
        if (fnFontSetCentreSize)   fnFontSetCentreSize((float)screenW);

        fnFontPrintString(pillX + (40.0f * s), pillY + (9.0f * s), u16Msg);
        fnFontRenderBuffer();
    }
}

void OnRenderHud(void* data)
{
    if (!fnDraw2DPolygon) return;

    uint64_t nowMs = GetNowMs();
    int screenW = fnScreenGetWidth ? fnScreenGetWidth() : 0;
    int screenH = fnScreenGetHeight ? fnScreenGetHeight() : 0;
    if ((screenW <= 100 || screenH <= 100) && pRsGlobal)
    {
        int w = *(int*)((uintptr_t)pRsGlobal + kOffRsGlobalW);
        int h = *(int*)((uintptr_t)pRsGlobal + kOffRsGlobalH);
        if (w > 100 && h > 100) { screenW = w; screenH = h; }
    }
    if (screenW <= 100 || screenH <= 100) { screenW = 1280; screenH = 720; }

    float scale = (float)screenH / 720.0f;
    if (scale < 0.7f) scale = 0.7f;

    if (nowMs >= doorToastExpireMs) return;

    uint64_t remainMs = doorToastExpireMs - nowMs;
    float alphaFactor = 1.0f;
    if (remainMs < 250ULL) alphaFactor = (float)remainMs / 250.0f;

    bool hasFont = (fnFontPrintString != nullptr && fnFontRenderBuffer != nullptr);
    float pillW = hasFont ? ((bDoorToastLocked ? 235.0f : 275.0f) * scale) : (72.0f * scale);
    float pillH = 54.0f * scale;
    float pillX = ((float)screenW - pillW) * 0.5f;
    float pillY = (float)screenH * 0.13f;
    float border = 2.5f * scale;

    uint8_t bgA     = (uint8_t)(215.0f * alphaFactor);
    uint8_t accentA = (uint8_t)(255.0f * alphaFactor);

    CRGBA bgCol     = { 15, 18, 25, bgA };
    CRGBA accentCol = bDoorToastLocked
        ? CRGBA{ 255, 75, 75, accentA }   // Red accent for LOCKED
        : CRGBA{ 65, 225, 125, accentA }; // Green accent for UNLOCKED

    // Outer accent border + dark inner card (SkipAnyMission overlay template)
    DrawRect2D(pillX - border, pillY - border, pillW + border * 2.0f, pillH + border * 2.0f, accentCol);
    DrawRect2D(pillX, pillY, pillW, pillH, bgCol);

    // Vector padlock icon (centered if font missing, or left-aligned beside text)
    float iconSize = 28.0f * scale;
    float iconCx   = hasFont ? (pillX + (30.0f * scale)) : (pillX + pillW * 0.5f);
    float iconCy   = pillY + (pillH * 0.52f);
    DrawPadlockIcon(iconCx, iconCy, iconSize, bDoorToastLocked, accentCol, bgCol);

    if (hasFont)
    {
        static uint16_t u16Locked[16]   = { 'L', 'O', 'C', 'K', 'E', 'D', 0 };
        static uint16_t u16Unlocked[16] = { 'U', 'N', 'L', 'O', 'C', 'K', 'E', 'D', 0 };
        static bool bGxtConverted = false;
        if (!bGxtConverted && fnAsciiToGxtChar)
        {
            fnAsciiToGxtChar("LOCKED", u16Locked);
            fnAsciiToGxtChar("UNLOCKED", u16Unlocked);
            bGxtConverted = true;
        }
        uint16_t* label = bDoorToastLocked ? u16Locked : u16Unlocked;

        if (fnFontSetScale)        fnFontSetScale(0.68f * scale, 1.35f * scale);
        if (fnFontSetFontStyle)    fnFontSetFontStyle(2);
        if (fnFontSetOrientation)  fnFontSetOrientation(1);
        if (fnFontSetJustify)      fnFontSetJustify(0);
        if (fnFontSetProportional) fnFontSetProportional(1);
        if (fnFontSetBackground)   fnFontSetBackground(0, 0);
        if (fnFontSetEdge)         fnFontSetEdge(1);
        if (fnFontSetDropShadow)   fnFontSetDropShadow(0);
        CRGBA dropCol = { 0, 0, 0, accentA };
        CRGBA textCol = { 255, 255, 255, accentA };
        if (fnFontSetDropColor)    fnFontSetDropColor(&dropCol);
        if (fnFontSetColor)        fnFontSetColor(&textCol);
        if (fnFontSetCentreSize)   fnFontSetCentreSize((float)screenW);

        float textX = pillX + (56.0f * scale);
        float textY = pillY + (13.0f * scale);
        fnFontPrintString(textX, textY, label);
        fnFontRenderBuffer();
    }
}

uint32_t GetCurrentPlayerWeaponId()
{
#if defined(__aarch64__) || defined(__LP64__)
    if (!sautils || playerActor == 0) return 0;
    static int wepId = 0;
    wepId = 0;
    sautils->ScriptCommand(&CMD_GET_CURRENT_WEAPON, playerActor, &wepId);
    return (wepId >= 0) ? (uint32_t)wepId : 0;
#else
    if (!fnFindPlayerPed) return 0;
    void* pPed = fnFindPlayerPed(-1);
    if (!pPed || (uintptr_t)pPed < 0x10000) return 0;
    uintptr_t base = (uintptr_t)pPed;
    uint8_t activeSlot = *(uint8_t*)(base + 1820); // +0x71C verified in GTASA_FullDump.txt
    if (activeSlot > 12) return 0;
    // +0x5A4 (1444) = m_aWeapons[0].m_eWeaponType, stride 28 bytes (verified in GTASA_FullDump.txt)
    return *(uint32_t*)(base + 1444 + (activeSlot * 28));
#endif
}

bool IsWeaponAllowedForCarry(uint32_t wepId)
{
    if (bCarryWithGuns) return true;
    // Unarmed (0), Melee (1..15), or Parachute (46)
    return (wepId <= 15 || wepId == 46);
}

// =========================================================
// 9. Custom Radio Stations (.opus/.ogg/.mp3/.m4a) — Separate Music Mod Tab
//    Verified against GTASA_FullDump.txt (Android 14 / SDK 34)
// =========================================================
typedef void   (*RadioStart1_t)(void* self, int8_t stationId, int8_t bassSetting, float bassGain, bool bUnknown);
typedef void   (*RadioStart2_t)(void* self, void* vehAudioSettings);
typedef void   (*RadioStop_t)(void* self, void* vehAudioSettings, uint8_t bForce);
typedef void   (*RadioRetune_t)(void* self, int8_t stationId);
typedef void   (*RadioService_t)(void* self, int trackType);
typedef void   (*RadioVoidFn_t)(void* self);
typedef bool   (*RadioBoolFn_t)(void* self);
typedef int8_t (*RadioGetIdFn_t)(void* self);

typedef void   (*PreloadMissionAudio_t)(void* self, uint8_t slot, int soundId);
typedef void   (*PlayMissionAudio_t)(void* self, uint8_t slot);
typedef void   (*ClearMissionAudio_t)(void* self, uint8_t slot);
typedef bool   (*IsMissionAudioFinished_t)(void* self, uint8_t slot);

typedef void   (*CutsceneVoidFn_t)(void* self);
typedef bool   (*CutsceneBoolFn_t)(void* self);

typedef void   (*SetStreamFader_t)(void* self, float factor);

RadioStart1_t            Orig_RadioStart1            = nullptr;
RadioStart2_t            Orig_RadioStart2            = nullptr;
RadioStop_t              Orig_RadioStop              = nullptr;
RadioRetune_t            Orig_RadioRetune            = nullptr;
RadioService_t           Orig_RadioService           = nullptr;
RadioVoidFn_t            Orig_UpdateRadioVolumes     = nullptr;

RadioBoolFn_t            fnEngineIsRadioOn           = nullptr;
RadioBoolFn_t            fnEngineIsVehRadioActive    = nullptr;
RadioGetIdFn_t           fnEngineGetStationID        = nullptr;
CutsceneBoolFn_t         fnEngineIsCutsceneActive    = nullptr;
IsMissionAudioFinished_t fnEngineIsMissionVOFinished = nullptr;
SetStreamFader_t         fnSetStreamFader            = nullptr;
SetStreamFader_t         fnSetMusicFader             = nullptr;
SetStreamFader_t         fnHwSetStreamFader          = nullptr;
SetStreamFader_t         fnHwSetMusicFader           = nullptr;

RadioBoolFn_t            fnIsRadioOn                 = nullptr;
RadioBoolFn_t            fnIsVehicleRadioActive      = nullptr;
RadioGetIdFn_t           fnGetCurrentRadioStationID  = nullptr;

PreloadMissionAudio_t    Orig_PreloadMissionAudio    = nullptr;
PlayMissionAudio_t       Orig_PlayMissionAudio       = nullptr;
ClearMissionAudio_t      Orig_ClearMissionAudio      = nullptr;

CutsceneVoidFn_t         Orig_CutsceneStart          = nullptr;
CutsceneVoidFn_t         Orig_CutsceneStop           = nullptr;

void* pAudioEngine          = nullptr;
void* pAEAudioHardware      = nullptr;
void* pRadioTrackManager    = nullptr;
uint32_t* pGameTimeMs       = nullptr;
bool* pUserPause            = nullptr;
bool* pCodePause            = nullptr;
RadioVoidFn_t Orig_HwPauseAllSounds  = nullptr;
RadioVoidFn_t Orig_HwResumeAllSounds = nullptr;
std::atomic<uint64_t> gLastActiveGameplayMs{0};
std::atomic<bool>     gAudioHardwarePaused{false};

bool  bCustomRadioEnabled    = true;
bool  bCustomRadioShuffle    = true;
bool  bCustomRadioPauseOnVO  = false;
int   nCustomRadioVolIdx     = 5; // Default 100%
const char* kRadioVolItems[] = { "0%", "25%", "50%", "75%", "85%", "100%" };
const int   kRadioVolSteps[] = { 0, 25, 50, 75, 85, 100 };

static char gScanStatusBuf0[48] = "Tap to Scan";
static char gScanStatusBuf1[48] = "Tap to Scan";
const char* kRescanItems[]      = { gScanStatusBuf0, gScanStatusBuf1 };

constexpr int kMaxRadioStations = 13; // Station IDs 1..12
std::atomic<int>   gRadioStationId{0};
std::atomic<bool>  gRadioIsPlaying{false};
std::atomic<bool>  gCustomStreamActive{false};
std::atomic<bool>  gCutsceneAudioActive{false};
std::atomic<bool>  gMissionVOActive{false};
std::atomic<int>   gTotalTracksLoaded{0};

std::mutex gRadioMutex;
std::vector<std::string> gStationFiles[kMaxRadioStations];
int gStationIndex[kMaxRadioStations] = { 0 };

class TotalOpusRadioPlayer {
public:
    void Start()
    {
        if (mRunning.exchange(true)) return;
        pthread_create(&mThread, nullptr, &TotalOpusRadioPlayer::ThreadEntry, this);
    }

    void RequestStation(int st)
    {
        int prev = mRequestedStation.exchange(st);
        if (prev != st) mSkipTrack.store(true);
    }

    void SkipNext()
    {
        mSkipTrack.store(true);
    }

    void StopAndFlushNow()
    {
        std::lock_guard<std::mutex> lk(mPlayerMutex);
        if (mPlayItf)
        {
            (*mPlayItf)->SetPlayState(mPlayItf, SL_PLAYSTATE_STOPPED);
        }
        if (mBufferQueueItf)
        {
            (*mBufferQueueItf)->Clear(mBufferQueueItf);
        }
        mQueued.store(0);
    }

private:
    std::atomic<bool> mRunning{false};
    std::atomic<bool> mSkipTrack{false};
    std::atomic<int>  mRequestedStation{0};
    pthread_t         mThread{};
    std::mutex        mPlayerMutex;

    SLObjectItf mEngineObj      = nullptr;
    SLEngineItf mEngineItf      = nullptr;
    SLObjectItf mOutputMixObj   = nullptr;
    SLObjectItf mPlayerObj      = nullptr;
    SLPlayItf   mPlayItf        = nullptr;
    SLAndroidSimpleBufferQueueItf mBufferQueueItf = nullptr;

    uint32_t mCurRate = 0;
    uint32_t mCurChan = 0;

    static constexpr int kNumBufs = 3;
    static constexpr int kBufSize = 16384;
    uint8_t mBufs[kNumBufs][kBufSize];
    int mBufIdx = 0;
    std::atomic<int> mQueued{0};

    static void BqCallback(SLAndroidSimpleBufferQueueItf, void* ctx)
    {
        auto* self = static_cast<TotalOpusRadioPlayer*>(ctx);
        if (self) self->mQueued.fetch_sub(1);
    }

    void DestroyPlayer()
    {
        std::lock_guard<std::mutex> lk(mPlayerMutex);
        if (mPlayerObj)
        {
            if (mPlayItf) (*mPlayItf)->SetPlayState(mPlayItf, SL_PLAYSTATE_STOPPED);
            if (mBufferQueueItf) (*mBufferQueueItf)->Clear(mBufferQueueItf);
            (*mPlayerObj)->Destroy(mPlayerObj);
            mPlayerObj = nullptr; mPlayItf = nullptr; mBufferQueueItf = nullptr;
        }
        mQueued.store(0);
        mCurRate = 0;
        mCurChan = 0;
    }

    bool EnsureEngine()
    {
        if (mEngineItf) return true;
        if (slCreateEngine(&mEngineObj, 0, nullptr, 0, nullptr, nullptr) != SL_RESULT_SUCCESS) return false;
        if ((*mEngineObj)->Realize(mEngineObj, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS) return false;
        if ((*mEngineObj)->GetInterface(mEngineObj, SL_IID_ENGINE, &mEngineItf) != SL_RESULT_SUCCESS) return false;
        if ((*mEngineItf)->CreateOutputMix(mEngineItf, &mOutputMixObj, 0, nullptr, nullptr) != SL_RESULT_SUCCESS) return false;
        if ((*mOutputMixObj)->Realize(mOutputMixObj, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS) return false;
        return true;
    }

    bool EnsurePlayer(uint32_t rate, uint32_t chan)
    {
        if (chan < 1) chan = 1;
        if (chan > 2) chan = 2;
        if (rate == 0) rate = 48000;
        if (mPlayerObj && mCurRate == rate && mCurChan == chan) return true;

        DestroyPlayer();
        if (!EnsureEngine()) return false;

        SLDataLocator_AndroidSimpleBufferQueue locBufQ = {
            SL_DATALOCATOR_ANDROIDSIMPLEBUFFERQUEUE,
            (SLuint32)kNumBufs
        };
        SLDataFormat_PCM formatPcm = {
            SL_DATAFORMAT_PCM,
            (SLuint32)chan,
            (SLuint32)(rate * 1000),
            SL_PCMSAMPLEFORMAT_FIXED_16,
            SL_PCMSAMPLEFORMAT_FIXED_16,
            (chan == 2) ? (SL_SPEAKER_FRONT_LEFT | SL_SPEAKER_FRONT_RIGHT) : SL_SPEAKER_FRONT_CENTER,
            SL_BYTEORDER_LITTLEENDIAN
        };
        SLDataSource audioSrc = { &locBufQ, &formatPcm };
        SLDataLocator_OutputMix locOutMix = { SL_DATALOCATOR_OUTPUTMIX, mOutputMixObj };
        SLDataSink audioSnk = { &locOutMix, nullptr };

        // CRITICAL FIX for Android 14 (SDK 34): must request SL_IID_ANDROIDSIMPLEBUFFERQUEUE!
        const SLInterfaceID ids[1] = { SL_IID_ANDROIDSIMPLEBUFFERQUEUE };
        const SLboolean req[1]     = { SL_BOOLEAN_TRUE };

        if ((*mEngineItf)->CreateAudioPlayer(mEngineItf, &mPlayerObj, &audioSrc, &audioSnk, 1, ids, req) != SL_RESULT_SUCCESS) return false;
        if ((*mPlayerObj)->Realize(mPlayerObj, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS) return false;
        if ((*mPlayerObj)->GetInterface(mPlayerObj, SL_IID_PLAY, &mPlayItf) != SL_RESULT_SUCCESS) return false;
        if ((*mPlayerObj)->GetInterface(mPlayerObj, SL_IID_ANDROIDSIMPLEBUFFERQUEUE, &mBufferQueueItf) != SL_RESULT_SUCCESS) return false;

        (*mBufferQueueItf)->RegisterCallback(mBufferQueueItf, &TotalOpusRadioPlayer::BqCallback, this);
        (*mPlayItf)->SetPlayState(mPlayItf, SL_PLAYSTATE_PLAYING);
        mCurRate = rate; mCurChan = chan;
        return true;
    }

    void UpdatePlayState(bool audible)
    {
        std::lock_guard<std::mutex> lk(mPlayerMutex);
        if (!mPlayItf) return;
        SLuint32 state = SL_PLAYSTATE_STOPPED;
        (*mPlayItf)->GetPlayState(mPlayItf, &state);
        if (!audible)
        {
            if (state != SL_PLAYSTATE_STOPPED)
            {
                (*mPlayItf)->SetPlayState(mPlayItf, SL_PLAYSTATE_STOPPED);
            }
            if (mBufferQueueItf && mQueued.load() > 0)
            {
                (*mBufferQueueItf)->Clear(mBufferQueueItf);
                mQueued.store(0);
            }
            return;
        }
        if (state != SL_PLAYSTATE_PLAYING) (*mPlayItf)->SetPlayState(mPlayItf, SL_PLAYSTATE_PLAYING);
    }

    bool ShouldBeAudible(int st)
    {
        if (!bCustomRadioEnabled) return false;
        if (st <= 0 || st >= kMaxRadioStations) return false;
        if (!gRadioIsPlaying.load()) return false;
        if (gCutsceneAudioActive.load()) return false;
        if (bCustomRadioPauseOnVO && gMissionVOActive.load()) return false;
        if (gAudioHardwarePaused.load()) return false;
        if (pUserPause && *pUserPause) return false;
        if (pCodePause && *pCodePause) return false;

        // Stop immediately when game is paused (Pause Menu) or left/backgrounded
        // (OnPlayerUpdate stops running or CTimer::m_snTimeInMillisecondsE stops ticking)
        uint64_t lastTick = gLastActiveGameplayMs.load();
        uint64_t nowMs    = GetNowMs();
        if (lastTick == 0 || (nowMs > lastTick && (nowMs - lastTick) > 150ULL)) return false;

        return true;
    }

    void PlayFile(const std::string& path, int st)
    {
        if (!gMediaNdk.Init()) return;
        int fd = open(path.c_str(), O_RDONLY);
        if (fd < 0) return;
        struct stat sb{};
        if (fstat(fd, &sb) != 0 || sb.st_size <= 0) { close(fd); return; }

        AMediaExtractor* ex = gMediaNdk.Extractor_new();
        if (!ex) { close(fd); return; }
        if (gMediaNdk.Extractor_setDataSourceFd(ex, fd, (off64_t)0, (off64_t)sb.st_size) != AMEDIA_OK)
        {
            gMediaNdk.Extractor_delete(ex);
            close(fd);
            return;
        }
        close(fd);

        AMediaCodec* codec = nullptr;
        AMediaFormat* fmt = nullptr;
        size_t nTracks = gMediaNdk.Extractor_getTrackCount(ex);
        for (size_t i = 0; i < nTracks; ++i)
        {
            AMediaFormat* f = gMediaNdk.Extractor_getTrackFormat(ex, i);
            const char* mime = nullptr;
            if (f && gMediaNdk.Format_getString(f, "mime", &mime) && mime && strncmp(mime, "audio/", 6) == 0)
            {
                gMediaNdk.Extractor_selectTrack(ex, i);
                codec = gMediaNdk.Codec_createDecoderByType(mime);
                fmt = f;
                break;
            }
            if (f) gMediaNdk.Format_delete(f);
        }
        if (!codec || !fmt)
        {
            if (fmt) gMediaNdk.Format_delete(fmt);
            if (codec) gMediaNdk.Codec_delete(codec);
            gMediaNdk.Extractor_delete(ex);
            return;
        }

        int32_t rate = 48000, chan = 2;
        gMediaNdk.Format_getInt32(fmt, "sample-rate", &rate);
        gMediaNdk.Format_getInt32(fmt, "channel-count", &chan);
        if (gMediaNdk.Codec_configure(codec, fmt, nullptr, nullptr, 0) != AMEDIA_OK ||
            gMediaNdk.Codec_start(codec) != AMEDIA_OK)
        {
            gMediaNdk.Format_delete(fmt);
            gMediaNdk.Codec_delete(codec);
            gMediaNdk.Extractor_delete(ex);
            return;
        }
        gMediaNdk.Format_delete(fmt);

        bool inEOS = false, outEOS = false;
        mSkipTrack.store(false);

        while (mRunning.load() && !mSkipTrack.load() && !outEOS)
        {
            if (mRequestedStation.load() != st) break;
            if (!ShouldBeAudible(st))
            {
                gCustomStreamActive.store(false);
                UpdatePlayState(false);
                usleep(25000);
                continue;
            }
            if (!EnsurePlayer((uint32_t)rate, (uint32_t)chan))
            {
                gCustomStreamActive.store(false);
                usleep(50000);
                continue;
            }
            UpdatePlayState(true);

            if (!inEOS)
            {
                ssize_t idx = gMediaNdk.Codec_dequeueInputBuffer(codec, 5000);
                if (idx >= 0)
                {
                    size_t bsz = 0;
                    uint8_t* ibuf = gMediaNdk.Codec_getInputBuffer(codec, (size_t)idx, &bsz);
                    ssize_t rsz = ibuf ? gMediaNdk.Extractor_readSampleData(ex, ibuf, bsz) : -1;
                    if (rsz < 0)
                    {
                        gMediaNdk.Codec_queueInputBuffer(codec, (size_t)idx, 0, 0, 0, AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM);
                        inEOS = true;
                    }
                    else
                    {
                        int64_t pts = gMediaNdk.Extractor_getSampleTime(ex);
                        if (pts < 0) pts = 0;
                        gMediaNdk.Codec_queueInputBuffer(codec, (size_t)idx, 0, (size_t)rsz, (uint64_t)pts, 0);
                        gMediaNdk.Extractor_advance(ex);
                    }
                }
            }

            AMediaCodecBufferInfo info{};
            ssize_t oidx = gMediaNdk.Codec_dequeueOutputBuffer(codec, &info, 5000);
            if (oidx >= 0)
            {
                if (info.flags & AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM) outEOS = true;
                if (info.size > 0 && mBufferQueueItf)
                {
                    size_t obsz = 0;
                    uint8_t* obuf = gMediaNdk.Codec_getOutputBuffer(codec, (size_t)oidx, &obsz);
                    if (obuf)
                    {
                        size_t off = (size_t)info.offset, rem = (size_t)info.size;
                        float volGain = (float)kRadioVolSteps[nCustomRadioVolIdx] / 100.0f;
                        while (rem > 0 && mRunning.load() && !mSkipTrack.load())
                        {
                            while (mRunning.load() && !mSkipTrack.load() && mRequestedStation.load() == st)
                            {
                                if (!ShouldBeAudible(st))
                                {
                                    gCustomStreamActive.store(false);
                                    UpdatePlayState(false);
                                    usleep(15000);
                                    continue;
                                }
                                UpdatePlayState(true);
                                if (mQueued.load() < kNumBufs) break;
                                usleep(4000);
                            }
                            if (!mRunning.load() || mSkipTrack.load()) break;
                            size_t chunk = (rem > (size_t)kBufSize) ? (size_t)kBufSize : rem;
                            chunk &= ~1u; // Keep 16-bit PCM sample alignment
                            if (chunk == 0) break;

                            memcpy(mBufs[mBufIdx], obuf + off, chunk);
                            if (volGain < 0.99f)
                            {
                                int16_t* samples = reinterpret_cast<int16_t*>(mBufs[mBufIdx]);
                                size_t numSamples = chunk / 2;
                                for (size_t si = 0; si < numSamples; ++si)
                                {
                                    samples[si] = (int16_t)((float)samples[si] * volGain);
                                }
                            }

                            bool enqueued = false;
                            {
                                std::lock_guard<std::mutex> lk(mPlayerMutex);
                                if (ShouldBeAudible(st) && mBufferQueueItf && mPlayItf)
                                {
                                    SLuint32 stPlay = SL_PLAYSTATE_STOPPED;
                                    (*mPlayItf)->GetPlayState(mPlayItf, &stPlay);
                                    if (stPlay != SL_PLAYSTATE_PLAYING)
                                        (*mPlayItf)->SetPlayState(mPlayItf, SL_PLAYSTATE_PLAYING);
                                    mQueued.fetch_add(1);
                                    if ((*mBufferQueueItf)->Enqueue(mBufferQueueItf, mBufs[mBufIdx], (SLuint32)chunk) == SL_RESULT_SUCCESS)
                                    {
                                        enqueued = true;
                                    }
                                    else
                                    {
                                        mQueued.fetch_sub(1);
                                    }
                                }
                            }
                            if (!enqueued)
                            {
                                gCustomStreamActive.store(false);
                                break;
                            }
                            gCustomStreamActive.store(true);
                            mBufIdx = (mBufIdx + 1) % kNumBufs;
                            off += chunk; rem -= chunk;
                        }
                    }
                }
                gMediaNdk.Codec_releaseOutputBuffer(codec, (size_t)oidx, false);
            }
            else if (oidx == AMEDIACODEC_INFO_OUTPUT_FORMAT_CHANGED)
            {
                AMediaFormat* nf = gMediaNdk.Codec_getOutputFormat(codec);
                if (nf)
                {
                    gMediaNdk.Format_getInt32(nf, "sample-rate", &rate);
                    gMediaNdk.Format_getInt32(nf, "channel-count", &chan);
                    gMediaNdk.Format_delete(nf);
                }
            }
        }

        gCustomStreamActive.store(false);
        gMediaNdk.Codec_stop(codec);
        gMediaNdk.Codec_delete(codec);
        gMediaNdk.Extractor_delete(ex);
    }

    static void* ThreadEntry(void* arg)
    {
        auto* self = static_cast<TotalOpusRadioPlayer*>(arg);
        std::mt19937 rng((uint32_t)time(nullptr));

        while (self->mRunning.load())
        {
            int st = self->mRequestedStation.load();
            if (!self->ShouldBeAudible(st))
            {
                gCustomStreamActive.store(false);
                self->UpdatePlayState(false);
                usleep(30000);
                continue;
            }

            std::string trackPath;
            {
                std::lock_guard<std::mutex> lock(gRadioMutex);
                auto& list = gStationFiles[st];
                if (!list.empty())
                {
                    int cnt = (int)list.size();
                    if (bCustomRadioShuffle && cnt > 1)
                    {
                        std::uniform_int_distribution<int> dist(0, cnt - 1);
                        int p = dist(rng);
                        if (p == gStationIndex[st]) p = (p + 1) % cnt;
                        gStationIndex[st] = p;
                    }
                    else
                    {
                        gStationIndex[st] = gStationIndex[st] % cnt;
                    }
                    trackPath = list[gStationIndex[st]];
                    gStationIndex[st] = (gStationIndex[st] + 1) % cnt;
                }
            }

            if (trackPath.empty())
            {
                gCustomStreamActive.store(false);
                usleep(50000);
                continue;
            }
            self->PlayFile(trackPath, st);
        }
        return nullptr;
    }
};

TotalOpusRadioPlayer gTotalRadioPlayer;

bool IsSupportedAudioFile(const char* name)
{
    if (!name || name[0] == '.') return false;
    if (strcasecmp(name, "static.wav") == 0 || strcasecmp(name, "static2.wav") == 0) return false;
    const char* dot = strrchr(name, '.');
    if (!dot) return false;
    return (strcasecmp(dot, ".opus") == 0 || strcasecmp(dot, ".ogg") == 0 ||
            strcasecmp(dot, ".mp3") == 0  || strcasecmp(dot, ".m4a") == 0 ||
            strcasecmp(dot, ".wav") == 0  || strcasecmp(dot, ".aac") == 0 ||
            strcasecmp(dot, ".flac") == 0);
}

void CollectTracksFromDir(const char* dirPath, std::vector<std::string>& outList)
{
    DIR* d = opendir(dirPath);
    if (!d) return;
    struct dirent* ent = nullptr;
    while ((ent = readdir(d)) != nullptr)
    {
        if (IsSupportedAudioFile(ent->d_name))
        {
            char fp[768];
            snprintf(fp, sizeof(fp), "%s/%s", dirPath, ent->d_name);
            outList.emplace_back(fp);
        }
    }
    closedir(d);
}

int MatchStationFolderName(const char* folderName)
{
    if (!folderName) return 0;

    // Match slot01_Playback_FM .. slot12_Mixtape (exact layout verified in GTASA_FullDump.txt!)
    if (strncasecmp(folderName, "slot", 4) == 0 && folderName[4] >= '0' && folderName[4] <= '9')
    {
        int num = atoi(folderName + 4);
        if (num >= 1 && num < kMaxRadioStations) return num;
    }

    const char* kNamed[kMaxRadioStations] = {
        "", "Playback FM", "K-Rose", "K-DST", "Bounce FM", "SF-UR", "Radio Los Santos",
        "Radio X", "CSR 103.9", "K-Jah West", "Master Sounds 98.3", "WCTR", "User Tracks"
    };
    for (int s = 1; s < kMaxRadioStations; ++s)
    {
        char buf1[32], buf2[32], buf3[32];
        snprintf(buf1, sizeof(buf1), "Station_%d", s);
        snprintf(buf2, sizeof(buf2), "Station %d", s);
        snprintf(buf3, sizeof(buf3), "%d", s);
        if (strcasecmp(folderName, buf1) == 0 ||
            strcasecmp(folderName, buf2) == 0 ||
            strcasecmp(folderName, buf3) == 0 ||
            strcasecmp(folderName, kNamed[s]) == 0)
        {
            return s;
        }
    }
    return 0;
}

void ScanAllStationFolders()
{
    // Verified exact music root in GTASA_FullDump.txt
    const char* kRoots[] = {
        "/storage/emulated/0/Android_unprotected/data/com.rockstargames.gtasa/files/Music",
        "/storage/emulated/0/Android_unprotected/data/com.rockstargames.gtasa/files/music",
        "/storage/emulated/0/Android/data/com.rockstargames.gtasa/files/Music"
    };

    std::lock_guard<std::mutex> lock(gRadioMutex);
    for (int s = 1; s < kMaxRadioStations; ++s)
    {
        gStationFiles[s].clear();
    }

    std::vector<std::string> baseRootTracks;
    for (const char* root : kRoots)
    {
        DIR* rootDir = opendir(root);
        if (!rootDir) continue;

        struct dirent* ent = nullptr;
        while ((ent = readdir(rootDir)) != nullptr)
        {
            if (ent->d_name[0] == '.') continue;
            char fullPath[768];
            snprintf(fullPath, sizeof(fullPath), "%s/%s", root, ent->d_name);

            struct stat st{};
            if (stat(fullPath, &st) != 0) continue;

            if (S_ISDIR(st.st_mode))
            {
                int slot = MatchStationFolderName(ent->d_name);
                if (slot >= 1 && slot < kMaxRadioStations)
                {
                    CollectTracksFromDir(fullPath, gStationFiles[slot]);
                }
            }
            else if (IsSupportedAudioFile(ent->d_name))
            {
                baseRootTracks.emplace_back(fullPath);
            }
        }
        closedir(rootDir);
        if (!baseRootTracks.empty()) break; // Avoid double-counting case-insensitive Music vs music
    }

    // Auto-Split Main Mode: distribute tracks placed directly in files/Music/ across any empty stations 1..12
    if (!baseRootTracks.empty())
    {
        std::vector<int> emptyStations;
        for (int s = 1; s < kMaxRadioStations; ++s)
        {
            if (gStationFiles[s].empty()) emptyStations.push_back(s);
        }
        if (!emptyStations.empty())
        {
            if (baseRootTracks.size() >= emptyStations.size())
            {
                for (size_t i = 0; i < baseRootTracks.size(); ++i)
                {
                    int targetSt = emptyStations[i % emptyStations.size()];
                    gStationFiles[targetSt].push_back(baseRootTracks[i]);
                }
            }
            else
            {
                for (int targetSt : emptyStations)
                {
                    gStationFiles[targetSt] = baseRootTracks;
                }
            }
        }
    }

    int totalAssigned = 0;
    for (int s = 1; s < kMaxRadioStations; ++s)
    {
        totalAssigned += (int)gStationFiles[s].size();
    }
    int countToShow = (!baseRootTracks.empty() && totalAssigned == (int)baseRootTracks.size() * 12)
        ? (int)baseRootTracks.size()
        : totalAssigned;

    gTotalTracksLoaded.store(countToShow);
    snprintf(gScanStatusBuf0, sizeof(gScanStatusBuf0), "Found: %d tracks", countToShow);
    snprintf(gScanStatusBuf1, sizeof(gScanStatusBuf1), "Scanned: %d tracks", countToShow);
}

bool DoesStationHaveTracks(int st)
{
    if (!bCustomRadioEnabled || st <= 0 || st >= kMaxRadioStations) return false;
    std::lock_guard<std::mutex> lock(gRadioMutex);
    return !gStationFiles[st].empty();
}

static std::mutex gMuteMutex;

void SetVanillaRadioMuted(bool mute)
{
    std::lock_guard<std::mutex> lk(gMuteMutex);
    float factor = mute ? 0.0f : 1.0f;
    if (pAudioEngine && fnSetStreamFader) fnSetStreamFader(pAudioEngine, factor);
    if (pAudioEngine && fnSetMusicFader)  fnSetMusicFader(pAudioEngine, factor);
    if (pAEAudioHardware && fnHwSetStreamFader) fnHwSetStreamFader(pAEAudioHardware, factor);
    if (pAEAudioHardware && fnHwSetMusicFader)  fnHwSetMusicFader(pAEAudioHardware, factor);
}

void SyncCustomRadioState()
{
    int8_t st = 0;
    bool on = false;

    if (pAudioEngine)
    {
        if (fnEngineGetStationID)     st = fnEngineGetStationID(pAudioEngine);
        if (fnEngineIsRadioOn && fnEngineIsRadioOn(pAudioEngine)) on = true;
        if (fnEngineIsVehRadioActive && fnEngineIsVehRadioActive(pAudioEngine)) on = true;
        if (fnEngineIsCutsceneActive) gCutsceneAudioActive.store(fnEngineIsCutsceneActive(pAudioEngine));
        if (fnEngineIsMissionVOFinished)
        {
            bool busy0 = !fnEngineIsMissionVOFinished(pAudioEngine, 0);
            bool busy1 = !fnEngineIsMissionVOFinished(pAudioEngine, 1);
            gMissionVOActive.store(busy0 || busy1);
        }
    }

    if (pRadioTrackManager)
    {
        if (st <= 0 && fnGetCurrentRadioStationID) st = fnGetCurrentRadioStationID(pRadioTrackManager);
        if (!on && fnIsRadioOn && fnIsRadioOn(pRadioTrackManager)) on = true;
        if (!on && fnIsVehicleRadioActive && fnIsVehicleRadioActive(pRadioTrackManager)) on = true;
    }

    if (on && st >= 1 && st < kMaxRadioStations && DoesStationHaveTracks(st))
    {
        gRadioStationId.store(st);
        gRadioIsPlaying.store(true);
        gTotalRadioPlayer.RequestStation(st);

        // Mute vanilla radio while custom OpenSL ES audio is streaming (never during cutscenes or mission VO)
        if (gCustomStreamActive.load() && !gCutsceneAudioActive.load() && !gMissionVOActive.load())
        {
            SetVanillaRadioMuted(true);
        }
        else
        {
            SetVanillaRadioMuted(false);
        }
    }
    else
    {
        gRadioIsPlaying.store(false);
        gTotalRadioPlayer.RequestStation(0);
        SetVanillaRadioMuted(false);
    }
}

void Hook_UpdateRadioVolumes(void* self)
{
    pRadioTrackManager = self;
    if (Orig_UpdateRadioVolumes) Orig_UpdateRadioVolumes(self);
    if (gCustomStreamActive.load() && !gCutsceneAudioActive.load() && !gMissionVOActive.load())
    {
        SetVanillaRadioMuted(true);
    }
}

void Hook_RadioStart1(void* self, int8_t st, int8_t bass, float gain, bool unk)
{
    pRadioTrackManager = self;
    if (Orig_RadioStart1) Orig_RadioStart1(self, st, bass, gain, unk);
    if (st >= 1 && st < kMaxRadioStations) gRadioStationId.store(st);
    SyncCustomRadioState();
}

void Hook_RadioStart2(void* self, void* vehAudio)
{
    pRadioTrackManager = self;
    if (Orig_RadioStart2) Orig_RadioStart2(self, vehAudio);
    SyncCustomRadioState();
}

void Hook_RadioStop(void* self, void* vehAudio, uint8_t force)
{
    pRadioTrackManager = self;
    if (Orig_RadioStop) Orig_RadioStop(self, vehAudio, force);
    gRadioIsPlaying.store(false);
    gCustomStreamActive.store(false);
    gTotalRadioPlayer.RequestStation(0);
    gTotalRadioPlayer.StopAndFlushNow();
    SetVanillaRadioMuted(false);
}

void Hook_HwPauseAllSounds(void* self)
{
    gAudioHardwarePaused.store(true);
    gCustomStreamActive.store(false);
    gTotalRadioPlayer.StopAndFlushNow();
    SetVanillaRadioMuted(false);
    if (Orig_HwPauseAllSounds) Orig_HwPauseAllSounds(self);
}

void Hook_HwResumeAllSounds(void* self)
{
    if (Orig_HwResumeAllSounds) Orig_HwResumeAllSounds(self);
    gAudioHardwarePaused.store(false);
}

void Hook_RadioRetune(void* self, int8_t st)
{
    pRadioTrackManager = self;
    if (Orig_RadioRetune) Orig_RadioRetune(self, st);
    if (st >= 1 && st < kMaxRadioStations)
    {
        gRadioStationId.store(st);
        gTotalRadioPlayer.SkipNext();
    }
    SyncCustomRadioState();
}

void Hook_RadioService(void* self, int trackType)
{
    pRadioTrackManager = self;
    if (Orig_RadioService) Orig_RadioService(self, trackType);
    SyncCustomRadioState();
}

void Hook_PreloadMissionAudio(void* self, uint8_t slot, int soundId)
{
    gMissionVOActive.store(true);
    SetVanillaRadioMuted(false);
    if (Orig_PreloadMissionAudio) Orig_PreloadMissionAudio(self, slot, soundId);
}

void Hook_PlayMissionAudio(void* self, uint8_t slot)
{
    gMissionVOActive.store(true);
    SetVanillaRadioMuted(false);
    if (Orig_PlayMissionAudio) Orig_PlayMissionAudio(self, slot);
}

void Hook_ClearMissionAudio(void* self, uint8_t slot)
{
    if (Orig_ClearMissionAudio) Orig_ClearMissionAudio(self, slot);
    gMissionVOActive.store(false);
}

void Hook_CutsceneStart(void* self)
{
    gCutsceneAudioActive.store(true);
    SetVanillaRadioMuted(false);
    if (Orig_CutsceneStart) Orig_CutsceneStart(self);
}

void Hook_CutsceneStop(void* self)
{
    if (Orig_CutsceneStop) Orig_CutsceneStop(self);
    gCutsceneAudioActive.store(false);
}

// Separate SAUtils Settings Tab Callbacks for Music Mod
void OnMusicModEnabledChanged(int oldVal, int newVal, void* data)
{
    bCustomRadioEnabled = (newVal != 0);
    if (!bCustomRadioEnabled)
    {
        gRadioIsPlaying.store(false);
        gCustomStreamActive.store(false);
        gTotalRadioPlayer.RequestStation(0);
        gTotalRadioPlayer.StopAndFlushNow();
        SetVanillaRadioMuted(false);
    }
    else
    {
        ScanAllStationFolders();
        SyncCustomRadioState();
    }
    cfg->Bind("CustomRadioEnabled", bCustomRadioEnabled)->SetBool(bCustomRadioEnabled);
    cfg->Save();
}

void OnMusicShuffleChanged(int oldVal, int newVal, void* data)
{
    bCustomRadioShuffle = (newVal != 0);
    cfg->Bind("CustomRadioShuffle", bCustomRadioShuffle)->SetBool(bCustomRadioShuffle);
    cfg->Save();
}

void OnMusicPauseVOChanged(int oldVal, int newVal, void* data)
{
    bCustomRadioPauseOnVO = (newVal != 0);
    cfg->Bind("CustomRadioPauseOnVO", bCustomRadioPauseOnVO)->SetBool(bCustomRadioPauseOnVO);
    cfg->Save();
}

void OnMusicVolChanged(int oldVal, int newVal, void* data)
{
    if (newVal >= 0 && newVal < 6)
    {
        nCustomRadioVolIdx = newVal;
        cfg->Bind("CustomRadioVolIdx", nCustomRadioVolIdx)->SetInt(nCustomRadioVolIdx);
        cfg->Save();
    }
}

void OnMusicRescanClicked(int oldVal, int newVal, void* data)
{
    ScanAllStationFolders();
    SyncCustomRadioState();
}

void DrawVehicleBodyReticle2D();

void Hook_Render2dStuff()
{
    if ((pUserPause && *pUserPause) || (pCodePause && *pCodePause))
    {
        gCustomStreamActive.store(false);
        gTotalRadioPlayer.StopAndFlushNow();
        SetVanillaRadioMuted(false);
    }
    if (Orig_Render2dStuff) Orig_Render2dStuff();
    DrawVehicleBodyReticle2D();
    OnRenderHud(nullptr);
}

void LockOccupants(int carHandle, bool lock)
{
    if (!sautils || !fnGetVehicle || !fnGetPedRef) return;
    if (!sautils->ScriptCommand(&CMD_IS_CAR_DEFINED, carHandle) ||
        sautils->ScriptCommand(&CMD_IS_CAR_WRECKED, carHandle))
        return;

    void* vehPtr = fnGetVehicle(carHandle);
    if (!vehPtr || (uintptr_t)vehPtr < 0x10000) return;

    int lockFlag = lock ? 1 : 0;
    int pedPoolSize = sautils->GetPoolSize(POOLTYPE_PEDS);
    for (int i = 0; i < pedPoolSize; ++i)
    {
        void* pedPtr = sautils->GetPoolMember(POOLTYPE_PEDS, i);
        if (!pedPtr || (uintptr_t)pedPtr < 0x10000) continue;

        bool isOcc = false;
        if (fnVehIsDriver && fnVehIsDriver(vehPtr, pedPtr)) isOcc = true;
        else if (fnVehIsPassenger && fnVehIsPassenger(vehPtr, pedPtr)) isOcc = true;

        if (isOcc)
        {
            int pedHandle = fnGetPedRef(pedPtr);
            if (pedHandle != 0 && pedHandle != playerActor && sautils->ScriptCommand(&CMD_IS_ACTOR_DEFINED, pedHandle))
            {
                if (lock) sautils->ScriptCommand(&CMD_CLEAR_ACTOR_TASK, pedHandle);
                sautils->ScriptCommand(&CMD_SET_ACTOR_LOCKED_CAR, pedHandle, lockFlag);
                if (!lock) sautils->ScriptCommand(&CMD_REMOVE_ACTOR_REF, pedHandle);
            }
        }
    }
}

bool IsValidPedPoolPtr(void* ptr)
{
    if (!ptr || (uintptr_t)ptr < 0x10000 || !sautils) return false;
    int sz = sautils->GetPoolSize(POOLTYPE_PEDS);
    for (int i = 0; i < sz; ++i)
    {
        if (sautils->GetPoolMember(POOLTYPE_PEDS, i) == ptr) return true;
    }
    return false;
}

bool IsValidVehiclePoolPtr(void* ptr)
{
    if (!ptr || (uintptr_t)ptr < 0x10000 || !sautils) return false;
    int sz = sautils->GetPoolSize(POOLTYPE_VEHICLES);
    for (int i = 0; i < sz; ++i)
    {
        if (sautils->GetPoolMember(POOLTYPE_VEHICLES, i) == ptr) return true;
    }
    return false;
}

bool IsPlayerHoldingFirearmOrAiming(int pActor)
{
    if (fnIsTargetingActive && fnIsTargetingActive()) return true;
    if (!sautils) return false;
    bool isMelee = (sautils->ScriptCommand(&CMD_IS_CURRENT_WEAPON, pActor, 0) != 0) ||
                   (sautils->ScriptCommand(&CMD_IS_CURRENT_WEAPON, pActor, 1) != 0);
    return !isMelee;
}

bool IsCarriedEntityPtr(void* entity)
{
    if (!entity || (uintptr_t)entity < 0x10000) return false;

    if (carriedCar != 0)
    {
        if (carriedCarPtr != nullptr && entity == carriedCarPtr) return true;
        if (fnGetVehicleRef && IsValidVehiclePoolPtr(entity))
        {
            if (fnGetVehicleRef(entity) == carriedCar) return true;
        }
        // Also exclude any driver or passenger sitting inside the carried vehicle!
        if (carriedCarPtr != nullptr && IsValidVehiclePoolPtr(carriedCarPtr) && IsValidPedPoolPtr(entity))
        {
            if (fnVehIsDriver && fnVehIsDriver(carriedCarPtr, entity)) return true;
            if (fnVehIsPassenger && fnVehIsPassenger(carriedCarPtr, entity)) return true;
        }
    }

    if (carriedPed != 0)
    {
        if (carriedPedPtr != nullptr && entity == carriedPedPtr) return true;
        if (fnGetPedRef && IsValidPedPoolPtr(entity))
        {
            if (fnGetPedRef(entity) == carriedPed) return true;
        }
    }

    return false;
}

bool IsPosNearCarriedEntity(const CVector& pos)
{
    if (carriedCar != 0 && carriedCarPtr != nullptr && IsValidVehiclePoolPtr(carriedCarPtr))
    {
        uintptr_t mat = *(uintptr_t*)((uintptr_t)carriedCarPtr + kOffPlaceableMat);
        float vx = (mat > 0x10000) ? *(float*)(mat + 0x30) : *(float*)((uintptr_t)carriedCarPtr + kOffPlacementPos + 0x00);
        float vy = (mat > 0x10000) ? *(float*)(mat + 0x34) : *(float*)((uintptr_t)carriedCarPtr + kOffPlacementPos + 0x04);
        float vz = (mat > 0x10000) ? *(float*)(mat + 0x38) : *(float*)((uintptr_t)carriedCarPtr + kOffPlacementPos + 0x08);
        float dx = pos.x - vx, dy = pos.y - vy, dz = pos.z - vz;
        if ((dx * dx + dy * dy + dz * dz) <= (3.2f * 3.2f)) return true;
    }
    if (carriedPed != 0 && carriedPedPtr != nullptr && IsValidPedPoolPtr(carriedPedPtr))
    {
        uintptr_t mat = *(uintptr_t*)((uintptr_t)carriedPedPtr + kOffPlaceableMat);
        float px = (mat > 0x10000) ? *(float*)(mat + 0x30) : *(float*)((uintptr_t)carriedPedPtr + kOffPlacementPos + 0x00);
        float py = (mat > 0x10000) ? *(float*)(mat + 0x34) : *(float*)((uintptr_t)carriedPedPtr + kOffPlacementPos + 0x04);
        float pz = (mat > 0x10000) ? *(float*)(mat + 0x38) : *(float*)((uintptr_t)carriedPedPtr + kOffPlacementPos + 0x08);
        float dx = pos.x - px, dy = pos.y - py, dz = pos.z - pz;
        if ((dx * dx + dy * dy + dz * dz) <= (1.8f * 1.8f)) return true;
    }
    return false;
}

void EraseStuckWeaponReticleNow()
{
    if (fnClearCrossHairImm) fnClearCrossHairImm(0);
    if (fnClearAllCrosshairs) fnClearAllCrosshairs();
}

void ClearAllCarriedTargetLocks()
{
    gLockedTargetEntity = nullptr;
    gAimedVehiclePtr    = nullptr;
    gAimedVehicleHandle = 0;

    if (fnFindPlayerPed && Orig_SetWeaponLockOnTarget)
    {
        void* pPed = fnFindPlayerPed(-1);
        if (pPed && (uintptr_t)pPed > 0x10000)
        {
            Orig_SetWeaponLockOnTarget(pPed, nullptr);
        }
    }
    EraseStuckWeaponReticleNow();
}

void GetVehicleWorldCenter(void* vehPtr, float& outX, float& outY, float& outZ)
{
    uintptr_t mat = *(uintptr_t*)((uintptr_t)vehPtr + kOffPlaceableMat);
    if (mat > 0x10000)
    {
        outX = *(float*)(mat + 0x30);
        outY = *(float*)(mat + 0x34);
        outZ = *(float*)(mat + 0x38);
    }
    else
    {
        outX = *(float*)((uintptr_t)vehPtr + kOffPlacementPos + 0x00);
        outY = *(float*)((uintptr_t)vehPtr + kOffPlacementPos + 0x04);
        outZ = *(float*)((uintptr_t)vehPtr + kOffPlacementPos + 0x08);
    }
}

float ComputeVehicleReticleSize(void* vehPtr)
{
    // Enlarge lock-on reticle to wrap the car body (~2.8x to 3.6x standard ped reticle)
    if (!vehPtr || (uintptr_t)vehPtr < 0x10000) return 3.0f;
#if defined(__aarch64__) || defined(__LP64__)
    return 3.0f;
#else
    // Check CPhysical::m_fDistanceFromCentreOfMassToBaseOfModel (+0x8C) or CColModel bound radius if available
    float baseOffset = *(float*)((uintptr_t)vehPtr + 0x8C);
    if (baseOffset > 0.6f && baseOffset < 3.5f)
    {
        float scaled = baseOffset * 2.8f;
        if (scaled < 2.6f) scaled = 2.6f;
        if (scaled > 4.2f) scaled = 4.2f;
        return scaled;
    }
    return 3.0f;
#endif
}

// Finds the exact ped or vehicle CJ is locked onto (reticle) or aiming at with the crosshair,
// automatically ignoring whichever ped or car CJ is currently carrying overhead.
bool FindAimedTarget(int pActor, int& outPedHandle, int& outCarHandle)
{
    outPedHandle = 0;
    outCarHandle = 0;
    if (!sautils) return false;

    // Priority 1: Exact Lock-On target entity (reticle), excluding currently carried entity
    if (gLockedTargetEntity != nullptr && !IsCarriedEntityPtr(gLockedTargetEntity))
    {
        if (fnGetPedRef && IsValidPedPoolPtr(gLockedTargetEntity))
        {
            int pedH = fnGetPedRef(gLockedTargetEntity);
            if (pedH != 0 && pedH != pActor && pedH != carriedPed &&
                sautils->ScriptCommand(&CMD_IS_ACTOR_DEFINED, pedH) &&
                !sautils->ScriptCommand(&CMD_IS_ACTOR_DRIVING, pedH))
            {
                outPedHandle = pedH;
                return true;
            }
        }
        if (fnGetVehicleRef && IsValidVehiclePoolPtr(gLockedTargetEntity))
        {
            int carH = fnGetVehicleRef(gLockedTargetEntity);
            if (carH != 0 && carH != carriedCar && sautils->ScriptCommand(&CMD_IS_CAR_DEFINED, carH))
            {
                outCarHandle = carH;
                return true;
            }
        }
    }

    // Priority 2: Crosshair / free-aim raycast when aiming a gun (up to 50m away)
    bool isAiming = (fnIsTargetingActive && fnIsTargetingActive());
    if (!isAiming) return false;

    static float camX = 0.0f, camY = 0.0f, camZ = 0.0f;
    static float tgtX = 0.0f, tgtY = 0.0f, tgtZ = 0.0f;
    sautils->ScriptCommand(&CMD_GET_CAMERA_POS, &camX, &camY, &camZ);
    sautils->ScriptCommand(&CMD_GET_CAMERA_TARGET, &tgtX, &tgtY, &tgtZ);

    float dx = tgtX - camX;
    float dy = tgtY - camY;
    float dz = tgtZ - camZ;
    float len = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (len < 0.001f) return false;
    dx /= len; dy /= len; dz /= len;

    float bestScore = 999999.0f;

    // Check pedestrians along aim ray (excluding carriedPed)
    if (fnGetPedRef)
    {
        int pedPoolSize = sautils->GetPoolSize(POOLTYPE_PEDS);
        for (int i = 0; i < pedPoolSize; ++i)
        {
            void* pedPtr = sautils->GetPoolMember(POOLTYPE_PEDS, i);
            if (!pedPtr || (uintptr_t)pedPtr < 0x10000 || IsCarriedEntityPtr(pedPtr)) continue;
            int pedH = fnGetPedRef(pedPtr);
            if (pedH == 0 || pedH == pActor || pedH == carriedPed) continue;
            if (!sautils->ScriptCommand(&CMD_IS_ACTOR_DEFINED, pedH)) continue;
            if (sautils->ScriptCommand(&CMD_IS_ACTOR_DRIVING, pedH)) continue;

            static float ex = 0.0f, ey = 0.0f, ez = 0.0f;
            sautils->ScriptCommand(&CMD_STORE_ACTOR_POS, pedH, &ex, &ey, &ez);

            float vx = ex - camX;
            float vy = ey - camY;
            float vz = (ez + 0.4f) - camZ;
            float proj = vx * dx + vy * dy + vz * dz;
            if (proj < 1.5f || proj > 50.0f) continue;

            float cx = camX + dx * proj - ex;
            float cy = camY + dy * proj - ey;
            float cz = camZ + dz * proj - (ez + 0.4f);
            float perpDist = std::sqrt(cx * cx + cy * cy + cz * cz);

            if (perpDist <= 1.8f)
            {
                float score = perpDist * 10.0f + proj * 0.1f;
                if (score < bestScore)
                {
                    bestScore = score;
                    outPedHandle = pedH;
                    outCarHandle = 0;
                }
            }
        }
    }

    // Check vehicles along aim ray (excluding carriedCar)
    if (fnGetVehicleRef)
    {
        int vehPoolSize = sautils->GetPoolSize(POOLTYPE_VEHICLES);
        for (int i = 0; i < vehPoolSize; ++i)
        {
            void* vehPtr = sautils->GetPoolMember(POOLTYPE_VEHICLES, i);
            if (!vehPtr || (uintptr_t)vehPtr < 0x10000 || vehPtr == carriedCarPtr) continue;
            int carH = fnGetVehicleRef(vehPtr);
            if (carH == 0 || carH == carriedCar || !sautils->ScriptCommand(&CMD_IS_CAR_DEFINED, carH)) continue;

            float ex = 0.0f, ey = 0.0f, ez = 0.0f;
            GetVehicleWorldCenter(vehPtr, ex, ey, ez);

            float vx = ex - camX;
            float vy = ey - camY;
            float vz = ez - camZ;
            float proj = vx * dx + vy * dy + vz * dz;
            if (proj < 2.0f || proj > 50.0f) continue;

            float cx = camX + dx * proj - ex;
            float cy = camY + dy * proj - ey;
            float cz = camZ + dz * proj - ez;
            float perpDist = std::sqrt(cx * cx + cy * cy + cz * cz);

            if (perpDist <= 3.0f)
            {
                float score = perpDist * 9.0f + proj * 0.1f;
                if (score < bestScore)
                {
                    bestScore = score;
                    outCarHandle = carH;
                    outPedHandle = 0;
                }
            }
        }
    }

    return (outPedHandle != 0 || outCarHandle != 0);
}

// Tracks aimed vehicle safely without injecting a null CEntity* into CCam::Process_AimWeapon
void UpdateVehicleTargetReticle(int pActor)
{
    gAimedVehiclePtr    = nullptr;
    gAimedVehicleHandle = 0;

    if (!bCarryEnabled || !sautils || !fnIsTargetingActive || !fnIsTargetingActive()) return;

    int aimedPed = 0;
    int aimedCar = 0;
    if (!FindAimedTarget(pActor, aimedPed, aimedCar)) return;

    if (aimedCar != 0 && aimedPed == 0 && fnGetVehicle)
    {
        void* vehPtr = fnGetVehicle(aimedCar);
        if (IsValidVehiclePoolPtr(vehPtr) && aimedCar != carriedCar && vehPtr != carriedCarPtr)
        {
            gAimedVehiclePtr    = vehPtr;
            gAimedVehicleHandle = aimedCar;
        }
    }
}

void DrawVehicleBodyReticle2D()
{
    if (!bCarryEnabled || !fnDraw2DPolygon || !fnCalcScreenCoors) return;
    if (!fnIsTargetingActive || !fnIsTargetingActive()) return;
    if (!gAimedVehiclePtr || !IsValidVehiclePoolPtr(gAimedVehiclePtr) || gAimedVehiclePtr == carriedCarPtr || (carriedCar != 0 && gAimedVehicleHandle == carriedCar)) return;

    CVector worldPos{};
    GetVehicleWorldCenter(gAimedVehiclePtr, worldPos.x, worldPos.y, worldPos.z);
    worldPos.z += 0.35f;

    CVector screenPos{};
    float scaleX = 0.0f, scaleY = 0.0f;
    if (!fnCalcScreenCoors(worldPos, &screenPos, &scaleX, &scaleY)) return;
    if (screenPos.z <= 0.1f) return;

    // Scale reticle box dynamically to wrap the full car body on screen
    float halfW = scaleX * 1.45f;
    float halfH = scaleY * 1.15f;
    if (halfW < 34.0f) halfW = 34.0f;
    if (halfW > 220.0f) halfW = 220.0f;
    if (halfH < 24.0f) halfH = 24.0f;
    if (halfH > 160.0f) halfH = 160.0f;

    float cx = screenPos.x;
    float cy = screenPos.y;
    float armLen = (halfW < halfH ? halfW : halfH) * 0.36f;
    float thick  = 3.0f;
    CRGBA col    = { 65, 240, 130, 235 };

    // Top-Left corner bracket
    DrawRect2D(cx - halfW, cy - halfH, armLen, thick, col);
    DrawRect2D(cx - halfW, cy - halfH, thick, armLen, col);
    // Top-Right corner bracket
    DrawRect2D(cx + halfW - armLen, cy - halfH, armLen, thick, col);
    DrawRect2D(cx + halfW - thick, cy - halfH, thick, armLen, col);
    // Bottom-Left corner bracket
    DrawRect2D(cx - halfW, cy + halfH - thick, armLen, thick, col);
    DrawRect2D(cx - halfW, cy + halfH - armLen, thick, armLen, col);
    // Bottom-Right corner bracket
    DrawRect2D(cx + halfW - armLen, cy + halfH - thick, armLen, thick, col);
    DrawRect2D(cx + halfW - thick, cy + halfH - armLen, thick, armLen, col);
}

void GetAimDirection(float& outX, float& outY, float& outZ)
{
    static float camX = 0.0f, camY = 0.0f, camZ = 0.0f;
    static float tgtX = 0.0f, tgtY = 0.0f, tgtZ = 0.0f;
    sautils->ScriptCommand(&CMD_GET_CAMERA_POS, &camX, &camY, &camZ);
    sautils->ScriptCommand(&CMD_GET_CAMERA_TARGET, &tgtX, &tgtY, &tgtZ);

    float dx = tgtX - camX;
    float dy = tgtY - camY;
    float dz = tgtZ - camZ;
    float dist = std::sqrt(dx * dx + dy * dy + dz * dz);

    if (dist > 0.001f)
    {
        outX = dx / dist;
        outY = dy / dist;
        outZ = dz / dist;
    }
    else
    {
        static float p0x = 0.0f, p0y = 0.0f, p0z = 0.0f, p1x = 0.0f, p1y = 0.0f, p1z = 0.0f;
        sautils->ScriptCommand(&CMD_STORE_OFFSET_ACTOR, playerActor, 0.0f, 0.0f, 0.0f, &p0x, &p0y, &p0z);
        sautils->ScriptCommand(&CMD_STORE_OFFSET_ACTOR, playerActor, 0.0f, 1.0f, 0.0f, &p1x, &p1y, &p1z);
        outX = p1x - p0x;
        outY = p1y - p0y;
        outZ = p1z - p0z;
    }
}

bool GetReticleLockTargetWorldPos(float& outX, float& outY, float& outZ)
{
    if (!sautils) return false;

    // 1. Check active lock-on reticle entity (ped or vehicle, excluding carried entity)
    if (gLockedTargetEntity != nullptr && !IsCarriedEntityPtr(gLockedTargetEntity))
    {
        if (fnGetPedRef && IsValidPedPoolPtr(gLockedTargetEntity))
        {
            int pedH = fnGetPedRef(gLockedTargetEntity);
            if (pedH != 0 && pedH != playerActor && pedH != carriedPed &&
                sautils->ScriptCommand(&CMD_IS_ACTOR_DEFINED, pedH))
            {
                static float tx = 0.0f, ty = 0.0f, tz = 0.0f;
                sautils->ScriptCommand(&CMD_STORE_ACTOR_POS, pedH, &tx, &ty, &tz);
                outX = tx; outY = ty; outZ = tz + 0.35f;
                return true;
            }
        }
        if (fnGetVehicleRef && IsValidVehiclePoolPtr(gLockedTargetEntity))
        {
            int carH = fnGetVehicleRef(gLockedTargetEntity);
            if (carH != 0 && carH != carriedCar && sautils->ScriptCommand(&CMD_IS_CAR_DEFINED, carH))
            {
                GetVehicleWorldCenter(gLockedTargetEntity, outX, outY, outZ);
                outZ += 0.35f;
                return true;
            }
        }
    }

    // 2. Check enlarged vehicle target reticle when aiming at a car
    if (gAimedVehiclePtr != nullptr && gAimedVehicleHandle != 0 &&
        gAimedVehicleHandle != carriedCar && IsValidVehiclePoolPtr(gAimedVehiclePtr) &&
        sautils->ScriptCommand(&CMD_IS_CAR_DEFINED, gAimedVehicleHandle))
    {
        GetVehicleWorldCenter(gAimedVehiclePtr, outX, outY, outZ);
        outZ += 0.35f;
        return true;
    }

    return false;
}

void ComputeProjectileThrowVector(float originX, float originY, float originZ, bool isCarProjectile, float& outDirX, float& outDirY, float& outDirZ)
{
    float targetX = 0.0f, targetY = 0.0f, targetZ = 0.0f;
    if (GetReticleLockTargetWorldPos(targetX, targetY, targetZ))
    {
        float dx = targetX - originX;
        float dy = targetY - originY;
        float dz = targetZ - originZ;
        float horizDist = std::sqrt(dx * dx + dy * dy);
        // Subtle ballistic arc lift so heavy cars/peds hit locked targets cleanly across distance
        dz += horizDist * (isCarProjectile ? 0.08f : 0.06f);
        float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (dist > 0.001f)
        {
            outDirX = dx / dist;
            outDirY = dy / dist;
            outDirZ = dz / dist;
            return;
        }
    }

    // Otherwise throw straight along the camera aim direction
    GetAimDirection(outDirX, outDirY, outDirZ);
}

void ReleaseCarriedEntity(bool throwEntity)
{
    float aimX = 0.0f, aimY = 0.0f, aimZ = 0.0f;
    float carForce = kCarForces[nCarThrowForceIdx];
    float pedForce = kPedForces[nPedThrowForceIdx];

    bool isDrivingNow = (sautils->ScriptCommand(&CMD_IS_ACTOR_DRIVING, playerActor) != 0);
    bool skipAnim = isDrivingNow || IsPlayerHoldingFirearmOrAiming(playerActor);
    if (throwEntity)
    {
        if (!skipAnim)
        {
            sautils->ScriptCommand(&CMD_PERFORM_ANIM, playerActor, "RENGCHE", "PED", 10.0f, 0, 0, 0, 0, -1);
        }
        GetAimDirection(aimX, aimY, aimZ);
    }
    else if (!skipAnim)
    {
        sautils->ScriptCommand(&CMD_PERFORM_ANIM, playerActor, "PUTDOWN", "PED", 10.0f, 0, 0, 0, 0, -1);
    }

    if (carriedPed != 0)
    {
        if (sautils->ScriptCommand(&CMD_IS_ACTOR_DEFINED, carriedPed))
        {
            static float dropX = 0.0f, dropY = 0.0f, dropZ = 0.0f;
            sautils->ScriptCommand(&CMD_STORE_OFFSET_ACTOR, playerActor, 0.0f, 1.2f, throwEntity ? 1.35f : 0.0f, &dropX, &dropY, &dropZ);
            sautils->ScriptCommand(&CMD_PUT_ACTOR_AT, carriedPed, dropX, dropY, dropZ);
            sautils->ScriptCommand(&CMD_ENABLE_ACTOR_COLLISION, carriedPed, 1);

            if (throwEntity)
            {
                ComputeProjectileThrowVector(dropX, dropY, dropZ, false, aimX, aimY, aimZ);
                sautils->ScriptCommand(&CMD_SET_ACTOR_VELOCITY, carriedPed,
                    aimX * pedForce,
                    aimY * pedForce,
                    aimZ * pedForce + 4.5f);
            }
            sautils->ScriptCommand(&CMD_REMOVE_ACTOR_REF, carriedPed);
        }
        carriedPed = 0;
        carriedPedPtr = nullptr;
    }

    if (carriedCar != 0)
    {
        float launchX = 0.0f, launchY = 0.0f, launchZ = 0.0f;
        if (carriedCarPtr != nullptr)
        {
            GetVehicleWorldCenter(carriedCarPtr, launchX, launchY, launchZ);
            SetVehicleAlpha(carriedCarPtr, 255);
        }

        if (anchorObj != 0)
        {
            sautils->ScriptCommand(&CMD_DESTROY_OBJECT, anchorObj);
            anchorObj = 0;
        }

        if (sautils->ScriptCommand(&CMD_IS_CAR_DEFINED, carriedCar))
        {
            LockOccupants(carriedCar, false);
            sautils->ScriptCommand(&CMD_SET_CAR_LOCKED, carriedCar, 0);

            if (throwEntity)
            {
                if (launchX == 0.0f && launchY == 0.0f)
                {
                    sautils->ScriptCommand(&CMD_STORE_OFFSET_ACTOR, playerActor, 0.0f, 0.0f, 1.8f, &launchX, &launchY, &launchZ);
                }
                ComputeProjectileThrowVector(launchX, launchY, launchZ, true, aimX, aimY, aimZ);
                sautils->ScriptCommand(&CMD_SET_CAR_VELOCITY, carriedCar,
                    aimX * carForce,
                    aimY * carForce,
                    aimZ * carForce,
                    0.0f, 0.0f, 0.2f);
            }
            else
            {
                static float p0x = 0.0f, p0y = 0.0f, p0z = 0.0f, p1x = 0.0f, p1y = 0.0f, p1z = 0.0f;
                sautils->ScriptCommand(&CMD_STORE_OFFSET_ACTOR, playerActor, 0.0f, 0.0f, 0.0f, &p0x, &p0y, &p0z);
                sautils->ScriptCommand(&CMD_STORE_OFFSET_ACTOR, playerActor, 0.0f, 1.0f, -0.6f, &p1x, &p1y, &p1z);
                sautils->ScriptCommand(&CMD_SET_CAR_VELOCITY, carriedCar,
                    (p1x - p0x) * 0.1f,
                    (p1y - p0y) * 0.1f,
                    (p1z - p0z) * 0.1f,
                    0.0f, 0.0f, 0.2f);
            }
            sautils->ScriptCommand(&CMD_SET_CAR_COLLISION, carriedCar, 1);
        }
        carriedCar = 0;
        carriedCarPtr = nullptr;
    }
}

void ClearLockOnIfPointingAtCarried()
{
    if (carriedCar == 0 && carriedPed == 0) return;

    // Refresh carried pointers in case pool pointers weren't set yet
    if (carriedCar != 0 && carriedCarPtr == nullptr && fnGetVehicle)
        carriedCarPtr = fnGetVehicle(carriedCar);
    if (carriedPed != 0 && carriedPedPtr == nullptr && fnGetPed)
        carriedPedPtr = fnGetPed(carriedPed);

    if (gAimedVehiclePtr != nullptr && (gAimedVehiclePtr == carriedCarPtr || gAimedVehicleHandle == carriedCar))
    {
        gAimedVehiclePtr    = nullptr;
        gAimedVehicleHandle = 0;
    }

    // If locked onto the carried entity (or an occupant inside the carried car), break lock & erase reticle!
    if (gLockedTargetEntity != nullptr && IsCarriedEntityPtr(gLockedTargetEntity))
    {
        ClearAllCarriedTargetLocks();
        return;
    }

    // If carrying something and NOT locked onto any valid other entity, ensure no frozen reticle lingers at pickup spot!
    if (gLockedTargetEntity == nullptr)
    {
        EraseStuckWeaponReticleNow();
    }
}

void ProcessSuperCarry(int playerActor)
{
    if (!bCarryEnabled) return;

    ClearLockOnIfPointingAtCarried();
    UpdateVehicleTargetReticle(playerActor);

    if (!bCarryAssetsLoaded)
    {
        sautils->LoadModelId(3065);
        bCarryAssetsLoaded = true;
    }

    bool upDown   = (sautils->ScriptCommand(&CMD_IS_HID_PRESSED, 12) != 0); // D-pad Up
    bool downDown = (sautils->ScriptCommand(&CMD_IS_HID_PRESSED, 13) != 0); // D-pad Down (HID 13)
    bool l1Down   = (sautils->ScriptCommand(&CMD_IS_HID_PRESSED, 33) != 0); // L1
    bool justPressedDown = (downDown && !bPrevDownCarry);
    bPrevDownCarry = downDown;

    if (!upDown)
    {
        bIgnoreUpUntilRelease = false;
        nCarryHoldFrames = 0;
    }

    // 1. Carrying something (persists across climbing, crouching, swimming, and driving)
    if (carriedCar != 0 || carriedPed != 0)
    {
        bool isDriving = (sautils->ScriptCommand(&CMD_IS_ACTOR_DRIVING, playerActor) != 0);

        if (carriedCar != 0)
        {
            if (!sautils->ScriptCommand(&CMD_IS_CAR_DEFINED, carriedCar))
            {
                if (anchorObj != 0)
                {
                    sautils->ScriptCommand(&CMD_DESTROY_OBJECT, anchorObj);
                    anchorObj = 0;
                }
                carriedCar = 0;
                carriedCarPtr = nullptr;
                nCarryHoldFrames = 0;
                bPrevUpDown = upDown;
                return;
            }
            if (anchorObj != 0)
            {
                float carHoldZ = isDriving ? 2.35f : 1.55f;
                sautils->ScriptCommand(&CMD_ATTACH_OBJ_TO_ACTOR, anchorObj, playerActor, 0.0f, 0.0f, carHoldZ, 0.0f, 0.0f, -90.0f);
            }
        }

        if (carriedPed != 0)
        {
            if (!sautils->ScriptCommand(&CMD_IS_ACTOR_DEFINED, carriedPed))
            {
                carriedPed = 0;
                carriedPedPtr = nullptr;
                nCarryHoldFrames = 0;
                bPrevUpDown = upDown;
                return;
            }
            static float holdX = 0.0f, holdY = 0.0f, holdZ = 0.0f;
            float pedHoldZ = isDriving ? 2.15f : 1.55f;
            sautils->ScriptCommand(&CMD_STORE_OFFSET_ACTOR, playerActor, 0.0f, 0.0f, pedHoldZ, &holdX, &holdY, &holdZ);
            sautils->ScriptCommand(&CMD_PUT_ACTOR_AT, carriedPed, holdX, holdY, holdZ);
            sautils->ScriptCommand(&CMD_SET_ACTOR_VELOCITY, carriedPed, 0.0f, 0.0f, 0.0f);
        }

        // D-pad Down (HID 13) = Throw (when L1 is not held so L1+Down landmine doesn't conflict)
        if (justPressedDown && !l1Down)
        {
            ReleaseCarriedEntity(true);
            bIgnoreUpUntilRelease = true;
            nCarryHoldFrames = 0;
            bPrevUpDown = upDown;
            return;
        }

        // Hold D-pad Up = Gentle drop
        if (upDown && !bIgnoreUpUntilRelease)
        {
            nCarryHoldFrames++;
            if (nCarryHoldFrames >= kDropHoldFrames)
            {
                ReleaseCarriedEntity(false);
                bIgnoreUpUntilRelease = true;
                nCarryHoldFrames = 0;
            }
        }

        bPrevUpDown = upDown;
        return;
    }

    // 2. Lift aimed/locked-on ped/car first, or nearest in 6m sphere
    uint32_t curWepId = GetCurrentPlayerWeaponId();
    bool weaponAllowed = IsWeaponAllowedForCarry(curWepId);
    bool justPressedUp = (upDown && !bPrevUpDown && !bIgnoreUpUntilRelease);
    if (justPressedUp &&
        weaponAllowed &&
        !sautils->ScriptCommand(&CMD_IS_CUTSCENE_LOADED) &&
        !sautils->ScriptCommand(&CMD_IS_ACTOR_DRIVING, playerActor))
    {
        bool skipLiftAnim = IsPlayerHoldingFirearmOrAiming(playerActor);

        int aimedPed = 0;
        int aimedCar = 0;
        FindAimedTarget(playerActor, aimedPed, aimedCar);

        static float px = 0.0f, py = 0.0f, pz = 0.0f;
        sautils->ScriptCommand(&CMD_STORE_ACTOR_POS, playerActor, &px, &py, &pz);

        // Priority A: Lift the exact person CJ is aiming / locked onto!
        if (aimedPed != 0 && aimedPed != playerActor && sautils->ScriptCommand(&CMD_IS_ACTOR_DEFINED, aimedPed))
        {
            carriedPed = aimedPed;
            carriedPedPtr = fnGetPed ? fnGetPed(carriedPed) : nullptr;
            ClearAllCarriedTargetLocks();
            if (!skipLiftAnim)
            {
                sautils->ScriptCommand(&CMD_PERFORM_ANIM, playerActor, "LIFTUP", "PED", 10.0f, 0, 0, 0, 0, -1);
            }
            sautils->ScriptCommand(&CMD_CLEAR_ACTOR_TASK, carriedPed);
            sautils->ScriptCommand(&CMD_ENABLE_ACTOR_COLLISION, carriedPed, 0);

            bIgnoreUpUntilRelease = true;
            nCarryHoldFrames = 0;
            bPrevUpDown = upDown;
            return;
        }

        // Priority B: Lift aimed vehicle or nearest vehicle in sphere
        static int foundCar = 0;
        foundCar = aimedCar;
        if (foundCar == 0)
        {
            sautils->ScriptCommand(&CMD_GET_CAR_IN_SPHERE, px, py, pz, 6.0f, -1, &foundCar);
        }
        if (foundCar != 0 && sautils->ScriptCommand(&CMD_IS_CAR_DEFINED, foundCar))
        {
            carriedCar = foundCar;
            carriedCarPtr = fnGetVehicle ? fnGetVehicle(carriedCar) : nullptr;
            ClearAllCarriedTargetLocks();

            if (!sautils->ScriptCommand(&CMD_IS_CAR_WRECKED, carriedCar))
            {
                sautils->ScriptCommand(&CMD_TURN_OFF_ENGINE, carriedCar);
                LockOccupants(carriedCar, true);
            }

            if (!skipLiftAnim)
            {
                sautils->ScriptCommand(&CMD_PERFORM_ANIM, playerActor, "LIFTUP", "PED", 10.0f, 0, 0, 0, 0, -1);
            }
            sautils->ScriptCommand(&CMD_SET_CAR_COLLISION, carriedCar, 0);
            sautils->ScriptCommand(&CMD_SET_CAR_LOCKED, carriedCar, 1);

            static float ox = 0.0f, oy = 0.0f, oz = 0.0f;
            sautils->ScriptCommand(&CMD_STORE_OFFSET_ACTOR, playerActor, 0.0f, 0.0f, 0.0f, &ox, &oy, &oz);
            sautils->ScriptCommand(&CMD_CREATE_OBJECT, 3065, ox, oy, oz, &anchorObj);
            sautils->ScriptCommand(&CMD_SET_OBJ_VISIBILITY, anchorObj, 0);
            sautils->ScriptCommand(&CMD_SET_OBJ_COLLISION, anchorObj, 0);
            sautils->ScriptCommand(&CMD_ATTACH_OBJ_TO_ACTOR, anchorObj, playerActor, 0.0f, 0.0f, 1.55f, 0.0f, 0.0f, -90.0f);
            sautils->ScriptCommand(&CMD_ATTACH_CAR_TO_OBJ, carriedCar, anchorObj, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);

            bIgnoreUpUntilRelease = true;
            nCarryHoldFrames = 0;
            bPrevUpDown = upDown;
            return;
        }

        // Priority C: Nearest pedestrian in 6m sphere
        static int foundPed = 0;
        foundPed = 0;
        sautils->ScriptCommand(&CMD_GET_ACTOR_IN_SPHERE, px, py, pz, 6.0f, &foundPed);
        if (foundPed != 0 && foundPed != playerActor && sautils->ScriptCommand(&CMD_IS_ACTOR_DEFINED, foundPed))
        {
            carriedPed = foundPed;
            carriedPedPtr = fnGetPed ? fnGetPed(carriedPed) : nullptr;
            ClearAllCarriedTargetLocks();
            if (!skipLiftAnim)
            {
                sautils->ScriptCommand(&CMD_PERFORM_ANIM, playerActor, "LIFTUP", "PED", 10.0f, 0, 0, 0, 0, -1);
            }
            sautils->ScriptCommand(&CMD_CLEAR_ACTOR_TASK, carriedPed);
            sautils->ScriptCommand(&CMD_ENABLE_ACTOR_COLLISION, carriedPed, 0);

            bIgnoreUpUntilRelease = true;
            nCarryHoldFrames = 0;
        }
    }

    bPrevUpDown = upDown;
}

// ----------------------------------------------------
// 2. Automatic No Reload & Unlimited Ammo
// ----------------------------------------------------
void StripBrassKnucklesIfNeeded(int pActor)
{
    if (!bNoKnucklesEnabled || !sautils) return;
    if (sautils->ScriptCommand(&CMD_IS_CURRENT_WEAPON, pActor, 1) != 0)
    {
        if (fnFindPlayerPed && fnClearWeapon)
        {
            void* pPed = fnFindPlayerPed(-1);
            if (pPed && (uintptr_t)pPed > 0x10000)
            {
                fnClearWeapon(pPed, 1);
            }
        }
        sautils->ScriptCommand(&CMD_REMOVE_WEAPON, pActor, 1);
    }
}

void ProcessNoReload()
{
    if (playerActor != 0)
    {
        StripBrassKnucklesIfNeeded(playerActor);
    }
    if (!bNoReloadEnabled || !fnFindPlayerPed) return;
    void* playerPed = fnFindPlayerPed(-1);
    if (!playerPed) return;

#if defined(__aarch64__) || defined(__LP64__)
    if (!sautils || playerActor == 0) return;
    static int curWep = 0;
    curWep = 0;
    sautils->ScriptCommand(&CMD_GET_CURRENT_WEAPON, playerActor, &curWep);
    if (curWep < 16 || curWep > 43) return;

    static int curAmmo = 0;
    curAmmo = 0;
    sautils->ScriptCommand(&CMD_GET_AMMO_IN_WEAPON, playerActor, curWep, &curAmmo);
    if (curAmmo <= 0) return;

    // Auto-discover the active CWeapon entry inside CPed at runtime (safe on any 64-bit build)
    static uintptr_t sCachedWepOff = 0;
    static int sCachedWepId = -1;
    uintptr_t base = (uintptr_t)playerPed;

    if (sCachedWepId != curWep || sCachedWepOff == 0 || *(uint32_t*)(base + sCachedWepOff) != (uint32_t)curWep)
    {
        sCachedWepOff = 0;
        sCachedWepId = curWep;
        for (uintptr_t off = 0x580; off <= 0xA40; off += 4)
        {
            uint32_t wType = *(uint32_t*)(base + off + 0);
            uint32_t wState = *(uint32_t*)(base + off + 4);
            uint32_t wClip = *(uint32_t*)(base + off + 8);
            uint32_t wTotal = *(uint32_t*)(base + off + 12);
            if (wType == (uint32_t)curWep && wState <= 4 && wTotal == (uint32_t)curAmmo && wClip <= wTotal)
            {
                sCachedWepOff = off;
                break;
            }
        }
    }

    if (sCachedWepOff != 0 && *(uint32_t*)(base + sCachedWepOff) == (uint32_t)curWep)
    {
        *(uint32_t*)(base + sCachedWepOff + 8)  = 9;
        *(uint32_t*)(base + sCachedWepOff + 12) = 99999;
    }
    else if (curAmmo < 5000)
    {
        sautils->ScriptCommand(&CMD_SET_CHAR_AMMO, playerActor, curWep, 9999);
    }
#else
    uintptr_t base = (uintptr_t)playerPed;
    uint8_t activeSlot = *(uint8_t*)(base + 1820);
    if (activeSlot > 12) return;

    uintptr_t weaponAmmoAddr = base + 1452 + (activeSlot * 28);
    uint32_t totalAmmo = *(uint32_t*)(weaponAmmoAddr + 4);
    if (totalAmmo > 0 || *(uint8_t*)weaponAmmoAddr > 0)
    {
        *(uint8_t*)weaponAmmoAddr = 9;
        *(uint32_t*)(weaponAmmoAddr + 4) = 99999;
    }
#endif
}

// ----------------------------------------------------
// 3. Speed Boost (L1 = HID 33 while driving)
// ----------------------------------------------------
void ProcessSpeedBoost(int playerActor, uint64_t nowMs)
{
    if (nSpeedBoostLevel <= 0 || nSpeedBoostLevel > 2) return;
    if (nowMs - lastBoostTimeMs < 100ULL) return;

    if (sautils->ScriptCommand(&CMD_IS_ACTOR_DRIVING, playerActor))
    {
        static int car = 0;
        car = 0;
        sautils->ScriptCommand(&CMD_GET_ACTOR_CAR, playerActor, &car);
        if (car != 0 &&
            sautils->ScriptCommand(&CMD_IS_ACTOR_IN_CAR, playerActor, car) &&
            sautils->ScriptCommand(&CMD_IS_HID_PRESSED, 33))
        {
            static float speed = 0.0f;
            speed = 0.0f;
            sautils->ScriptCommand(&CMD_GET_CAR_SPEED, car, &speed);
            if (speed < 1.5f) speed = 1.5f;
            speed *= kBoostMultipliers[nSpeedBoostLevel];
            sautils->ScriptCommand(&CMD_SET_CAR_SPEED, car, speed);
            lastBoostTimeMs = nowMs;
        }
    }
}

// ----------------------------------------------------
// 4. Super Punch (Synced to actual melee impact via FightHitCar + 0x051C)
// ----------------------------------------------------
void Hook_FightHitCar(void* self, void* ped, void* veh, CVector* hitPos, CVector* hitDir, int16_t compId, uint8_t isKick)
{
    if (Orig_FightHitCar) Orig_FightHitCar(self, ped, veh, hitPos, hitDir, compId, isKick);
    if (nSuperPunchLevel > 0 && veh != nullptr && fnFindPlayerPed && ped == fnFindPlayerPed(-1))
    {
        gSuperPunchHitVehPtr = veh;
    }
}

bool WasPedHitByMelee(int pedHandle, int playerActor)
{
    if (!sautils->ScriptCommand(&CMD_ACTOR_DAMAGED_BY_ACTOR, pedHandle, playerActor)) return false;
    for (int wep = 0; wep <= 15; ++wep)
    {
        if (sautils->ScriptCommand(&CMD_ACTOR_HIT_BY_WEAPON, pedHandle, wep)) return true;
    }
    return false;
}

bool WasCarHitByMelee(int carHandle, int playerActor)
{
    if (!sautils->ScriptCommand(&CMD_CAR_DAMAGED_BY_ACTOR, carHandle, playerActor)) return false;
    for (int wep = 0; wep <= 15; ++wep)
    {
        if (sautils->ScriptCommand(&CMD_CAR_HIT_BY_WEAPON, carHandle, wep)) return true;
    }
    return false;
}

void ProcessSuperPunch(int playerActor, uint64_t nowMs)
{
    if (nSuperPunchLevel <= 0)
    {
        gSuperPunchHitVehPtr = nullptr;
        return;
    }

    float scale = (float)nSuperPunchLevel / 5.0f;
    float pedForce = 35.0f * scale;
    float carForce = 2.5f * scale;

    static float p0x = 0.0f, p0y = 0.0f, p0z = 0.0f, p1x = 0.0f, p1y = 0.0f, p1z = 0.0f;
    sautils->ScriptCommand(&CMD_STORE_OFFSET_ACTOR, playerActor, 0.0f, 0.0f, 0.0f, &p0x, &p0y, &p0z);

    if (fnGetPedRef)
    {
        int pedPoolSize = sautils->GetPoolSize(POOLTYPE_PEDS);
        for (int i = 0; i < pedPoolSize; ++i)
        {
            void* pedPtr = sautils->GetPoolMember(POOLTYPE_PEDS, i);
            if (!pedPtr) continue;
            int pedHandle = fnGetPedRef(pedPtr);
            if (pedHandle == 0 || pedHandle == playerActor) continue;
            if (!sautils->ScriptCommand(&CMD_IS_ACTOR_DEFINED, pedHandle)) continue;
            if (sautils->ScriptCommand(&CMD_IS_ACTOR_DRIVING, pedHandle)) continue;
            if (sautils->ScriptCommand(&CMD_IS_ACTOR_DEAD, pedHandle)) continue;

            if (WasPedHitByMelee(pedHandle, playerActor))
            {
                sautils->ScriptCommand(&CMD_CLEAR_ACTOR_DAMAGE, pedHandle);
                sautils->ScriptCommand(&CMD_STORE_OFFSET_ACTOR, playerActor, 0.0f, 4.0f, 0.0f, &p1x, &p1y, &p1z);
                float vx = (p1x - p0x) * pedForce;
                float vy = (p1y - p0y) * pedForce;
                float vz = (p1z - p0z) + (2.0f * scale);

                static float tx = 0.0f, ty = 0.0f, tz = 0.0f;
                sautils->ScriptCommand(&CMD_STORE_ACTOR_POS, pedHandle, &tx, &ty, &tz);
                sautils->ScriptCommand(&CMD_PUT_ACTOR_NO_GANG, pedHandle, tx, ty, tz);
                sautils->ScriptCommand(&CMD_SET_ACTOR_VELOCITY, pedHandle, vx, vy, vz);
                sautils->ScriptCommand(&CMD_SET_ACTOR_HEALTH, pedHandle, -1);
                sautils->ScriptCommand(&CMD_DIE_HEADSHOTTED, pedHandle);
                sautils->ScriptCommand(&CMD_CLEAR_ACTOR_TASK, pedHandle);
            }
        }
    }

    void* landedHitVeh = gSuperPunchHitVehPtr;
    gSuperPunchHitVehPtr = nullptr;

    if (fnGetVehicleRef)
    {
        int vehPoolSize = sautils->GetPoolSize(POOLTYPE_VEHICLES);
        for (int i = 0; i < vehPoolSize; ++i)
        {
            void* vehPtr = sautils->GetPoolMember(POOLTYPE_VEHICLES, i);
            if (!vehPtr || (uintptr_t)vehPtr < 0x10000) continue;
            int carHandle = fnGetVehicleRef(vehPtr);
            if (carHandle == 0 || carHandle == carriedCar) continue;
            if (!sautils->ScriptCommand(&CMD_IS_CAR_DEFINED, carHandle)) continue;
            if (sautils->ScriptCommand(&CMD_IS_CAR_WRECKED, carHandle)) continue;

            bool landedDirectHit = (landedHitVeh != nullptr && vehPtr == landedHitVeh);
            bool damagedByMelee  = WasCarHitByMelee(carHandle, playerActor);

            if (landedDirectHit || damagedByMelee)
            {
                sautils->ScriptCommand(&CMD_CLEAR_CAR_DAMAGE, carHandle);
                if (carHandle == gLastSuperPunchVehHandle && (nowMs - gLastSuperPunchVehMs) < 250ULL)
                {
                    continue;
                }
                sautils->ScriptCommand(&CMD_STORE_OFFSET_ACTOR, playerActor, 0.0f, 1.5f, 0.0f, &p1x, &p1y, &p1z);
                float vx = (p1x - p0x) * carForce;
                float vy = (p1y - p0y) * carForce;
                sautils->ScriptCommand(&CMD_SET_CAR_VELOCITY, carHandle, vx, vy, 0.15f * scale, 0.0f, 0.0f, 0.5f);
                gLastSuperPunchVehHandle = carHandle;
                gLastSuperPunchVehMs = nowMs;
            }
        }
    }
}

// ----------------------------------------------------
// 5. Landmines (Plant: L1+Down or HID16+15 | Detonate: Proximity, Widget 25, or Left D-Pad)
// ----------------------------------------------------
void ProcessLandmines(int playerActor, uint64_t nowMs)
{
    if (!bLandmineEnabled) return;

    if (!bMineAssetsLoaded)
    {
        sautils->LoadModelId(2723);
        sautils->ScriptCommand(&CMD_LOAD_ANIMATION, "BOMBER");
        bMineAssetsLoaded = true;
    }

    bool leftDpadDown = (sautils->ScriptCommand(&CMD_IS_HID_PRESSED, 14) != 0);
    bool justPressedLeft = (leftDpadDown && !bPrevLeftDpad);
    bPrevLeftDpad = leftDpadDown;

    // Check if any planted mine is armed so we activate native Detonator Widget 25
    bool anyArmedMine = false;
    for (int i = 0; i < kMaxMines; ++i)
    {
        if (mines[i].spawned && mines[i].armed && mines[i].objHandle != 0)
        {
            anyArmedMine = true;
            break;
        }
    }

    // Query native CTouchInterface Widget 25 via SAUtils (avoids CLEO opcode 0x0A51 crash)
    bool detonateWidgetPressed = false;
    if (anyArmedMine && sautils)
    {
        detonateWidgetPressed = (sautils->GetWidgetState(25, WState_Touched) != 0);
    }

    for (int i = 0; i < kMaxMines; ++i)
    {
        LandmineSlot& m = mines[i];
        if (!m.spawned && m.spawnTimeMs > 0 && nowMs >= m.spawnTimeMs)
        {
            sautils->ScriptCommand(&CMD_CREATE_OBJECT, 2723, m.plantX, m.plantY, m.plantZ, &m.objHandle);
            sautils->ScriptCommand(&CMD_PERFORM_ANIM_BOMB, playerActor, "BOM_PLANT_LOOP", "BOMBER", 4.0f, 0, 0, 0, 0, -1);
            m.spawned = true;
            m.armed = false;
        }
        else if (m.spawned && !m.armed && nowMs >= m.spawnTimeMs + 3000ULL)
        {
            m.armed = true;
        }
        else if (m.spawned && m.armed && m.objHandle != 0)
        {
            if (!sautils->ScriptCommand(&CMD_DOES_OBJECT_EXIST, m.objHandle))
            {
                m = LandmineSlot{};
                continue;
            }
            float c1x = m.plantX + 0.5f, c1y = m.plantY - 0.5f, c1z = m.plantZ + 0.5f;
            float c2x = m.plantX - 0.5f, c2y = m.plantY + 0.5f, c2z = m.plantZ + 0.5f;

            bool proximityHit = (sautils->ScriptCommand(&CMD_ANYTHING_IN_CUBE, c1x, c1y, c1z, c2x, c2y, c2z, 0, 1, 1, 0, 0) != 0);
            bool playerTouch  = (sautils->ScriptCommand(&CMD_ACTOR_COLLIDING_OBJ, playerActor, m.objHandle) != 0);

            if (proximityHit || playerTouch || detonateWidgetPressed || justPressedLeft)
            {
                float ex = m.plantX, ey = m.plantY, ez = m.plantZ;
                sautils->ScriptCommand(&CMD_SOUNDLESS_EXPLOSION, ex, ey, ez, 2);
                sautils->ScriptCommand(&CMD_SOUNDLESS_EXPLOSION, ex, ey, ez, 2);
                sautils->ScriptCommand(&CMD_SOUNDLESS_EXPLOSION, ex, ey, ez, 2);
                sautils->ScriptCommand(&CMD_CREATE_EXPLOSION, ex, ey, ez, 11, 0.5f);
                sautils->ScriptCommand(&CMD_DESTROY_OBJECT, m.objHandle);
                m = LandmineSlot{};
            }
        }
    }

    if (nowMs - lastPlantTriggerMs < 1200ULL) return;

    // Plant combo: L1 (HID 33) + D-Pad Down (HID 13), OR original .csa combo (HID 16 + HID 15)
    bool plantCombo = (sautils->ScriptCommand(&CMD_IS_HID_PRESSED, 33) && sautils->ScriptCommand(&CMD_IS_HID_PRESSED, 13)) ||
                      (sautils->ScriptCommand(&CMD_IS_HID_PRESSED, 16) && sautils->ScriptCommand(&CMD_IS_HID_PRESSED, 15));

    if (plantCombo &&
        !sautils->ScriptCommand(&CMD_IS_CUTSCENE_LOADED) &&
        !sautils->ScriptCommand(&CMD_IS_ACTOR_DRIVING, playerActor) &&
        !sautils->ScriptCommand(&CMD_IS_ACTOR_IN_WATER, playerActor) &&
        sautils->ScriptCommand(&CMD_IS_ACTOR_STOPPED, playerActor) &&
        sautils->ScriptCommand(&CMD_IS_ANIM_LOADED, "BOMBER"))
    {
        for (int i = 0; i < kMaxMines; ++i)
        {
            if (mines[i].spawnTimeMs == 0)
            {
                static float px = 0.0f, py = 0.0f, pz = 0.0f;
                sautils->ScriptCommand(&CMD_STORE_OFFSET_ACTOR, playerActor, 0.0f, 0.7f, -1.7f, &px, &py, &pz);
                if (fnFindGroundZ)
                {
                    float gz = fnFindGroundZ(px, py);
                    if (gz > -90.0f) pz = gz - 0.05f;
                }
                sautils->ScriptCommand(&CMD_PERFORM_ANIM_BOMB, playerActor, "BOM_PLANT_IN", "BOMBER", 4.0f, 0, 0, 0, 0, -1);
                mines[i].plantX = px;
                mines[i].plantY = py;
                mines[i].plantZ = pz;
                mines[i].spawnTimeMs = nowMs + 500ULL;
                mines[i].spawned = false;
                mines[i].armed = false;
                lastPlantTriggerMs = nowMs;
                break;
            }
        }
    }
}

// ----------------------------------------------------
// 6. Vehicle Armor & Bike Stay-On (Speed HUD removed)
// ----------------------------------------------------
void ProcessSpeedMeter(int playerActor)
{
    if (!bSpeedMeter) return;
    if (!sautils->ScriptCommand(&CMD_IS_ACTOR_DRIVING, playerActor)) return;

    static int car = 0;
    car = 0;
    sautils->ScriptCommand(&CMD_GET_ACTOR_CAR, playerActor, &car);
    if (car == 0 || !sautils->ScriptCommand(&CMD_IS_CAR_DEFINED, car)) return;

    sautils->ScriptCommand(&CMD_STAY_ON_BIKE, playerActor, 5);
    sautils->ScriptCommand(&CMD_SET_CAR_HEALTH, car, 50000);
    sautils->ScriptCommand(&CMD_SET_CAR_IMMUNITIES, car, 1, 1, 1, 1, 1);
}

// ----------------------------------------------------
// 7. Heavy Car & Dozer Shield (Exact objects/offsets from libtotalmods.cpp.txt @ 0x248f0 / 0x249bc)
//    Toggle combo changed to R1 + L3 (HID 7 + HID 11) so R3 never triggers Police/Taxi jobs.
// ----------------------------------------------------
void CleanupDozerObjects()
{
    if (dozerObj1 != 0)
    {
        sautils->ScriptCommand(&CMD_DETACH_OBJECT, dozerObj1, 0.0f, 0.0f, 0.0f, 0);
        sautils->ScriptCommand(&CMD_DESTROY_OBJECT, dozerObj1);
        dozerObj1 = 0;
    }
    if (dozerObj2 != 0)
    {
        sautils->ScriptCommand(&CMD_DETACH_OBJECT, dozerObj2, 0.0f, 0.0f, 0.0f, 0);
        sautils->ScriptCommand(&CMD_DESTROY_OBJECT, dozerObj2);
        dozerObj2 = 0;
    }
    bDozerActive = false;
    dozerCar = 0;
}

void ProcessHeavyCarAndDozer(int playerActor)
{
    bool isDriving = (sautils->ScriptCommand(&CMD_IS_ACTOR_DRIVING, playerActor) != 0);
    static int car = 0;
    car = 0;
    if (isDriving) sautils->ScriptCommand(&CMD_GET_ACTOR_CAR, playerActor, &car);

    // R1 (HID 7) + L3 (HID 11) toggles Dozer Shield without ever touching R3 (Police/Taxi sub-missions)
    bool dozerCombo = isDriving &&
                      sautils->ScriptCommand(&CMD_IS_HID_PRESSED, 7) &&
                      sautils->ScriptCommand(&CMD_IS_HID_PRESSED, 11);

    if (dozerCombo && !bPrevDozerCombo && car != 0)
    {
        if (!bDozerAssetsLoaded)
        {
            sautils->LoadModelId(1965);
            sautils->LoadModelId(1892);
            bDozerAssetsLoaded = true;
        }

        if (!bDozerActive)
        {
            if (!sautils->ScriptCommand(&CMD_IS_DRIVING_BOAT, playerActor) &&
                !sautils->ScriptCommand(&CMD_IS_DRIVING_FLYING, playerActor))
            {
                bDozerActive = true;
                dozerCar = car;
                if (sautils->ScriptCommand(&CMD_IS_DRIVING_BIKE, playerActor))
                {
                    sautils->ScriptCommand(&CMD_CREATE_OBJECT, 1965, 0.0f, 0.0f, 0.0f, &dozerObj1);
                    sautils->ScriptCommand(&CMD_ATTACH_OBJ_TO_CAR, dozerObj1, car, 0.0f, 1.8f, 0.9f, 270.0f, 0.0f, 90.0f);
                }
                else
                {
                    sautils->ScriptCommand(&CMD_CREATE_OBJECT, 1965, 0.0f, 0.0f, 0.0f, &dozerObj1);
                    sautils->ScriptCommand(&CMD_CREATE_OBJECT, 1892, 0.0f, 0.0f, 0.0f, &dozerObj2);
                    sautils->ScriptCommand(&CMD_ATTACH_OBJ_TO_CAR, dozerObj1, car, 0.0f, 3.65f, 0.5f, 270.0f, 0.0f, 90.0f);
                    sautils->ScriptCommand(&CMD_ATTACH_OBJ_TO_CAR, dozerObj2, car, -0.5f, 3.6f, -0.1f, 90.0f, 0.0f, 0.0f);
                }
            }
        }
        else
        {
            CleanupDozerObjects();
        }
    }
    bPrevDozerCombo = dozerCombo;

    if (!isDriving || car == 0 || !sautils->ScriptCommand(&CMD_IS_CAR_DEFINED, car))
    {
        if (bDozerActive) CleanupDozerObjects();
        return;
    }

    if (bHeavyCarEnabled || bDozerActive)
    {
        sautils->ScriptCommand(&CMD_MAKE_CAR_VERY_HEAVY, car, 1);
    }
    else
    {
        sautils->ScriptCommand(&CMD_MAKE_CAR_VERY_HEAVY, car, 0);
    }
}

// ----------------------------------------------------
// Standalone Car Magnet (works for ANY car without Dozer Shield)
// ----------------------------------------------------
static bool IsPlayerEntityPtr(void* ptr)
{
    if (!ptr || (uintptr_t)ptr < 0x10000) return false;
    if (gMagnetHostVehPtr != nullptr && ptr == gMagnetHostVehPtr) return true;
    if (fnFindPlayerPed && ptr == fnFindPlayerPed(-1)) return true;
    if (fnFindPlayerVehicle && ptr == fnFindPlayerVehicle(-1, false)) return true;
    return false;
}

static bool IsHeldByPlayerEntityPtr(void* ptr)
{
    if (!ptr || (uintptr_t)ptr < 0x10000) return false;
    if (gMagnetAttached && gMagnetCarPtr != nullptr && ptr == gMagnetCarPtr) return true;
    if (carriedCar != 0 && carriedCarPtr != nullptr && ptr == carriedCarPtr) return true;
    if (carriedPed != 0 && carriedPedPtr != nullptr && ptr == carriedPedPtr) return true;
    return false;
}

static bool ShouldIgnoreSelfHeldCollision(void* a, void* b)
{
    if (!a || !b) return false;
    if (gMagnetAttached && gMagnetCarPtr != nullptr && (a == gMagnetCarPtr || b == gMagnetCarPtr)) return true;
    if (IsPlayerEntityPtr(a) && IsHeldByPlayerEntityPtr(b)) return true;
    if (IsPlayerEntityPtr(b) && IsHeldByPlayerEntityPtr(a)) return true;
    return false;
}

void Hook_DettachEntityFromEntity(void* self, float x, float y, float z, bool bCreateCol)
{
    if (gMagnetAttached && gMagnetCarPtr != nullptr && self == gMagnetCarPtr && !gAllowMagnetDetach)
    {
        return;
    }
    if (Orig_DettachEntityFromEntity)
        Orig_DettachEntityFromEntity(self, x, y, z, bCreateCol);
}

void Hook_ApplyCollisionPhys(void* self, void* other, void* colPoint, float& impulseA, float& impulseB)
{
    if (ShouldIgnoreSelfHeldCollision(self, other)) return;
    if (Orig_ApplyCollisionPhys)
        Orig_ApplyCollisionPhys(self, other, colPoint, impulseA, impulseB);
}

void Hook_ApplySoftCollision(void* self, void* other, void* colPoint, float& impulseA, float& impulseB)
{
    if (ShouldIgnoreSelfHeldCollision(self, other)) return;
    if (Orig_ApplySoftCollision)
        Orig_ApplySoftCollision(self, other, colPoint, impulseA, impulseB);
}

bool Hook_ApplyFrictionPhys(void* self, void* other, float friction, void* colPoint)
{
    if (ShouldIgnoreSelfHeldCollision(self, other)) return false;
    return Orig_ApplyFrictionPhys ? Orig_ApplyFrictionPhys(self, other, friction, colPoint) : false;
}

static bool IsCircleButtonPressed()
{
    static const int kCircleHids[] = { 1, 32, 40, 50, 53, 59, 65, 77 };
    for (int id : kCircleHids)
    {
        if (sautils->ScriptCommand(&CMD_IS_HID_PRESSED, id) != 0) return true;
    }
    return false;
}

static bool IsL3ButtonPressed()
{
    // HID 11 = MAPPING_HORN (L3 in vehicle), HID 4 = MAPPING_CROUCH (L3 fallback).
    // Ignore while R1 (HID 7) or R3 (HID 18) is held so Dozer Shield combo (R1 + L3) never triggers magnet fire.
    if (sautils->ScriptCommand(&CMD_IS_HID_PRESSED, 7) != 0) return false;
    if (sautils->ScriptCommand(&CMD_IS_HID_PRESSED, 18) != 0) return false;
    return (sautils->ScriptCommand(&CMD_IS_HID_PRESSED, 11) != 0) ||
           (sautils->ScriptCommand(&CMD_IS_HID_PRESSED, 4) != 0);
}

static ArmedMagnetBomb* FindArmedMagnetBomb(int carHandle)
{
    if (carHandle == 0) return nullptr;
    for (int i = 0; i < kMaxArmedMagnetBombs; ++i)
    {
        if (gArmedMagnetBombs[i].active && gArmedMagnetBombs[i].carHandle == carHandle)
            return &gArmedMagnetBombs[i];
    }
    return nullptr;
}

static void StartArmedMagnetBomb(int carHandle, uint64_t nowMs)
{
    if (!sautils || carHandle == 0) return;
    if (FindArmedMagnetBomb(carHandle) != nullptr) return;

    int slotIdx = -1;
    uint64_t earliest = UINT64_MAX;
    for (int i = 0; i < kMaxArmedMagnetBombs; ++i)
    {
        if (!gArmedMagnetBombs[i].active)
        {
            slotIdx = i;
            break;
        }
        if (gArmedMagnetBombs[i].explodeAtMs < earliest)
        {
            earliest = gArmedMagnetBombs[i].explodeAtMs;
            slotIdx = i;
        }
    }
    if (slotIdx < 0) return;

    ArmedMagnetBomb& slot = gArmedMagnetBombs[slotIdx];
    if (slot.active && slot.fxHandle != 0)
    {
        sautils->ScriptCommand(&CMD_KILL_FX_SYSTEM, slot.fxHandle);
        slot.fxHandle = 0;
    }

    static int fxH = 0;
    fxH = 0;
    // Attach vanilla GTA:SA burning engine fire particle ("fire_car") directly to the vehicle
    sautils->ScriptCommand(&CMD_CREATE_FX_ON_CAR, "fire_car", carHandle, 0.0f, 1.15f, 0.35f, 1, &fxH);
    if (fxH != 0)
    {
        sautils->ScriptCommand(&CMD_PLAY_FX_SYSTEM, fxH);
    }

    slot.active = true;
    slot.carHandle = carHandle;
    slot.fxHandle = fxH;
    slot.explodeAtMs = nowMs + 3000ULL;
}

static bool IsR1ButtonPressed()
{
    // HID 7 = MAPPING_HANDBRAKE (R1 in vehicles on PlayStation/Xbox Android HID controllers)
    return (sautils->ScriptCommand(&CMD_IS_HID_PRESSED, 7) != 0);
}

static int FindCapturableMagnetCar(int playerCar, int pActor)
{
    if (!fnGetVehicleRef) return 0;
    bool isBike = (sautils->ScriptCommand(&CMD_IS_DRIVING_BIKE, pActor) != 0);
    static float fx = 0.0f, fy = 0.0f, fz = 0.0f;
    sautils->ScriptCommand(&CMD_STORE_OFFSET_ACTOR, pActor, 0.0f, isBike ? 3.8f : 5.6f, 0.0f, &fx, &fy, &fz);

    int bestCar = 0;
    float bestDistSq = 3.6f * 3.6f;

    int vehPoolSize = sautils->GetPoolSize(POOLTYPE_VEHICLES);
    for (int i = 0; i < vehPoolSize; ++i)
    {
        void* vPtr = sautils->GetPoolMember(POOLTYPE_VEHICLES, i);
        if (!vPtr || (uintptr_t)vPtr < 0x10000 || vPtr == carriedCarPtr) continue;
        int cHandle = fnGetVehicleRef(vPtr);
        if (cHandle == 0 || cHandle == playerCar || cHandle == carriedCar) continue;
        if (!sautils->ScriptCommand(&CMD_IS_CAR_DEFINED, cHandle)) continue;

        float vx = 0.0f, vy = 0.0f, vz = 0.0f;
        GetVehicleWorldCenter(vPtr, vx, vy, vz);
        float dx = vx - fx;
        float dy = vy - fy;
        float dz = vz - fz;
        float dSq = dx * dx + dy * dy + dz * dz;
        if (dSq <= bestDistSq)
        {
            bestDistSq = dSq;
            bestCar = cHandle;
        }
    }
    return bestCar;
}

static void KeepMagnetOccupantsOnVehicle(int targetCar, bool lockOn, bool clearTaskOnce = false)
{
    if (!sautils || !fnGetVehicle || !fnGetPedRef || targetCar == 0) return;
    if (!sautils->ScriptCommand(&CMD_IS_CAR_DEFINED, targetCar)) return;

    void* vPtr = fnGetVehicle(targetCar);
    if (!vPtr || (uintptr_t)vPtr < 0x10000) return;

    int flag = lockOn ? 1 : 0;
    int pedPoolSize = sautils->GetPoolSize(POOLTYPE_PEDS);
    for (int i = 0; i < pedPoolSize; ++i)
    {
        void* pedPtr = sautils->GetPoolMember(POOLTYPE_PEDS, i);
        if (!pedPtr || (uintptr_t)pedPtr < 0x10000) continue;

        bool isOcc = false;
        if (fnVehIsDriver && fnVehIsDriver(vPtr, pedPtr)) isOcc = true;
        else if (fnVehIsPassenger && fnVehIsPassenger(vPtr, pedPtr)) isOcc = true;

        if (isOcc)
        {
            int pedHandle = fnGetPedRef(pedPtr);
            if (pedHandle != 0 && pedHandle != playerActor && sautils->ScriptCommand(&CMD_IS_ACTOR_DEFINED, pedHandle))
            {
                if (clearTaskOnce && lockOn && !sautils->ScriptCommand(&CMD_IS_ACTOR_DEAD, pedHandle))
                {
                    sautils->ScriptCommand(&CMD_CLEAR_ACTOR_TASK, pedHandle);
                }
                sautils->ScriptCommand(&CMD_STAY_ON_BIKE, pedHandle, flag);
                sautils->ScriptCommand(&CMD_SET_ACTOR_LOCKED_CAR, pedHandle, flag);
            }
        }
    }
}

static void AttachMagnetEntityWithTracking(void* candPtr, void* hostPtr, const CVector& offset, const CVector& rot)
{
    if (!fnAttachEntityToEntity || !candPtr || !hostPtr) return;

#if defined(__aarch64__) || defined(__LP64__)
    constexpr size_t kStartOff = 0x60;
    constexpr size_t kEndOff   = 0x220;
#else
    constexpr size_t kStartOff = 0x40;
    constexpr size_t kEndOff   = 0x110;
#endif
    constexpr size_t kSlots    = (kEndOff - kStartOff) / sizeof(void*);
    void* beforeSlots[kSlots]{};
    if (sAttachedToFieldOffset == 0)
    {
        for (size_t i = 0; i < kSlots; ++i)
        {
            beforeSlots[i] = *(void**)((uintptr_t)candPtr + kStartOff + i * sizeof(void*));
        }
    }

    fnAttachEntityToEntity(candPtr, hostPtr, offset, rot);

    if (sAttachedToFieldOffset == 0)
    {
        for (size_t i = 0; i < kSlots; ++i)
        {
            uintptr_t off = kStartOff + i * sizeof(void*);
            void* afterVal = *(void**)((uintptr_t)candPtr + off);
            if (beforeSlots[i] != hostPtr && afterVal == hostPtr)
            {
                sAttachedToFieldOffset = off;
                break;
            }
        }
    }
}

void DetachMagnetEntityNative(int targetCar, void* targetPtr)
{
    gAllowMagnetDetach = true;
    if (targetPtr && IsValidVehiclePoolPtr(targetPtr))
    {
        if (Orig_DettachEntityFromEntity)
        {
            Orig_DettachEntityFromEntity(targetPtr, 0.0f, 0.0f, 0.0f, true);
        }
        else if (fnDettachEntityFromEntity)
        {
            fnDettachEntityFromEntity(targetPtr, 0.0f, 0.0f, 0.0f, true);
        }
        else if (targetCar != 0 && sautils->ScriptCommand(&CMD_IS_CAR_DEFINED, targetCar))
        {
            sautils->ScriptCommand(&CMD_DETACH_CAR, targetCar, 0.0f, 0.0f, 0.0f, 0);
        }
    }
    else if (targetCar != 0 && sautils->ScriptCommand(&CMD_IS_CAR_DEFINED, targetCar))
    {
        sautils->ScriptCommand(&CMD_DETACH_CAR, targetCar, 0.0f, 0.0f, 0.0f, 0);
    }
    gAllowMagnetDetach = false;
}

void ReleaseMagnetTarget(bool launchCar, int playerCar, int pActor, uint64_t nowMs = 0ULL)
{
    bool isArmedBomb = (FindArmedMagnetBomb(gMagnetCar) != nullptr);

    void* magPtr = (gMagnetCar != 0 && fnGetVehicle) ? fnGetVehicle(gMagnetCar) : gMagnetCarPtr;
    if (magPtr && !IsValidVehiclePoolPtr(magPtr)) magPtr = nullptr;

    DetachMagnetEntityNative(gMagnetCar, magPtr);

    if (!bSpeedMeter && playerCar != 0 && sautils->ScriptCommand(&CMD_IS_CAR_DEFINED, playerCar))
    {
        sautils->ScriptCommand(&CMD_SET_CAR_IMMUNITIES, playerCar, 0, 0, 0, 0, 0);
    }

    if (gMagnetCar != 0 && sautils->ScriptCommand(&CMD_IS_CAR_DEFINED, gMagnetCar))
    {
        sautils->ScriptCommand(&CMD_SET_CAR_COLLISION, gMagnetCar, 1);
        if (!isArmedBomb)
        {
            sautils->ScriptCommand(&CMD_SET_CAR_IMMUNITIES, gMagnetCar, 0, 0, 0, 0, 0);
            sautils->ScriptCommand(&CMD_SET_CAR_LOCKED, gMagnetCar, 0);
            if (!sautils->ScriptCommand(&CMD_IS_CAR_WRECKED, gMagnetCar))
            {
                sautils->ScriptCommand(&CMD_SET_CAR_DOOR_STATUS, gMagnetCar, 1);
            }
            KeepMagnetOccupantsOnVehicle(gMagnetCar, false, false);
        }
        else
        {
            // Keep doors locked & occupants trapped while the launched car finishes its 3s fire countdown!
            if (!sautils->ScriptCommand(&CMD_IS_CAR_WRECKED, gMagnetCar))
            {
                sautils->ScriptCommand(&CMD_SET_CAR_DOOR_STATUS, gMagnetCar, 4);
                KeepMagnetOccupantsOnVehicle(gMagnetCar, true, false);
            }
        }

        if (launchCar && playerCar != 0 && sautils->ScriptCommand(&CMD_IS_CAR_DEFINED, playerCar))
        {
            static float f1x = 0.0f, f1y = 0.0f, f1z = 0.0f;
            static float f0x = 0.0f, f0y = 0.0f, f0z = 0.0f;
            sautils->ScriptCommand(&CMD_STORE_OFFSET_ACTOR, pActor, 0.0f, 6.0f, 0.0f, &f1x, &f1y, &f1z);
            sautils->ScriptCommand(&CMD_STORE_OFFSET_ACTOR, pActor, 0.0f, 0.0f, 0.0f, &f0x, &f0y, &f0z);

            float dx = f1x - f0x;
            float dy = f1y - f0y;
            float len = std::sqrt(dx * dx + dy * dy);
            if (len > 0.001f) { dx /= len; dy /= len; }
            else { dx = 0.0f; dy = 1.0f; }

            int pwr = nMagnetLaunchPower;
            if (pwr < 0) pwr = 0;
            if (pwr > 100) pwr = 100;
            float spd = 0.10f + ((float)pwr * 0.021f);
            float liftZ = 0.06f;

            float pVx = 0.0f, pVy = 0.0f;
#if defined(__aarch64__) || defined(__LP64__)
            static float hostSpd = 0.0f;
            hostSpd = 0.0f;
            sautils->ScriptCommand(&CMD_GET_CAR_SPEED, playerCar, &hostSpd);
            // Convert GTA:SA speed units (~m/s) to CPhysical moveSpeed scale (~1/50)
            pVx = dx * (hostSpd * 0.02f);
            pVy = dy * (hostSpd * 0.02f);
#else
            if (gMagnetHostVehPtr != nullptr && IsValidVehiclePoolPtr(gMagnetHostVehPtr))
            {
                pVx = *(float*)((uintptr_t)gMagnetHostVehPtr + 0x48);
                pVy = *(float*)((uintptr_t)gMagnetHostVehPtr + 0x4C);
            }
#endif

            float launchVx = (pVx * 0.45f) + dx * spd;
            float launchVy = (pVy * 0.45f) + dy * spd;

#if !defined(__aarch64__) && !defined(__LP64__)
            if (magPtr)
            {
                *(float*)((uintptr_t)magPtr + 0x48) = launchVx;
                *(float*)((uintptr_t)magPtr + 0x4C) = launchVy;
                *(float*)((uintptr_t)magPtr + 0x50) = liftZ;
            }
#endif
            sautils->ScriptCommand(&CMD_SET_CAR_VELOCITY, gMagnetCar,
                launchVx, launchVy, liftZ,
                0.06f, 0.04f, 0.12f);
            sautils->ScriptCommand(&CMD_PLAY_SOUND, 1134, 0.0f, 0.0f, 0.0f);
            gMagnetCooldownUntilMs = (nowMs > 0ULL ? nowMs : GetNowMs()) + 400ULL;
        }
        else
        {
            // Gentle normal release (R1 + Circle): set down smoothly without launching
            float dropVx = 0.0f, dropVy = 0.0f;
#if !defined(__aarch64__) && !defined(__LP64__)
            if (gMagnetHostVehPtr != nullptr && IsValidVehiclePoolPtr(gMagnetHostVehPtr))
            {
                dropVx = *(float*)((uintptr_t)gMagnetHostVehPtr + 0x48) * 0.25f;
                dropVy = *(float*)((uintptr_t)gMagnetHostVehPtr + 0x4C) * 0.25f;
            }
            if (magPtr)
            {
                *(float*)((uintptr_t)magPtr + 0x48) = dropVx;
                *(float*)((uintptr_t)magPtr + 0x4C) = dropVy;
                *(float*)((uintptr_t)magPtr + 0x50) = -0.02f;
            }
#endif
            sautils->ScriptCommand(&CMD_SET_CAR_VELOCITY, gMagnetCar,
                dropVx, dropVy, -0.02f,
                0.0f, 0.0f, 0.0f);
            gMagnetCooldownUntilMs = (nowMs > 0ULL ? nowMs : GetNowMs()) + 450ULL;
        }
    }

    gMagnetCar = 0;
    gMagnetCarPtr = nullptr;
    gMagnetAttached = false;
    bMagnetBurning = false;
    bMagnetExploded = false;
}

void ProcessArmedMagnetBombs(uint64_t nowMs)
{
    if (!sautils) return;

    for (int i = 0; i < kMaxArmedMagnetBombs; ++i)
    {
        ArmedMagnetBomb& slot = gArmedMagnetBombs[i];
        if (!slot.active) continue;

        if (slot.carHandle == 0 || !sautils->ScriptCommand(&CMD_IS_CAR_DEFINED, slot.carHandle))
        {
            if (slot.fxHandle != 0)
            {
                sautils->ScriptCommand(&CMD_KILL_FX_SYSTEM, slot.fxHandle);
            }
            slot = ArmedMagnetBomb{};
            continue;
        }

        if (nowMs < slot.explodeAtMs)
        {
            // Still counting down (whether attached to magnet or flying after launch)
            if (!sautils->ScriptCommand(&CMD_IS_CAR_WRECKED, slot.carHandle))
            {
                sautils->ScriptCommand(&CMD_SET_CAR_HEALTH, slot.carHandle, 1000);
                sautils->ScriptCommand(&CMD_SET_CAR_IMMUNITIES, slot.carHandle, 1, 1, 1, 1, 1);
                sautils->ScriptCommand(&CMD_SET_CAR_DOOR_STATUS, slot.carHandle, 4);
                KeepMagnetOccupantsOnVehicle(slot.carHandle, true, false);
            }
            continue;
        }

        // 3.0-second timer finished -> kill fire FX and detonate!
        if (slot.fxHandle != 0)
        {
            sautils->ScriptCommand(&CMD_KILL_FX_SYSTEM, slot.fxHandle);
            slot.fxHandle = 0;
        }

        bool isWrecked = (sautils->ScriptCommand(&CMD_IS_CAR_WRECKED, slot.carHandle) != 0);
        if (!isWrecked)
        {
            // Explode for real: turns into charred wreck and kills trapped occupants inside
            sautils->ScriptCommand(&CMD_SET_CAR_IMMUNITIES, slot.carHandle, 0, 0, 0, 0, 0);
            sautils->ScriptCommand(&CMD_EXPLODE_CAR, slot.carHandle);
        }
        else
        {
            // Already wrecked: detonate full car explosion at its current world coordinates (attached or launched)
            void* vPtr = fnGetVehicle ? fnGetVehicle(slot.carHandle) : nullptr;
            if (IsValidVehiclePoolPtr(vPtr))
            {
                float ex = 0.0f, ey = 0.0f, ez = 0.0f;
                GetVehicleWorldCenter(vPtr, ex, ey, ez);
                sautils->ScriptCommand(&CMD_CREATE_EXPLOSION, ex, ey, ez, 7, 0.7f);
            }
        }

        if (gMagnetAttached && gMagnetCar == slot.carHandle)
        {
            bMagnetExploded = true;
            bMagnetBurning = false;
        }

        slot = ArmedMagnetBomb{};
    }
}

void ProcessStandaloneCarMagnet(int pActor, uint64_t nowMs)
{
    gMagnetCapturableCar = 0;

    bool isDriving = (sautils->ScriptCommand(&CMD_IS_ACTOR_DRIVING, pActor) != 0);
    static int car = 0;
    car = 0;
    if (isDriving) sautils->ScriptCommand(&CMD_GET_ACTOR_CAR, pActor, &car);

    gMagnetHostVehPtr = (isDriving && car != 0 && fnGetVehicle) ? fnGetVehicle(car) : nullptr;
    if (gMagnetHostVehPtr != nullptr && !IsValidVehiclePoolPtr(gMagnetHostVehPtr))
    {
        gMagnetHostVehPtr = nullptr;
    }

    if (!bCarMagnetEnabled || !isDriving || car == 0 || !sautils->ScriptCommand(&CMD_IS_CAR_DEFINED, car))
    {
        if (gMagnetAttached || gMagnetCar != 0)
        {
            ReleaseMagnetTarget(false, car, pActor, nowMs);
        }
        bPrevCircleBtn = false;
        bPrevL3Btn = false;
        return;
    }

    bool circleDown = IsCircleButtonPressed();
    bool justPressedCircle = (circleDown && !bPrevCircleBtn);
    bPrevCircleBtn = circleDown;

    bool l3Down = IsL3ButtonPressed();
    bool justPressedL3 = (l3Down && !bPrevL3Btn);
    bPrevL3Btn = l3Down;

    if (gMagnetAttached)
    {
        if (gMagnetCar == 0 || !sautils->ScriptCommand(&CMD_IS_CAR_DEFINED, gMagnetCar))
        {
            ReleaseMagnetTarget(false, car, pActor, nowMs);
            return;
        }

        if (justPressedCircle)
        {
            bool gentleDrop = IsR1ButtonPressed();
            ReleaseMagnetTarget(!gentleDrop, car, pActor, nowMs);
            gMagnetToastExpireMs = nowMs + 900ULL;
            return;
        }

        // Always keep player's own vehicle fire- and explosion-proof while holding a magneted car
        if (!bSpeedMeter)
        {
            sautils->ScriptCommand(&CMD_SET_CAR_IMMUNITIES, car, 0, 1, 1, 0, 0);
        }

        void* magPtr  = fnGetVehicle ? fnGetVehicle(gMagnetCar) : gMagnetCarPtr;
        void* hostPtr = gMagnetHostVehPtr ? gMagnetHostVehPtr : (fnGetVehicle ? fnGetVehicle(car) : nullptr);
        bool isBike = (sautils->ScriptCommand(&CMD_IS_DRIVING_BIKE, pActor) != 0);

        bool alreadyWrecked = (bMagnetExploded || sautils->ScriptCommand(&CMD_IS_CAR_WRECKED, gMagnetCar) != 0);

        // Always keep fine magneted cars healthy & fire-proof until the 3s countdown finishes
        // so CEventVehicleOnFire NEVER fires and occupants NEVER panic or jump out!
        if (!alreadyWrecked)
        {
            sautils->ScriptCommand(&CMD_SET_CAR_HEALTH, gMagnetCar, 1000);
            sautils->ScriptCommand(&CMD_SET_CAR_IMMUNITIES, gMagnetCar, 1, 1, 1, 1, 1);
            sautils->ScriptCommand(&CMD_SET_CAR_DOOR_STATUS, gMagnetCar, 4);
        }

        // Pressing L3 starts a uniform 3-second fire_car FX countdown on EVERY attached car (fine or wrecked)
        if (justPressedL3)
        {
            StartArmedMagnetBomb(gMagnetCar, nowMs);
        }
        bMagnetBurning = (FindArmedMagnetBomb(gMagnetCar) != nullptr);

        if (IsValidVehiclePoolPtr(magPtr) && IsValidVehiclePoolPtr(hostPtr))
        {
            gMagnetCarPtr = magPtr;
            CVector offset = { 0.0f, isBike ? 4.45f : 6.35f, isBike ? 0.25f : 0.30f };
            CVector rot    = { 0.0f, 0.0f, 0.0f };

            if (sAttachedToFieldOffset != 0 &&
                *(void**)((uintptr_t)magPtr + sAttachedToFieldOffset) != hostPtr)
            {
                AttachMagnetEntityWithTracking(magPtr, hostPtr, offset, rot);
            }
        }

        sautils->ScriptCommand(&CMD_SET_CAR_COLLISION, gMagnetCar, 0);
        KeepMagnetOccupantsOnVehicle(gMagnetCar, true, bMagnetBurning);
        return;
    }

    if (nowMs < gMagnetCooldownUntilMs) return;

    int candCar = FindCapturableMagnetCar(car, pActor);
    gMagnetCapturableCar = candCar;

    if (candCar != 0 && justPressedCircle)
    {
        void* candPtr = fnGetVehicle ? fnGetVehicle(candCar) : nullptr;
        void* hostPtr = gMagnetHostVehPtr ? gMagnetHostVehPtr : (fnGetVehicle ? fnGetVehicle(car) : nullptr);
        if (!IsValidVehiclePoolPtr(candPtr) || !IsValidVehiclePoolPtr(hostPtr) || candPtr == hostPtr) return;

        bool isBike = (sautils->ScriptCommand(&CMD_IS_DRIVING_BIKE, pActor) != 0);
        CVector offset = { 0.0f, isBike ? 4.45f : 6.35f, isBike ? 0.25f : 0.30f };
        CVector rot    = { 0.0f, 0.0f, 0.0f };

        if (!fnAttachEntityToEntity) return;
        AttachMagnetEntityWithTracking(candPtr, hostPtr, offset, rot);

        gMagnetCar = candCar;
        gMagnetCarPtr = candPtr;
        gMagnetAttached = true;
        bMagnetBurning = false;
        bMagnetExploded = (sautils->ScriptCommand(&CMD_IS_CAR_WRECKED, gMagnetCar) != 0);
            gMagnetToastExpireMs = nowMs + 1200ULL;
        sautils->ScriptCommand(&CMD_TURN_OFF_ENGINE, gMagnetCar);
        sautils->ScriptCommand(&CMD_SET_CAR_COLLISION, gMagnetCar, 0);
        sautils->ScriptCommand(&CMD_SET_CAR_LOCKED, gMagnetCar, 1);
        sautils->ScriptCommand(&CMD_SET_CAR_DOOR_STATUS, gMagnetCar, 4);
        KeepMagnetOccupantsOnVehicle(gMagnetCar, true, true);
        sautils->ScriptCommand(&CMD_PLAY_SOUND, 1133, 0.0f, 0.0f, 0.0f);
    }
}

// ----------------------------------------------------
// 8. Car Door Auto-Lock on Enter / Auto-Unlock on Exit
//    (+ Manual Left D-Pad = Lock, Right D-Pad = Unlock)
//    Continuously enforces lock (2) while inside so GTA:SA's
//    enter-car task cannot reset m_eDoorLock back to unlocked.
// ----------------------------------------------------
void ProcessDoorControl(int playerActor, uint64_t nowMs)
{
    bool isDriving = (sautils->ScriptCommand(&CMD_IS_ACTOR_DRIVING, playerActor) != 0);
    static int car = 0;
    car = 0;
    if (isDriving)
    {
        sautils->ScriptCommand(&CMD_GET_ACTOR_CAR, playerActor, &car);
    }
    bool hasValidCar = (isDriving && car != 0 && sautils->ScriptCommand(&CMD_IS_CAR_DEFINED, car) != 0);

    // Keep recently exited vehicle unlocked for 1s so GTA:SA exit tasks cannot re-lock it
    if (recentUnlockedCar != 0)
    {
        if (nowMs >= recentUnlockUntilMs || !sautils->ScriptCommand(&CMD_IS_CAR_DEFINED, recentUnlockedCar) ||
            (hasValidCar && car == recentUnlockedCar))
        {
            recentUnlockedCar = 0;
        }
        else
        {
            sautils->ScriptCommand(&CMD_SET_CAR_DOOR_STATUS, recentUnlockedCar, 1); // 1 = CARLOCK_UNLOCKED
        }
    }

    // 1. Auto-unlock whenever player exits or switches away from a locked vehicle
    if (lockedPlayerCar != 0)
    {
        if (!sautils->ScriptCommand(&CMD_IS_CAR_DEFINED, lockedPlayerCar))
        {
            lockedPlayerCar = 0;
        }
        else if (!hasValidCar || car != lockedPlayerCar)
        {
            int exitedCar = lockedPlayerCar;
            sautils->ScriptCommand(&CMD_SET_CAR_DOOR_STATUS, exitedCar, 1); // 1 = CARLOCK_UNLOCKED
            lockedPlayerCar = 0;
            recentUnlockedCar = exitedCar;
            recentUnlockUntilMs = nowMs + 1000ULL;
        }
    }

    // Safety net: if player just exited prevDrivenDoorCar, ensure it is unlocked (status 1)
    if (prevDrivenDoorCar != 0 && (!hasValidCar || car != prevDrivenDoorCar))
    {
        if (sautils->ScriptCommand(&CMD_IS_CAR_DEFINED, prevDrivenDoorCar))
        {
            sautils->ScriptCommand(&CMD_SET_CAR_DOOR_STATUS, prevDrivenDoorCar, 1);
            recentUnlockedCar = prevDrivenDoorCar;
            recentUnlockUntilMs = nowMs + 1000ULL;
        }
        bManuallyUnlockedCurCar = false;
    }

    bool leftDown  = (sautils->ScriptCommand(&CMD_IS_HID_PRESSED, 14) != 0); // Left D-Pad
    bool rightDown = (sautils->ScriptCommand(&CMD_IS_HID_PRESSED, 43) != 0); // Right D-Pad (HID 43)
    bool justLeft  = (leftDown && !bPrevDoorLeft);
    bool justRight = (rightDown && !bPrevDoorRight);
    bPrevDoorLeft  = leftDown;
    bPrevDoorRight = rightDown;

    // 2. Auto-lock silently when player enters a vehicle (no toast/sound unless pressed manually)
    if (bDoorControl && hasValidCar && car != prevDrivenDoorCar)
    {
        bManuallyUnlockedCurCar = false;
        lockedPlayerCar = car;
        sautils->ScriptCommand(&CMD_SET_CAR_DOOR_STATUS, car, 2); // 2 = CARLOCK_LOCKED
        lastDoorTimeMs = nowMs;
    }

    prevDrivenDoorCar = hasValidCar ? car : 0;

    if (!bDoorControl || !hasValidCar) return;

    // 3. Manual override while inside the vehicle
    if (nowMs - lastDoorTimeMs >= 300ULL)
    {
        if (justLeft) // Left D-Pad -> Locked
        {
            bManuallyUnlockedCurCar = false;
            lockedPlayerCar = car;
            sautils->ScriptCommand(&CMD_SET_CAR_DOOR_STATUS, car, 2); // 2 = CARLOCK_LOCKED
            sautils->ScriptCommand(&CMD_PLAY_SOUND, 1085, 0.0f, 0.0f, 0.0f);
            bDoorToastLocked = true;
            doorToastExpireMs = nowMs + 1600ULL;
            lastDoorTimeMs = nowMs;
        }
        else if (justRight) // Right D-Pad -> Unlocked
        {
            bManuallyUnlockedCurCar = true;
            if (lockedPlayerCar == car) lockedPlayerCar = 0;
            sautils->ScriptCommand(&CMD_SET_CAR_DOOR_STATUS, car, 1); // 1 = CARLOCK_UNLOCKED
            sautils->ScriptCommand(&CMD_PLAY_SOUND, 1085, 0.0f, 0.0f, 0.0f);
            bDoorToastLocked = false;
            doorToastExpireMs = nowMs + 1600ULL;
            lastDoorTimeMs = nowMs;
        }
    }

    // 4. Continuously enforce CARLOCK_LOCKED (2) while inside unless manually unlocked
    if (!bManuallyUnlockedCurCar && lockedPlayerCar == car)
    {
        sautils->ScriptCommand(&CMD_SET_CAR_DOOR_STATUS, car, 2);
    }
}

// ----------------------------------------------------
// 9. Auto No-Flip (Analog stick recovery)
// ----------------------------------------------------
void ProcessNoFlip(int playerActor)
{
    if (!bNoFlipEnabled) return;
    if (!sautils->ScriptCommand(&CMD_IS_ACTOR_DRIVING, playerActor)) return;
    if (sautils->ScriptCommand(&CMD_IS_DRIVING_PLANE, playerActor)) return;
    if (sautils->ScriptCommand(&CMD_IS_DRIVING_HELI, playerActor)) return;
    if (sautils->ScriptCommand(&CMD_IS_DRIVING_BIKE, playerActor)) return;

    static int car = 0;
    car = 0;
    sautils->ScriptCommand(&CMD_GET_ACTOR_CAR, playerActor, &car);
    if (car == 0 || !sautils->ScriptCommand(&CMD_IS_CAR_DEFINED, car)) return;

    static float yAngle = 0.0f;
    yAngle = 0.0f;
    sautils->ScriptCommand(&CMD_GET_CAR_Y_ANGLE, car, &yAngle);

    if ((yAngle > 85.0f && yAngle < 180.0f) || (yAngle > -180.0f && yAngle < -85.0f))
    {
        static int jx = 0, jy = 0, dummy1 = 0, dummy2 = 0;
        sautils->ScriptCommand(&CMD_GET_JOYSTICK_OFFSET, 0, &jx, &jy, &dummy1, &dummy2);
        float fx = (float)jx / -128.0f;
        float fy = (float)jy / 128.0f;
        float rollVel = (yAngle > 0.0f) ? 0.5f : -0.5f;
        sautils->ScriptCommand(&CMD_SET_CAR_ROT_VELOCITY, car, fy, rollVel, fx);
    }
}

// ----------------------------------------------------
// 10. More Peds & Driving Spawn Fix
//     Raises mobile ped cap/density and refreshes population
//     while driving forward so peds keep spawning ahead.
// ----------------------------------------------------
void ProcessPedPopulationFix(int pActor, uint64_t nowMs)
{
    if (!sautils) return;

    if (gOrigMaxPedsInUse == 0 && pMaxPedsInUse != nullptr)
    {
        int curMax = *pMaxPedsInUse;
        gOrigMaxPedsInUse = (curMax > 5 && curMax < 120) ? curMax : 25;
    }

    if (!bMorePedsEnabled)
    {
        if (!bPedPopRestored)
        {
            if (pMaxPedsInUse && gOrigMaxPedsInUse > 0) *pMaxPedsInUse = gOrigMaxPedsInUse;
            if (pPedDensityMultiplier) *pPedDensityMultiplier = 1.0f;
            sautils->ScriptCommand(&CMD_SET_PED_DENSITY_MULT, 1.0f);
            bPedPopRestored = true;
        }
        return;
    }

    bPedPopRestored = false;

    if (nowMs - gLastPedPopTickMs < 200ULL) return;
    gLastPedPopTickMs = nowMs;

    if (sautils->ScriptCommand(&CMD_IS_CUTSCENE_LOADED)) return;

    // Raise Android's low ped cap & density multiplier
    if (pMaxPedsInUse && *pMaxPedsInUse < 45)
    {
        *pMaxPedsInUse = 45;
    }
    if (pPedDensityMultiplier)
    {
        *pPedDensityMultiplier = 2.5f;
    }
    sautils->ScriptCommand(&CMD_SET_PED_DENSITY_MULT, 2.5f);

    // While driving, recycle out-of-range behind-car peds and top up ahead-of-car spawns
    if (sautils->ScriptCommand(&CMD_IS_ACTOR_DRIVING, pActor))
    {
        if (fnManageAllPopulation)
        {
            fnManageAllPopulation();
        }
        if (fnAddToPopulation)
        {
            int curPeds = (pTotalPeds != nullptr) ? *pTotalPeds : 0;
            if (curPeds < 42)
            {
                fnAddToPopulation(16.0f, 68.0f, 24.0f, 72.0f);
                fnAddToPopulation(16.0f, 68.0f, 24.0f, 72.0f);
            }
        }
    }
}

// ----------------------------------------------------
// Central Player Update Loop
// ----------------------------------------------------
void Hook_GiveWeapon(void* ped, int weaponType, uint32_t ammo, bool likeUnused)
{
    if (bNoKnucklesEnabled && weaponType == 1) return;
    if (Orig_GiveWeapon) Orig_GiveWeapon(ped, weaponType, ammo, likeUnused);
}

bool Hook_CanPickUpWeapon(int weaponType)
{
    if (bNoKnucklesEnabled && weaponType == 1) return false;
    return Orig_CanPickUpWeapon ? Orig_CanPickUpWeapon(weaponType) : true;
}

int Hook_GenerateNewPickup(CVector coors, uint32_t modelId, uint8_t pickupType, uint32_t ammo, uint32_t moneyPerDay, bool isEmpty, char* message)
{
    if (bNoKnucklesEnabled && modelId == 331) return -1;
    return Orig_GenerateNewPickup ? Orig_GenerateNewPickup(coors, modelId, pickupType, ammo, moneyPerDay, isEmpty, message) : -1;
}

void Hook_SetWeaponLockOnTarget(void* ped, void* targetEntity)
{
    if (fnFindPlayerPed && ped == fnFindPlayerPed(-1))
    {
        if (targetEntity != nullptr && IsCarriedEntityPtr(targetEntity))
        {
            gLockedTargetEntity = nullptr;
            if (Orig_SetWeaponLockOnTarget) Orig_SetWeaponLockOnTarget(ped, nullptr);
            EraseStuckWeaponReticleNow();
            return;
        }
        gLockedTargetEntity = targetEntity;
        if (targetEntity == nullptr && (carriedPed != 0 || carriedCar != 0))
        {
            EraseStuckWeaponReticleNow();
        }
    }
    if (Orig_SetWeaponLockOnTarget) Orig_SetWeaponLockOnTarget(ped, targetEntity);
}

bool Hook_PedCanBeTargetted(void* playerPed, void* targetPed)
{
    if (targetPed != nullptr && IsCarriedEntityPtr(targetPed))
    {
        return false; // Skip carried ped & occupants inside carried car so CJ locks onto OTHER targets!
    }
    return Orig_PedCanBeTargetted ? Orig_PedCanBeTargetted(playerPed, targetPed) : false;
}

void* Hook_FindPedToAttack(void* playerPed)
{
    void* res = Orig_FindPedToAttack ? Orig_FindPedToAttack(playerPed) : nullptr;
    if (res != nullptr && IsCarriedEntityPtr(res))
    {
        return nullptr; // Prevent melee auto-lock (e.g. Nightstick) from snapping back to carried ped/car occupants
    }
    return res;
}

void Hook_MarkTarget(int index, CVector pos, uint8_t r, uint8_t g, uint8_t b, uint8_t a, float size, bool bPulsate)
{
    if (index == 0 && (carriedPed != 0 || carriedCar != 0))
    {
        // Never draw the 3D reticle on a carried entity, an occupant of a carried car, or an empty/stale lock
        if (gLockedTargetEntity == nullptr || IsCarriedEntityPtr(gLockedTargetEntity) || IsPosNearCarriedEntity(pos))
        {
            EraseStuckWeaponReticleNow();
            return;
        }
    }
    if (index == 0 && gLockedTargetEntity != nullptr && IsValidVehiclePoolPtr(gLockedTargetEntity))
    {
        size = ComputeVehicleReticleSize(gLockedTargetEntity);
    }
    if (Orig_MarkTarget) Orig_MarkTarget(index, pos, r, g, b, a, size, bPulsate);
}

void OnPlayerUpdate(uintptr_t playerInfo)
{
    if (!sautils) return;
    if (!sautils->ScriptCommand(&CMD_IS_PLAYER_DEFINED, 0)) return;

    static int curPlayer = 0;
    curPlayer = 0;
    sautils->ScriptCommand(&CMD_GET_PLAYER_ACTOR, 0, &curPlayer);
    if (curPlayer == 0) return;
    playerActor = curPlayer;

    uint64_t nowMs = GetNowMs();
    {
        static uint32_t sPrevGameTimeMs = 0;
        bool clockTicked = true;
        if (pGameTimeMs != nullptr)
        {
            uint32_t gt = *pGameTimeMs;
            clockTicked = (gt != sPrevGameTimeMs);
            sPrevGameTimeMs = gt;
        }
        if (clockTicked)
        {
            gLastActiveGameplayMs.store(nowMs);
        }
    }

    bool gamePaused = gAudioHardwarePaused.load() ||
                      (pUserPause && *pUserPause) ||
                      (pCodePause && *pCodePause) ||
                      gLastActiveGameplayMs.load() == 0 ||
                      (nowMs > gLastActiveGameplayMs.load() && (nowMs - gLastActiveGameplayMs.load()) > 150ULL);

    if (gamePaused)
    {
        gCustomStreamActive.store(false);
        gTotalRadioPlayer.StopAndFlushNow();
        SetVanillaRadioMuted(false);
    }

    SyncCustomRadioState();
    if (!gRadioIsPlaying.load())
    {
        gCustomStreamActive.store(false);
        gTotalRadioPlayer.StopAndFlushNow();
    }
    ProcessSuperCarry(playerActor);
    ProcessNoReload();
    ProcessSpeedBoost(playerActor, nowMs);
    ProcessSuperPunch(playerActor, nowMs);
    ProcessLandmines(playerActor, nowMs);
    ProcessSpeedMeter(playerActor);
    ProcessHeavyCarAndDozer(playerActor);
    ProcessStandaloneCarMagnet(playerActor, nowMs);
    ProcessArmedMagnetBombs(nowMs);
    ProcessDoorControl(playerActor, nowMs);
    ProcessNoFlip(playerActor);
    ProcessPedPopulationFix(playerActor, nowMs);
}

// ----------------------------------------------------
// Mods Settings Callbacks
// ----------------------------------------------------
void OnCarryToggle(int oldVal, int newVal, void* data)
{
    bCarryEnabled = (newVal != 0);
    if (!bCarryEnabled) ReleaseCarriedEntity(false);
    cfg->Bind("CarryEnabled", bCarryEnabled)->SetBool(bCarryEnabled);
    cfg->Save();
}

void OnCarryWithGunsChanged(int oldVal, int newVal, void* data)
{
    bCarryWithGuns = (newVal != 0);
    cfg->Bind("CarryWithGuns", bCarryWithGuns)->SetBool(bCarryWithGuns);
    cfg->Save();
}

void OnCarThrowForceChanged(int oldVal, int newVal, void* data)
{
    if (newVal >= 0 && newVal < 4)
    {
        nCarThrowForceIdx = newVal;
        cfg->Bind("CarThrowForceIdx", nCarThrowForceIdx)->SetInt(nCarThrowForceIdx);
        cfg->Save();
    }
}

void OnPedThrowForceChanged(int oldVal, int newVal, void* data)
{
    if (newVal >= 0 && newVal < 4)
    {
        nPedThrowForceIdx = newVal;
        cfg->Bind("PedThrowForceIdx", nPedThrowForceIdx)->SetInt(nPedThrowForceIdx);
        cfg->Save();
    }
}

void OnNoKnucklesChanged(int oldVal, int newVal, void* data)
{
    bNoKnucklesEnabled = (newVal != 0);
    if (bNoKnucklesEnabled && playerActor != 0)
    {
        StripBrassKnucklesIfNeeded(playerActor);
    }
    cfg->Bind("NoKnuckles", bNoKnucklesEnabled)->SetBool(bNoKnucklesEnabled);
    cfg->Save();
}

void OnSuperPunchChanged(int oldVal, int newVal, void* data)
{
    if (newVal >= 0 && newVal <= 10)
    {
        nSuperPunchLevel = newVal;
        cfg->Bind("SuperPunchLevel", nSuperPunchLevel)->SetInt(nSuperPunchLevel);
        cfg->Save();
    }
}

void OnSpeedBoostChanged(int oldVal, int newVal, void* data)
{
    if (newVal >= 0 && newVal <= 2)
    {
        nSpeedBoostLevel = newVal;
        cfg->Bind("SpeedBoostLevel", nSpeedBoostLevel)->SetInt(nSpeedBoostLevel);
        cfg->Save();
    }
}

void OnNoReloadChanged(int oldVal, int newVal, void* data)
{
    bNoReloadEnabled = (newVal != 0);
    cfg->Bind("NoReload", bNoReloadEnabled)->SetBool(bNoReloadEnabled);
    cfg->Save();
}

void OnLandmineChanged(int oldVal, int newVal, void* data)
{
    bLandmineEnabled = (newVal != 0);
    cfg->Bind("Landmine", bLandmineEnabled)->SetBool(bLandmineEnabled);
    cfg->Save();
}

void OnSpeedMeterChanged(int oldVal, int newVal, void* data)
{
    bSpeedMeter = (newVal != 0);
    cfg->Bind("SpeedMeter", bSpeedMeter)->SetBool(bSpeedMeter);
    cfg->Save();
}

void OnHeavyCarChanged(int oldVal, int newVal, void* data)
{
    bHeavyCarEnabled = (newVal != 0);
    cfg->Bind("HeavyCar", bHeavyCarEnabled)->SetBool(bHeavyCarEnabled);
    cfg->Save();
}

static void EnsureMagnetPowerStrings()
{
    if (bMagnetPowerStringsInit) return;
    for (int i = 0; i <= 100; ++i)
    {
        snprintf(gMagnetPowerStrs[i], sizeof(gMagnetPowerStrs[i]), "%d", i);
        kMagnetPowerItems[i] = gMagnetPowerStrs[i];
    }
    bMagnetPowerStringsInit = true;
}

void OnCarMagnetChanged(int oldVal, int newVal, void* data)
{
    (void)oldVal;
    (void)data;
    bCarMagnetEnabled = (newVal != 0);
    if (!bCarMagnetEnabled && (gMagnetAttached || gMagnetCar != 0))
    {
        ReleaseMagnetTarget(false, 0, playerActor, 0ULL);
    }
    cfg->Bind("CarMagnetEnabled", bCarMagnetEnabled)->SetBool(bCarMagnetEnabled);
    cfg->Save();
}

void OnMagnetLaunchPowerChanged(int oldVal, int newVal, void* data)
{
    (void)oldVal;
    (void)data;
    EnsureMagnetPowerStrings();
    if (newVal >= 0 && newVal <= 100)
    {
        nMagnetLaunchPower = newVal;
        cfg->Bind("MagnetLaunchPower", nMagnetLaunchPower)->SetInt(nMagnetLaunchPower);
        cfg->Save();
    }
}

void OnDoorControlChanged(int oldVal, int newVal, void* data)
{
    bDoorControl = (newVal != 0);
    if (!bDoorControl && lockedPlayerCar != 0 && sautils &&
        sautils->ScriptCommand(&CMD_IS_CAR_DEFINED, lockedPlayerCar))
    {
        sautils->ScriptCommand(&CMD_SET_CAR_DOOR_STATUS, lockedPlayerCar, 1);
        lockedPlayerCar = 0;
    }
    cfg->Bind("DoorControl", bDoorControl)->SetBool(bDoorControl);
    cfg->Save();
}

void OnNoFlipChanged(int oldVal, int newVal, void* data)
{
    bNoFlipEnabled = (newVal != 0);
    cfg->Bind("NoFlip", bNoFlipEnabled)->SetBool(bNoFlipEnabled);
    cfg->Save();
}

void OnMorePedsChanged(int oldVal, int newVal, void* data)
{
    (void)oldVal;
    (void)data;
    bMorePedsEnabled = (newVal != 0);
    cfg->Bind("MorePedsEnabled", bMorePedsEnabled)->SetBool(bMorePedsEnabled);
    cfg->Save();
}

// ----------------------------------------------------
// Mod Initialization
// ----------------------------------------------------
extern "C" __attribute__((visibility("default"))) void OnModLoad()
{
    logger->SetTag("TotalMods");

    // Load configs
    bCarryEnabled      = cfg->GetBool("CarryEnabled", true);
    bCarryWithGuns     = cfg->GetBool("CarryWithGuns", false);
    bNoKnucklesEnabled = cfg->GetBool("NoKnuckles", true);
    nCarThrowForceIdx = cfg->GetInt("CarThrowForceIdx", 1);
    nPedThrowForceIdx = cfg->GetInt("PedThrowForceIdx", 1);
    nSuperPunchLevel  = cfg->GetInt("SuperPunchLevel", 5);
    nSpeedBoostLevel  = cfg->GetInt("SpeedBoostLevel", 1);
    bNoReloadEnabled  = cfg->GetBool("NoReload", true);
    bLandmineEnabled  = cfg->GetBool("Landmine", true);
    bSpeedMeter       = cfg->GetBool("SpeedMeter", true);
    bHeavyCarEnabled  = cfg->GetBool("HeavyCar", true);
    bCarMagnetEnabled = cfg->GetBool("CarMagnetEnabled", true);
    EnsureMagnetPowerStrings();
    nMagnetLaunchPower = cfg->GetInt("MagnetLaunchPower", 10);
    if (nMagnetLaunchPower < 0) nMagnetLaunchPower = 0;
    if (nMagnetLaunchPower > 100) nMagnetLaunchPower = 100;
    bDoorControl      = cfg->GetBool("DoorControl", true);
    bNoFlipEnabled    = cfg->GetBool("NoFlip", true);
    bMorePedsEnabled  = cfg->GetBool("MorePedsEnabled", true);

    if (nCarThrowForceIdx < 0 || nCarThrowForceIdx > 3) nCarThrowForceIdx = 1;
    if (nPedThrowForceIdx < 0 || nPedThrowForceIdx > 3) nPedThrowForceIdx = 1;
    if (nSuperPunchLevel < 0 || nSuperPunchLevel > 10) nSuperPunchLevel = 5;
    if (nSpeedBoostLevel < 0 || nSpeedBoostLevel > 2) nSpeedBoostLevel = 1;

    void* hGTASA = dlopen("libGTASA.so", RTLD_LAZY);
    if (hGTASA)
    {
        fnFindPlayerPed = (FindPlayerPed_t)dlsym(hGTASA, "_Z13FindPlayerPedi");
        fnGetPedRef     = (GetPedRef_t)dlsym(hGTASA, "_ZN6CPools9GetPedRefEP4CPed");
        fnGetVehicleRef = (GetVehicleRef_t)dlsym(hGTASA, "_ZN6CPools13GetVehicleRefEP8CVehicle");
        fnFindGroundZ   = (FindGroundZForCoord_t)dlsym(hGTASA, "_ZN6CWorld19FindGroundZForCoordEff");
        fnGetVehicle    = (GetVehicle_t)dlsym(hGTASA, "_ZN6CPools10GetVehicleEi");
        fnGetPed        = (GetPed_t)dlsym(hGTASA, "_ZN6CPools6GetPedEi");
        fnSetClumpAlpha  = (SetClumpAlpha_t)dlsym(hGTASA, "_ZN18CVisibilityPlugins13SetClumpAlphaEP7RpClumpi");
        fnGetPedRef      = (GetPedRef_t)dlsym(hGTASA, "_ZN6CPools9GetPedRefEP4CPed");
        fnVehIsDriver    = (VehIsPedMember_t)dlsym(hGTASA, "_ZNK8CVehicle8IsDriverEPK4CPed");
        fnVehIsPassenger    = (VehIsPedMember_t)dlsym(hGTASA, "_ZNK8CVehicle11IsPassengerEPK4CPed");
        fnFindPlayerVehicle = (FindPlayerVehicle_t)dlsym(hGTASA, "_Z17FindPlayerVehicleib");

        void* symApplyColPhys = dlsym(hGTASA, "_ZN9CPhysical14ApplyCollisionEPS_R9CColPointRfS3_");
        if (symApplyColPhys)
            aml->Hook(symApplyColPhys, (void*)Hook_ApplyCollisionPhys, (void**)&Orig_ApplyCollisionPhys);

        void* symApplySoftCol = dlsym(hGTASA, "_ZN9CPhysical18ApplySoftCollisionEPS_R9CColPointRfS3_");
        if (symApplySoftCol)
            aml->Hook(symApplySoftCol, (void*)Hook_ApplySoftCollision, (void**)&Orig_ApplySoftCollision);

        void* symApplyFricPhys = dlsym(hGTASA, "_ZN9CPhysical13ApplyFrictionEPS_fR9CColPoint");
        if (symApplyFricPhys)
            aml->Hook(symApplyFricPhys, (void*)Hook_ApplyFrictionPhys, (void**)&Orig_ApplyFrictionPhys);

        fnAttachEntityToEntity = (CPhysical_AttachEntityToEntity_t)dlsym(hGTASA, "_ZN9CPhysical20AttachEntityToEntityEP7CEntity7CVectorS2_");
        void* symDettachEntity = dlsym(hGTASA, "_ZN9CPhysical23DettachEntityFromEntityEfffb");
        if (symDettachEntity)
        {
            aml->Hook(symDettachEntity, (void*)Hook_DettachEntityFromEntity, (void**)&Orig_DettachEntityFromEntity);
            fnDettachEntityFromEntity = Orig_DettachEntityFromEntity ? Orig_DettachEntityFromEntity : (CPhysical_DettachEntityFromEntity_t)symDettachEntity;
        }

        pRsGlobal             = dlsym(hGTASA, "RsGlobal");
        fnScreenGetWidth      = (OS_ScreenDim_t)dlsym(hGTASA, "_Z17OS_ScreenGetWidthv");
        fnScreenGetHeight     = (OS_ScreenDim_t)dlsym(hGTASA, "_Z18OS_ScreenGetHeightv");
        fnAsciiToGxtChar      = (AsciiToGxtChar_t)dlsym(hGTASA, "_Z14AsciiToGxtCharPKcPt");
        if (!fnAsciiToGxtChar)
            fnAsciiToGxtChar  = (AsciiToGxtChar_t)dlsym(hGTASA, "_Z14AsciiToGxtCharPKcPs");

        fnDraw2DPolygon       = (Draw2DPolygon_t)dlsym(hGTASA, "_ZN9CSprite2d13Draw2DPolygonEffffffffRK5CRGBA");
        fnFontSetScale        = (CFont_SetScale_t)dlsym(hGTASA, "_ZN5CFont8SetScaleEf");
        fnFontSetColor        = (CFont_SetColor_t)dlsym(hGTASA, "_ZN5CFont8SetColorE5CRGBA");
        fnFontSetFontStyle    = (CFont_SetFontStyle_t)dlsym(hGTASA, "_ZN5CFont12SetFontStyleEh");
        fnFontSetOrientation  = (CFont_SetOrientation_t)dlsym(hGTASA, "_ZN5CFont14SetOrientationEh");
        fnFontSetEdge         = (CFont_SetEdge_t)dlsym(hGTASA, "_ZN5CFont7SetEdgeEa");
        fnFontSetDropColor    = (CFont_SetDropColor_t)dlsym(hGTASA, "_ZN5CFont12SetDropColorE5CRGBA");
        fnFontSetDropShadow   = (CFont_SetDropShadowPosition_t)dlsym(hGTASA, "_ZN5CFont21SetDropShadowPositionEa");
        fnFontSetProportional = (CFont_SetProportional_t)dlsym(hGTASA, "_ZN5CFont15SetProportionalEh");
        fnFontSetJustify      = (CFont_SetJustify_t)dlsym(hGTASA, "_ZN5CFont10SetJustifyEh");
        fnFontSetBackground   = (CFont_SetBackground_t)dlsym(hGTASA, "_ZN5CFont13SetBackgroundEhh");
        fnFontSetCentreSize   = (CFont_SetCentreSize_t)dlsym(hGTASA, "_ZN5CFont13SetCentreSizeEf");
        fnFontPrintString     = (CFont_PrintString_t)dlsym(hGTASA, "_ZN5CFont11PrintStringEffPt");
        if (!fnFontPrintString)
            fnFontPrintString = (CFont_PrintString_t)dlsym(hGTASA, "_ZN5CFont11PrintStringEffPs");
        fnFontRenderBuffer    = (CFont_RenderFontBuffer_t)dlsym(hGTASA, "_ZN5CFont16RenderFontBufferEv");

        fnClearWeapon         = (ClearWeapon_t)dlsym(hGTASA, "_ZN4CPed11ClearWeaponE11eWeaponType");

        void* symGiveWeapon   = dlsym(hGTASA, "_ZN4CPed10GiveWeaponE11eWeaponTypejb");
        if (symGiveWeapon)
        {
            aml->Hook(symGiveWeapon, (void*)Hook_GiveWeapon, (void**)&Orig_GiveWeapon);
        }

        void* symCanPickUp    = dlsym(hGTASA, "_ZN8CPickups41PlayerCanPickUpThisWeaponTypeAtThisMomentE11eWeaponType");
        if (symCanPickUp)
        {
            aml->Hook(symCanPickUp, (void*)Hook_CanPickUpWeapon, (void**)&Orig_CanPickUpWeapon);
        }

        void* symGenPickup    = dlsym(hGTASA, "_ZN8CPickups14GenerateNewOneE7CVectorjhjjbPc");
        if (symGenPickup)
        {
            aml->Hook(symGenPickup, (void*)Hook_GenerateNewPickup, (void**)&Orig_GenerateNewPickup);
        }

        fnIsTargetingActive   = (IsTargetingActive_t)dlsym(hGTASA, "_ZN7CCamera17IsTargetingActiveEv");

        void* symLockOnTarget = dlsym(hGTASA, "_ZN4CPed21SetWeaponLockOnTargetEP7CEntity");
        if (symLockOnTarget)
        {
            aml->Hook(symLockOnTarget, (void*)Hook_SetWeaponLockOnTarget, (void**)&Orig_SetWeaponLockOnTarget);
        }

        fnCalcScreenCoors = (CalcScreenCoors_t)dlsym(hGTASA, "_Z15CalcScreenCoorsRK7CVectorPS_PfS3_");

        fnClearCrossHairImm  = (ClearCrossHairImm_t)dlsym(hGTASA, "_ZN14CWeaponEffects25ClearCrossHairImmediatelyEi");
        fnClearAllCrosshairs = (ClearAllCrosshairs_t)dlsym(hGTASA, "_ZN14CWeaponEffects18ClearAllCrosshairsEv");

        void* symCanTarget = dlsym(hGTASA, "_ZN10CPlayerPed28PedCanBeTargettedVehicleWiseEP4CPed");
        if (symCanTarget)
        {
            aml->Hook(symCanTarget, (void*)Hook_PedCanBeTargetted, (void**)&Orig_PedCanBeTargetted);
        }

        void* symFindPedAttack = dlsym(hGTASA, "_ZN10CPlayerPed15FindPedToAttackEv");
        if (symFindPedAttack)
        {
            aml->Hook(symFindPedAttack, (void*)Hook_FindPedToAttack, (void**)&Orig_FindPedToAttack);
        }

        void* symMarkTarget = dlsym(hGTASA, "_ZN14CWeaponEffects10MarkTargetEi7CVectorhhhhfh");
        if (symMarkTarget)
        {
            aml->Hook(symMarkTarget, (void*)Hook_MarkTarget, (void**)&Orig_MarkTarget);
        }

        void* symRender2d     = dlsym(hGTASA, "_Z13Render2dStuffv");
        if (symRender2d)
        {
            aml->Hook(symRender2d, (void*)Hook_Render2dStuff, (void**)&Orig_Render2dStuff);
            bRender2dHooked = true;
        }

        // Integrated Custom Radio + Mission Audio Isolation Hooks
        pAudioEngine                = dlsym(hGTASA, "AudioEngine");
        pAEAudioHardware            = dlsym(hGTASA, "AEAudioHardware");
        pRadioTrackManager          = dlsym(hGTASA, "AERadioTrackManager");
        fnEngineIsRadioOn           = (RadioBoolFn_t)dlsym(hGTASA, "_ZN12CAudioEngine9IsRadioOnEv");
        fnEngineIsVehRadioActive    = (RadioBoolFn_t)dlsym(hGTASA, "_ZN12CAudioEngine20IsVehicleRadioActiveEv");
        fnEngineGetStationID        = (RadioGetIdFn_t)dlsym(hGTASA, "_ZN12CAudioEngine24GetCurrentRadioStationIDEv");
        fnEngineIsCutsceneActive    = (CutsceneBoolFn_t)dlsym(hGTASA, "_ZN12CAudioEngine21IsCutsceneTrackActiveEv");
        fnEngineIsMissionVOFinished = (IsMissionAudioFinished_t)dlsym(hGTASA, "_ZN12CAudioEngine28IsMissionAudioSampleFinishedEh");
        fnSetStreamFader            = (SetStreamFader_t)dlsym(hGTASA, "_ZN12CAudioEngine27SetStreamFaderScalingFactorEf");
        fnSetMusicFader             = (SetStreamFader_t)dlsym(hGTASA, "_ZN12CAudioEngine26SetMusicFaderScalingFactorEf");
        fnHwSetStreamFader          = (SetStreamFader_t)dlsym(hGTASA, "_ZN16CAEAudioHardware27SetStreamFaderScalingFactorEf");
        fnHwSetMusicFader           = (SetStreamFader_t)dlsym(hGTASA, "_ZN16CAEAudioHardware26SetMusicFaderScalingFactorEf");

        fnIsRadioOn                 = (RadioBoolFn_t)dlsym(hGTASA, "_ZN20CAERadioTrackManager9IsRadioOnEv");
        fnIsVehicleRadioActive      = (RadioBoolFn_t)dlsym(hGTASA, "_ZN20CAERadioTrackManager20IsVehicleRadioActiveEv");
        fnGetCurrentRadioStationID  = (RadioGetIdFn_t)dlsym(hGTASA, "_ZN20CAERadioTrackManager24GetCurrentRadioStationIDEv");

        void* symStart1  = dlsym(hGTASA, "_ZN20CAERadioTrackManager10StartRadioEaafh");
        void* symStart2  = dlsym(hGTASA, "_ZN20CAERadioTrackManager10StartRadioEP21tVehicleAudioSettings");
        void* symStop    = dlsym(hGTASA, "_ZN20CAERadioTrackManager9StopRadioEP21tVehicleAudioSettingsh");
        void* symRetune  = dlsym(hGTASA, "_ZN20CAERadioTrackManager11RetuneRadioEa");
        void* symService = dlsym(hGTASA, "_ZN20CAERadioTrackManager7ServiceEi");
        void* symUpdVol  = dlsym(hGTASA, "_ZN20CAERadioTrackManager18UpdateRadioVolumesEv");

        if (symStart1)  aml->Hook(symStart1,  (void*)Hook_RadioStart1,        (void**)&Orig_RadioStart1);
        if (symStart2)  aml->Hook(symStart2,  (void*)Hook_RadioStart2,        (void**)&Orig_RadioStart2);
        if (symStop)    aml->Hook(symStop,    (void*)Hook_RadioStop,          (void**)&Orig_RadioStop);
        if (symRetune)  aml->Hook(symRetune,  (void*)Hook_RadioRetune,        (void**)&Orig_RadioRetune);
        if (symService) aml->Hook(symService, (void*)Hook_RadioService,       (void**)&Orig_RadioService);
        if (symUpdVol)  aml->Hook(symUpdVol,  (void*)Hook_UpdateRadioVolumes, (void**)&Orig_UpdateRadioVolumes);

        void* symPreloadVO = dlsym(hGTASA, "_ZN20CAEScriptAudioEntity19PreloadMissionAudioEhi");
        void* symPlayVO    = dlsym(hGTASA, "_ZN20CAEScriptAudioEntity22PlayLoadedMissionAudioEh");
        void* symClearVO   = dlsym(hGTASA, "_ZN20CAEScriptAudioEntity17ClearMissionAudioEh");

        if (symPreloadVO) aml->Hook(symPreloadVO, (void*)Hook_PreloadMissionAudio, (void**)&Orig_PreloadMissionAudio);
        if (symPlayVO)    aml->Hook(symPlayVO,    (void*)Hook_PlayMissionAudio,    (void**)&Orig_PlayMissionAudio);
        if (symClearVO)   aml->Hook(symClearVO,   (void*)Hook_ClearMissionAudio,   (void**)&Orig_ClearMissionAudio);

        void* symCutStart = dlsym(hGTASA, "_ZN23CAECutsceneTrackManager18StartTrackPlaybackEv");
        void* symCutStop  = dlsym(hGTASA, "_ZN23CAECutsceneTrackManager17StopCutsceneTrackEv");

        if (symCutStart) aml->Hook(symCutStart, (void*)Hook_CutsceneStart, (void**)&Orig_CutsceneStart);
        if (symCutStop)  aml->Hook(symCutStop,  (void*)Hook_CutsceneStop,  (void**)&Orig_CutsceneStop);

        pGameTimeMs = (uint32_t*)dlsym(hGTASA, "_ZN6CTimer22m_snTimeInMillisecondsE");
        pUserPause  = (bool*)dlsym(hGTASA, "_ZN6CTimer11m_UserPauseE");
        pCodePause  = (bool*)dlsym(hGTASA, "_ZN6CTimer11m_CodePauseE");

        void* symHwPause  = dlsym(hGTASA, "_ZN16CAEAudioHardware14PauseAllSoundsEv");
        void* symHwResume = dlsym(hGTASA, "_ZN16CAEAudioHardware15ResumeAllSoundsEv");
        if (symHwPause)  aml->Hook(symHwPause,  (void*)Hook_HwPauseAllSounds,  (void**)&Orig_HwPauseAllSounds);
        if (symHwResume) aml->Hook(symHwResume, (void*)Hook_HwResumeAllSounds, (void**)&Orig_HwResumeAllSounds);

        pPedDensityMultiplier = (float*)dlsym(hGTASA, "_ZN11CPopulation20PedDensityMultiplierE");
        pMaxPedsInUse         = (int*)dlsym(hGTASA, "_ZN11CPopulation20MaxNumberOfPedsInUseE");
        pTotalPeds            = (int*)dlsym(hGTASA, "_ZN11CPopulation14ms_nTotalPedsE");
        fnManageAllPopulation = (PopVoidFn_t)dlsym(hGTASA, "_ZN11CPopulation19ManageAllPopulationEv");
        fnAddToPopulation     = (PopAddToPopulation_t)dlsym(hGTASA, "_ZN11CPopulation15AddToPopulationEffff");
        pFireManager          = dlsym(hGTASA, "gFireManager");
        fnExtinguishPoint     = (ExtinguishPoint_t)dlsym(hGTASA, "_ZN12CFireManager15ExtinguishPointE7CVectorf");
        void* symFightHitCar  = dlsym(hGTASA, "_ZN16CTaskSimpleFight11FightHitCarEP4CPedP8CVehicleR7CVectorS5_sh");
        if (symFightHitCar)
            aml->Hook(symFightHitCar, (void*)Hook_FightHitCar, (void**)&Orig_FightHitCar);

    }

    bCustomRadioEnabled    = cfg->GetBool("CustomRadioEnabled", true);
    bCustomRadioShuffle    = cfg->GetBool("CustomRadioShuffle", true);
    bCustomRadioPauseOnVO  = cfg->GetBool("CustomRadioPauseOnVO", false);
    nCustomRadioVolIdx     = cfg->GetInt("CustomRadioVolIdx", 5);
    if (nCustomRadioVolIdx < 0 || nCustomRadioVolIdx > 5) nCustomRadioVolIdx = 4;
    ScanAllStationFolders();
    gTotalRadioPlayer.Start();

    sautils = (ISAUtils*)GetInterface("SAUtils");
    if (sautils)
    {
        // Tab 1: Carry & Combat (8 items max)
        eTypeOfSettings carryCombatTab = sautils->AddSettingsTab("Carry & Combat");
        sautils->AddClickableItem(carryCombatTab, "Super Carry Mod", bCarryEnabled ? 1 : 0, 0, 1, kYesNoItems, OnCarryToggle);
        sautils->AddClickableItem(carryCombatTab, "Carry With Guns", bCarryWithGuns ? 1 : 0, 0, 1, kCarryGunModeItems, OnCarryWithGunsChanged);
        sautils->AddClickableItem(carryCombatTab, "Carry: Car Throw Force", nCarThrowForceIdx, 0, 3, kCarThrowForceItems, OnCarThrowForceChanged);
        sautils->AddClickableItem(carryCombatTab, "Carry: Ped Throw Force", nPedThrowForceIdx, 0, 3, kPedThrowForceItems, OnPedThrowForceChanged);
        sautils->AddClickableItem(carryCombatTab, "Block Brass Knuckles", bNoKnucklesEnabled ? 1 : 0, 0, 1, kYesNoItems, OnNoKnucklesChanged);
        sautils->AddClickableItem(carryCombatTab, "Super Punch Power", nSuperPunchLevel, 0, 10, kPunchLevelItems, OnSuperPunchChanged);
        sautils->AddClickableItem(carryCombatTab, "No Reload & Inf Ammo", bNoReloadEnabled ? 1 : 0, 0, 1, kYesNoItems, OnNoReloadChanged);
        sautils->AddClickableItem(carryCombatTab, "Landmine (L1 + Down)", bLandmineEnabled ? 1 : 0, 0, 1, kYesNoItems, OnLandmineChanged);

        // Tab 2: Vehicle Mods (5 items)
        eTypeOfSettings vehicleTab = sautils->AddSettingsTab("Vehicle Mods");
        sautils->AddClickableItem(vehicleTab, "Speed Boost (L1)", nSpeedBoostLevel, 0, 2, kBoostLevelItems, OnSpeedBoostChanged);
        sautils->AddClickableItem(vehicleTab, "Car Armor & Stay on Bike", bSpeedMeter ? 1 : 0, 0, 1, kYesNoItems, OnSpeedMeterChanged);
        sautils->AddClickableItem(vehicleTab, "Heavy Car", bHeavyCarEnabled ? 1 : 0, 0, 1, kYesNoItems, OnHeavyCarChanged);
        sautils->AddClickableItem(vehicleTab, "Auto Door Lock (Enter/Exit)", bDoorControl ? 1 : 0, 0, 1, kYesNoItems, OnDoorControlChanged);
        sautils->AddClickableItem(vehicleTab, "Auto No-Flip Car", bNoFlipEnabled ? 1 : 0, 0, 1, kYesNoItems, OnNoFlipChanged);
        sautils->AddClickableItem(vehicleTab, "Car Magnet (Any Car)", bCarMagnetEnabled ? 1 : 0, 0, 1, kYesNoItems, OnCarMagnetChanged);
        EnsureMagnetPowerStrings();
        sautils->AddClickableItem(vehicleTab, "Magnet Launch Power", nMagnetLaunchPower, 0, 100, kMagnetPowerItems, OnMagnetLaunchPowerChanged);
        sautils->AddClickableItem(vehicleTab, "More Peds & Spawn Fix", bMorePedsEnabled ? 1 : 0, 0, 1, kYesNoItems, OnMorePedsChanged);

        // Tab 3: Music Mod (5 items)
        eTypeOfSettings musicTab = sautils->AddSettingsTab("Music Mod");
        sautils->AddClickableItem(musicTab, "Custom Radio Stations", bCustomRadioEnabled ? 1 : 0, 0, 1, kYesNoItems, OnMusicModEnabledChanged);
        sautils->AddClickableItem(musicTab, "Radio Volume", nCustomRadioVolIdx, 0, 5, kRadioVolItems, OnMusicVolChanged);
        sautils->AddClickableItem(musicTab, "Shuffle Tracks", bCustomRadioShuffle ? 1 : 0, 0, 1, kYesNoItems, OnMusicShuffleChanged);
        sautils->AddClickableItem(musicTab, "Pause on Mission VO", bCustomRadioPauseOnVO ? 1 : 0, 0, 1, kYesNoItems, OnMusicPauseVOChanged);
        sautils->AddClickableItem(musicTab, "Rescan Music Folders", 0, 0, 1, kRescanItems, OnMusicRescanClicked);

        sautils->AddPlayerUpdateListener(OnPlayerUpdate, true);
        sautils->AddOnRenderListener(ROfType_Vehicle, OnRenderVehicle);
        if (!bRender2dHooked) sautils->AddOnRenderListener(ROfType_Hud, OnRenderHud);
    }
}
