// Multiplayer is compiled out of the macOS build (RakNet 3.401 is only available as an MSVC x86 .lib).
// These are the symbols the single-player code still references; every one is a no-op / "not networked".
#include "sgp.h"
#include "connect.h"
#include "fresh_header.h"

bool allowlaptop;
bool auto_retry;
UINT8 cAllowMercEquipment;
FLOAT cDamageMultiplier;
UINT8 cDisableMorale;
UINT8 cDisableSpectatorMode;
UINT8 cGameType;
int  client_downloading[4];
int	client_edges[5];
char client_names[4][30];
int CLIENT_NUM;
int  client_progress[4];
int  client_ready[4];
int	client_teams[4];
UINT8 cMaxClients;
UINT8 cMaxMercs;
UINT8 cWeaponReadyBonus;
BOOLEAN		fClientReceivedAllFiles;
UINT8 gCivEnabled;
UINT8 gCreatureEnabled;
UINT8 gEnemyEnabled;
bool getReal;
int giNumTries;
UINT8 gMaxEnemiesEnabled;
UINT8 gMilitiaEnabled;
player_stats gMPPlayerStats[5];
UINT8 gRandomMercs;
UINT8 gRandomStartingEdge;
bool is_client;
bool is_connected;
bool is_connecting;
bool is_game_started;
bool is_host;
bool is_networked;
bool is_server;
bool isOwnTeamWipedOut;
UINT8 netbTeam;
int numreadyteams;
int readyteamreg[10];
bool recieved_settings;
bool recieved_transfer_settings;
INT16 serverSyncClientsDirectory;
CHAR16 TeamNameStrings[8][30];

bool can_edgechange() { return false; }
bool can_teamchange() { return false; }
BOOLEAN check_status (void) { return 0; }
void client_disconnect (void) { }
void client_packet ( void ) { }
void end_interrupt ( BOOLEAN fMarkInterruptOccurred ) { }
void game_over( void ) { }
void grid_display ( void) { }
void intAI (SOLDIERTYPE *pSoldier ) { }
void kick_player (void) { }
void NetworkAutoStart() { }
UINT8 numenemyLAN( UINT8 ubSectorX, UINT8 ubSectorY ) { return 0; }
void OpenChatMsgBox(void) { }
void overide_turn (void) { }
void reapplySETTINGS() { }
void send_AI( SOLDIERCREATE_STRUCT *pCreateStruct ) { }
void send_bullet(  BULLET * pBullet, UINT16 usHandItem) { }
void send_changestate (EV_S_CHANGESTATE * SChangeState) { }
void send_death( SOLDIERTYPE *pSoldier) { }
void send_detonate_explosive (UINT32 uiWorldIndex, SoldierID ubID) { }
void send_dir ( SOLDIERTYPE *pSoldier, UINT16 usDesiredDirection ) { }
void send_disarm_explosive(UINT32 sGridNo, UINT32 uiWorldIndex, SoldierID ubID) { }
void send_dismiss( UINT16 ubCurrentSoldierID) { }
void send_donegui ( UINT8 ubResult ) { }
void send_door ( SOLDIERTYPE *pSoldier, INT32 sGridNo, BOOLEAN fNoAnimations ) { }
void send_edgechange( int newedge ) { }
void send_EndTurn( UINT8 ubNextTeam ) { }
void send_explosivedamage( SoldierID ubPerson, SoldierID ubOwner, INT32 sBombGridNo, INT16 sWoundAmt, INT16 sBreathAmt, UINT32 uiDist, UINT16 usItem, INT16 sSubsequent ) { }
void send_fire( SOLDIERTYPE *pSoldier, INT32 sTargetGridNo ) { }
void send_fireweapon ( EV_S_FIREWEAPON * SFireWeapon) { }
void send_gasdamage( SOLDIERTYPE * pSoldier, UINT16 usExplosiveClassID, INT16 sSubsequent, BOOLEAN fRecompileMovementCosts, INT16 sWoundAmt, INT16 sBreathAmt, SoldierID ubOwner ) { }
void send_grenade_result (float xPos, float yPos, float zPos, INT32 sGridNo, SoldierID ubOwnerID, INT32 iRealObjectID, bool bIsDud) { }
void send_grenade (OBJECTTYPE *pGameObj, float dLifeLength, float xPos, float yPos, float zPos, float xForce, float yForce, float zForce, UINT32 sTargetGridNo, SoldierID ubOwner, UINT8 ubActionCode, UINT32 uiActionData, INT32 iRealObjectID, bool bIsThrownGrenade) { }
void send_gui_dir(SOLDIERTYPE *pSoldier, UINT16	usNewDirection) { }
void send_gui_pos(SOLDIERTYPE *pSoldier,  FLOAT dNewXPos, FLOAT dNewYPos) { }
void send_heal (SOLDIERTYPE *pSoldier ) { }
void send_hire( SoldierID iNewIndex, UINT8 ubCurrentSoldier, INT16 iTotalContractLength, BOOLEAN fCopyProfileItemsOver) { }
void send_hit(  EV_S_WEAPONHIT *SWeaponHit  ) { }
void send_hitstruct(EV_S_STRUCTUREHIT	*	SStructureHit) { }
void send_hitwindow(EV_S_WINDOWHIT * SWindowHit) { }
void send_interrupt(SOLDIERTYPE *pSoldier) { }
void send_loaded (void) { }
void send_mapchange() { }
void send_miss(EV_S_MISS * SMiss) { }
void send_newsmokeeffect(INT32 sGridNo, UINT16 usItem, INT8 bLevel, SoldierID ubOwner, INT32 iSmokeEffectID) { }
void send_path (  SOLDIERTYPE *pSoldier, INT32 sDestGridNo, UINT16 usMovementAnim, BOOLEAN fFromUI, BOOLEAN fForceRestartAnim  ) { }
void send_plant_explosive ( SoldierID ubID,UINT16 usItem,UINT8 ubItemStatus,UINT16 usFlags, UINT32 sGridNo,UINT8 ubLevel, UINT32 uiWorldIndex) { }
void send_spreadeffect ( INT32 sGridNo, UINT8 ubRadius, UINT16 usItem, SoldierID ubOwner, BOOLEAN fSubsequent, INT8 bLevel, INT32 iSmokeEffectID ) { }
void send_stance ( SOLDIERTYPE *pSoldier, UINT8 ubDesiredStance ) { }
void send_stop (EV_S_STOP_MERC *SStopMerc) { }
void send_teamchange( int newteam ) { }
void sendRT (void) { }
void server_disconnect (void) { }
void server_packet ( void ) { }
void start_battle ( void ) { }
void startCombat(UINT8 ubStartingTeam) { }
void teamwiped (void) { }
void UpdateSoldierToNetwork ( SOLDIERTYPE *pSoldier ) { }
