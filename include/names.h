// names.h -- names of ours for numbers that the source uses in more than one file. The debug info has names for the values of its enums (types.h) only

#ifndef HH_NAMES_H
#define HH_NAMES_H

// SD_Call (sound/ee/sd_main.c): the codes that the C code uses. Bits 16 to 23 are the number of values, bits 8 to 11 the part of the sound system.
// Each one's meaning is the function that the part's own `switch` calls for it (SE_Branch, Voice_Branch, Mms_Branch, File_Branch). The actors' scripts have more
#define SD_SE_OFF 0x10101                 // the sound's number
#define SD_SE_FIXON 0x10103               // the sound's number: as loud everywhere
#define SD_SE_FIXON_EX 0x40104            // ... with volume, side and pitch
#define SD_FOOTSTEP 0x10107               // kind of ground << 8 | whose step
#define SD_VOICE_ON 0x10301               // the text to speak
#define SD_VOICE_OFF 0x00302
#define SD_BBS_ON 0x00406                 // the message board's music
#define SD_BBS_OFF 0x00407
#define SD_ASE_READ 0x00501               // the sounds of the actor who calls
#define SD_ASE_RELEASE 0x00502

// Places for banks of sounds, SD_WORK.spu_bank_adrs. The actors' banks have 0 to 13. Read_SysData puts jse.sbk into 14 and zse.sbk into 15, Change_Zone a .qbk into 16
#define BANK_JSE 14                       // the sounds that are always there
#define BANK_ZSE 15                       // those of the zone
#define BANK_SEQ 16                       // the instruments of the music from notes

// The recordings in the main memory: SD_Mms_Init reads the common ones, File_Read2 those of a zone behind them
#define MMS_ADRS 0x1240000
#define MMS_COMMON_SECT 774               // sectors
#define MMS_ZONE_SECT 250
#define MMS_ZONE_ADRS (MMS_ADRS + MMS_COMMON_SECT * 2048)

// Emo_PauseOn, Emo_PauseOff: why the music of the zone stops, bits of EMO_WORK.pause_flag
#define EMO_PAUSE_FREEZE 0                // the world stands still (Emo_VTask)
#define EMO_PAUSE_BBS 1                   // the message board is open (Emo_VTask)
#define EMO_PAUSE_SEQ 2                   // another piece is playing (Seq_Play)
#define EMO_PAUSE_ZONE 3                  // the zone changes (Change_Zone)
#define EMO_PAUSE_JINGLE 4                // a jingle is playing (SD_JinglePlay)

// The actors' scripts (src/act_func.c). ACTOR_TASK.mode: the names stand in the texts of actor_debug (src/game.c)
#define AT_MODE_NONE 0
#define AT_MODE_RUNNING 1
#define AT_MODE_SLEEP 2                   // waits for the message ACTOR_TASK.wakeup
#define AT_MODE_END 3
#define AT_MODE_TIMER 4

// Ours, from here to the end of the group, after what the instructions of the scripts do with them (act_func.c, actor.c)
#define VAR_INT 0                         // VAR.type
#define VAR_FLOAT 1
#define VAR_STRING 2                      // the number of a text of the script
#define VAR_ACTOR 3                       // a pointer
#define ACTOR_MAX 4096                    // the numbers of actors, ACTOR.id. This name stands in the texts of two asserts (actor.c)
#define ACTOR_ID_NONE (-1)                // ACTOR.id, and what a script writes for an actor
#define ACTOR_ID_SYSTEM (-2)              // sends MSG_START
#define ACTOR_ID_ALL (-3)
#define ACTOR_ID_SELF (-4)
#define ACTOR_ID_PARENT (-5)
#define ACTOR_NO_CAMERA 50                // actors of the system: where the camera is, and where it looks (act_func.c, game.c)
#define ACTOR_NO_CAMERA_TARGET 51
#define ACTOR_MAGIC 0x4143544F            // "ACTO", in ACTOR.magic_id as long as the actor exists

#define GAME_LEAVES_OFF 0x1               // GAME_WORK.flg. Where nothing in the program sets a bit, a script does it (act_set_data). MegaDemo ends
#define GAME_SLEEP 0x2                    // the player goes to bed: act_sleep, game
#define GAME_SLEEP_OFF 0x4                // the lights of SleepEffect go (omake.c)
#define GAME_PLAYER_ACT 0x8               // a scene is on: act_player_act
#define GAME_ROOM 0x10                    // the player looks into a room
#define GAME_SHOW 0x20                    // the map, the trophies or something about a feeling is on: kkStartMap, kkStartCollection, kkSetEmo*
#define GAME_DIALOG 0x80                  // the player chooses a text: act_menu_dialog
#define GAME_CAMERA_FREE 0x100            // the camera doesn't follow the player: SetCameraPos
#define GAME_PAD_OFF 0x200
#define GAME_SHOW_RANGE 0x400             // for programmers: DispRange (omake.c)
#define GAME_RUNNING 0x1000               // the actors are there: DeadEffect (omake.c) ends
#define GAME_DIED 0x2000                  // it isn't the first life. Only scripts can read it
#define GAME_WORLD_RUNS 0x4000            // act_freeze_world takes it away
#define GAME_MESSAGE 0x8000               // a message is on the screen: DispFont
#define GAME_BBS 0x40000                  // the message board is wanted: game, Emo_VTask
#define GAME_MENU 0x80000                 // the menu is wanted
#define GAME_AREA_ACT 0x1000000           // an area's actor plays a scene (act_player_act): read_area waits
#define GAME_READING_AREA 0x2000000       // read_area is at work
#define GAME_SAVED 0x4000000              // the memory card has a saved game
#define GAME_ITEMS_FULL 0x10000000        // there was no room for an item
#define GAME_OVER 0x40000000              // the end of the demo

#define MSG_START 1                       // ACTOR_MESSAGE.content. 0 to 23 are the hours of the day, too (game). This one starts a script
#define MSG_AREA_READ 26                  // to an area's actors, and to all when all are there (load.c)
#define MSG_AREA_CHANGE 27                // to all, before the next area is read
#define MSG_SQUARE_FREE 29                // the square button, and nothing stands in its way. guess: a script opens the menu then
#define MSG_APD_READ 30                   // the actor's pictures are there
#define MSG_TALK_SHOWN 31                 // all letters of what it says are there
#define MSG_SLEEP 104                     // to the system's actor: the player goes to sleep
#define MSG_ITEM_CANCELED 32              // the player has left the menu without an item. The game's own text there is "cancel item"
#define MSG_CIRCLE 100                    // the player presses a button beside the actor (SetPlayerEvent)
#define MSG_SQUARE 101
#define MSG_CROSS 108
#define MSG_TRIANGLE 109
#define MSG_PLAYER_NEAR 112               // the player comes into the actor's range (SetPlayerEvent)
#define MSG_PLAYER_GONE 113
#define MSG_ITEM_OFFERED 114              // ACTOR.item_no is the number of the place (item.c)
#define MSG_ITEM_DROPPED 118
#define MSG_ITEM_TAKEN 122                // to the player: an actor has taken the item
#define POST_FULL 0x1                     // POST.flg: there is a message
#define ITEM_NONE (-1)                    // ITEM_SLOT.no: the place is empty
#define KJ_FEELING 0x20001                // KJ_Call: which feeling, and by how much it changes
#define TASK_MODE_KILL 9999               // TASK.mode: the last call of a task, which frees what it has
#define TASK_MODE_DONE 999                // ... and one that has read what it should: load_chr_def, read_act. title() and game() wait for it

#define SYSTEM_READY 0x1                  // SYSTEM_DATA.flg: the first picture has begun
#define SYSTEM_RESET 0x2                  // main() ends the demo
#define SYSTEM_SCREEN_CHECK 0x4           // guess: ScreenCheck is wanted

#define TEXT_NEW_ROW 0                    // TEXT.mode
#define TEXT_WRITE 1
#define TEXT_SHOWN 2
#define TEXT_FADE 3
#define TEXT_END 4

// GAME_WORK.clock goes on by one with each picture. guess: with 60 pictures in a second a minute of the game is half a second, and a day 12 minutes
#define CLOCK_MINUTE 30
#define CLOCK_HOUR (60 * CLOCK_MINUTE)
#define CLOCK_DAY (24 * CLOCK_HOUR)
#define AREA_SIZE 4096                    // the field consists of square areas, 12 in a row
#define AREA_COLUMNS 12

#define APD_LOOP 0x1                      // APD_WORK.flg
#define APD_END 0x2                       // the animation has come to its end
#define APD_MIRROR 0x4                    // left and right change places
#define APD_TEX_SENT 0x8                  // its texture is in the GS's memory already, with the registers of KKBMP_INFO.packet
#define APD_NO_SHADOW 0x10
#define APD_PAUSED 0x20                   // kkMain doesn't go on with the animation (screen_pause sets it)
#define APD_HIDDEN 0x40
#define APD_IN_FRONT 0x80                 // nothing hides it: kkApdMakePacketNormal draws it without a test of the depth (DrownAction)
#define APD_ON_GROUND 0x100               // the height comes from the field
#define APD_SCREEN 0x200                  // a place on the screen, and not in the field
#define APD_WINDOW 0x400                  // a picture of kkApdMakePacketWindow
#define APD_NO_FOG 0x800                  // kkApdMakePacketNormal leaves out the fog
#define APD_FROZEN 0x1000
#define APD_NOT_SORTED 0x4000             // it doesn't come into the list of what is drawn
#define APD_NO_DEPTH 0x20000              // it doesn't write its depth, so it hides nothing that is drawn after it
#define APD_LIGHT 0x40000                 // the light of a lamp: kkDrawPointLight
#define APD_WALLS 0x80000                 // the lines of its atari_table stand in the way: kkAtari
#define APD_SPECIAL 0x200000              // only kkDispSpecialAnim draws it
#define APD_SHADOW_AT_FEET 0x400000       // the shadow lies at the actor's own height, not on the ground
#define APD_PARTICLE 0x800000             // flg of what is in apdw_buff: it is a particle, which has flg and z at the same places as APD_WORK
#define APD_SEA 0x1000000                 // ... or a row of the sea (KK_APD_LINE)
#define APD_PARTS_SET 0x2000000           // APD_WORK.part is up to date: kkSetApdPart
#define APD_ONLY_SHADOW 0x4000000         // kkApdMakePacketSOnly
#define APD_RAIN 0x8000000                // ... or a row of rain (KK_APD_LINE)

#define HEALTH_SWIMS 5                    // P_CONDITION.health: the player is in the water

#define ACTOR_DELETE 0x1                  // ACTOR.flg: npc_action removes the actor
#define ACTOR_ITEM 0x2                    // the player can pick it up
#define ACTOR_READING 0x4                 // its pictures come from the disc just now
#define ACTOR_CHILD 0x8                   // made by the script of another one
#define ACTOR_HIDDEN 0x10                 // kkMain doesn't draw it
#define ACTOR_MOVING 0x20
#define ACTOR_SHOWN 0x40                  // it is near enough to be drawn (disp_w, disp_h): kkMain
#define ACTOR_IN_RANGE 0x80               // the player stands beside it: SetPlayerEvent
#define ACTOR_TALKING 0x100
#define ACTOR_NEVER_FREEZES 0x200         // act_freeze_world leaves it alone
#define ACTOR_TAKES_ITEM 0x800            // guess: it waits for an item (SendItemInRange)
#define ACTOR_TEX_IN_MEMORY 0x2000        // ReadWorldActorApd has read its texture; kkCheckGodAppear asks, too
#define ACTOR_FROZEN 0x8000
#define ACTOR_ICONS 0x70000               // three signs that appear when the player is near: kkExecActRange

// The scripts' global variables that the program reads or sets: GetGV, SetGV. Our names
#define GV_BED_ACTOR 0                    // DoBedMenu: the bed
#define GV_ITEM_CHOSEN 1                  // what the player has chosen in the menu, or -1
#define GV_ITEM_PLACE 2                   // the place where it was
#define GV_RESTART 3                      // guess: 1 when all actors have been read again
#define GV_ITEM_DROPPED 4
#define GV_TROPHY 5                       // the trophy that was chosen last
#define GV_BED 6                          // DoBedMenu: the bed's place in the menu. game() kills the player when it is 7
#define GV_ITEM_NO_ROOM 7                 // act_set_item: the item for which there was no room

// The camera and what is on the screen (disp/). Our names; the functions in brackets set the value. KK_VIEW.mode, and behind it KK_VIEW.flg
#define VIEW_PLAYER 0                     // KK_VIEW.mode: the camera follows the player, and the world goes on
#define VIEW_DEMO_START 1                 // a feeling that the player gets is shown (kkSetEmoDemo)
#define VIEW_DEMO_OPEN 2
#define VIEW_DEMO 3
#define VIEW_DEMO_GET 4                   // the thing that belongs to it appears above the player
#define VIEW_DEMO_CLOSE 5
#define VIEW_FLAVOR_START 6               // the player shows how something tastes (kkSetFlavorDemo)
#define VIEW_FLAVOR 7
#define VIEW_FLAVOR_CLOSE 8
#define VIEW_MENU_START 9                 // the menu with the items (kkInitMenu)
#define VIEW_MENU_OPEN 10
#define VIEW_MENU 11
#define VIEW_MENU_CLOSE 12
#define VIEW_DIALOG_START 13              // the player chooses a text (GAME_DIALOG)
#define VIEW_DIALOG 14
#define VIEW_MASK_OPEN 15                 // the picture is covered with a colour (kkEffectOn 17, EFFECT_MASK)
#define VIEW_MASK_CLOSE 16
#define VIEW_ZOOM_OPEN 17                 // the camera goes to another place and back (kkEffectOn 18, EFFECT_ZOOM)
#define VIEW_ZOOM_DAWN 18
#define VIEW_ZOOM_DUSK 19
#define VIEW_ZOOM_CLOSE 20
#define VIEW_BBS_START 21                 // the message board (kkInitBBS)
#define VIEW_GODS_START 22                // the collection of gods, which uses the board's code (kkStartCollection)
#define VIEW_BBS 23
#define VIEW_BBS_CLOSE 24
#define VIEW_USE_START 25                 // the player uses a feeling's thing (kkSetEmoUse)
#define VIEW_USE_SPOUT 26
#define VIEW_USE_OPEN 27
#define VIEW_USE 28
#define VIEW_USE_CLOSE 29
#define VIEW_USE_END 30                   // instead of the last three, when the thing only dissolves (EMO_SPOUT_ONLY)
#define VIEW_MAP_START 31                 // the map (kkStartMap)
#define VIEW_MAP_OPEN 32
#define VIEW_MAP 33
#define VIEW_MAP_CLOSE 34
#define VIEW_MENU_WAIT 99                 // the menu has gone, and the player still does what was chosen there
#define VIEW_CAM_OFFS_POS 0x1             // KK_VIEW.flg: cam_offs_pos is set. Before that VIEW_CAM_OFFS and VIEW_TCAM_OFFS can't be
#define VIEW_CAM_OFFS 0x2                 // near cam_offs_pos the camera goes to cam_offs (kkEffectOn 49)
#define VIEW_TCAM_OFFS 0x4                // ... and looks at tcam_offs
#define VIEW_CAM_OFFS_Y 0x8               // only the height of cam_offs counts
#define VIEW_TCAM_OFFS_Y 0x10
#define VIEW_SPECIAL_ANIM 0x20            // kkDispSpecialAnim is drawing: otkApdMakePacket asks for it
#define VIEW_COVERED 0x40                 // the message board, the map or the memory card's menu hides the world, which isn't drawn

// GAME_WORK.effect_flg, which scripts set
#define EFFECT_HAZE 0x1
#define EFFECT_RAIN 0x2
#define EFFECT_NO_LIFE 0x8                // the bar for the life isn't shown: kkDispGauge
#define EFFECT_NO_HUNGER 0x10             // nor that for hunger
#define EFFECT_NO_GAUGE 0x200             // neither the display at the top nor what the player feels is shown
#define EFFECT_MASK 0x400                 // VIEW_MASK_OPEN
#define EFFECT_ZOOM 0x800                 // VIEW_ZOOM_OPEN
#define EFFECT_ZOOM_DAWN 0x1000           // the picture comes back at the end of the way
#define EFFECT_CLOUD 0x2000               // clouds in the background, at the height kke.cloud_y: kkBackgroundMakePacet
#define EFFECT_CAM_POS 0x4000             // the camera is on its way from cam_pos[0] to cam_pos[1], and doesn't follow the player
#define EFFECT_TCAM_POS 0x8000            // ... and what it looks at from tcam_pos[0] to tcam_pos[1]
#define EFFECT_THUNDER 0x40000
#define EFFECT_FADE 0x80000
#define EFFECT_DUNGEON 0x100000           // light and fog are those of dungeon_env, whatever the time is
#define EFFECT_CAM_EPOS 0x200000          // the same with cam_epos
#define EFFECT_TCAM_EPOS 0x400000         // ... and tcam_epos
#define EFFECT_NO_CLOCK 0x800000          // the clock isn't shown: kkDispGauge
#define EFFECT_NO_RANGE 0x1000000         // no signs above the actors that the player could do something with: kkDispActRange
#define EFFECT_PLAYER_CAMERA 0x2000000    // the player goes where the camera looks, 512 above it

// KK_EFFECT.flg: what is seen just now
#define KKE_FADE 0x1                      // the picture is covered with fade_col
#define KKE_RAIN 0x2
#define KKE_THUNDER 0x4
#define KKE_BINOCULARS 0x8                // kkMaskBinoculars
#define KKE_UMBRELLA 0x10                 // kkExecUmbrella
#define KKE_EMO_USE 0x20                  // nothing in the demo reads it
#define KKE_SANDSTORM 0x40
#define KKE_ON_SAND 0x80                  // the camera looks at sand
#define KKE_RECT 0x100                    // kkEndMask
#define KKE_SHIFT 0x200                   // ... and it moves the picture
#define KKE_BLAST 0x800                   // kkZoomEffect
#define KKE_GOD_READING 0x1000            // the texture of the god that will appear isn't there yet: kkCheckGodAppear
#define KKE_GOD_ZOOM 0x2000               // the light around the god grows or shrinks: kkDrawHalo
#define KKE_LETTER_MENU 0x4000            // the board on which a name is written is on: kkDispLetterMenu
#define KKE_PLAYER_AWAY 0x8000            // the player is hidden, and player_pos the place to come back to
#define KKE_NEGA 0x10000                  // nothing in the demo reads it. guess: for kkNegaPosi
#define KKE_ACTOR_411 0x20000             // actor 411 stays at player_pos

// KK_EFFECT.god_mode: what the lights do when a god appears (kkExecParticle)
#define GOD_APPEARS 0                     // they fly in from a circle: kkSetGodAppear
#define GOD_SCATTERS 1                    // they fly back to it and vanish: kkEffectOff 13
#define GOD_GOES_ON 2                     // they become the god's picture: kkSetGodAppearNext
#define GOD_LEAVES 3                      // they grow where the parts of the god are: kkSetGodLeave

// KK_PARTICLE.type. The names are those of the functions that make them
#define PARTICLE_NONE 0
#define PARTICLE_RIPPLE 1
#define PARTICLE_HAZE 2
#define PARTICLE_BUBBLE 3
#define PARTICLE_SOAP_BUBBLE 4
#define PARTICLE_SPERM 5
#define PARTICLE_DUST 6
#define PARTICLE_SMOKE 7
#define PARTICLE_STAR 8
#define PARTICLE_TRACK 9
#define PARTICLE_GOD 10
#define PARTICLE_SWEAT 11
#define PARTICLE_WAVE 12
#define PARTICLE_BRILLIANT 13             // kkSetBrilliant. It stands between the other things of the world
#define PARTICLE_SPOT_LIGHT 14
#define PARTICLE_TIDE 15
#define PARTICLE_RAY 16
#define PARTICLE_SPLASH 17
#define PARTICLE_TEAR 18
#define PARTICLE_SPRAY 19
#define PARTICLE_GENKIDAMA 20
#define PARTICLE_CYCLONE 21
#define PARTICLE_SNOW 22
#define PARTICLE_FOUNTAIN 23
#define PARTICLE_SPARK 24                 // kkSetExplosion, too
#define PARTICLE_RADAR 25
#define PARTICLE_SPOUT 26
#define PARTICLE_DIRECT_HIT 27
#define PARTICLE_SLUG 28
#define PARTICLE_BRILLIANT_TOP 29         // kkSetBrilliant. It is drawn above the world (kkViewMaskLow)
#define PARTICLE_IMPACT 30
#define PARTICLE_BLOOD 31

// The feelings: places in GAME_WORK.emotion and emo_flg, in the order of kj_dat.c (Manpuku, Suimin, Life). And KK_EMOTION.flg
#define EMO_HUNGRY 0
#define EMO_SLEEPY 1
#define EMO_DYING 21
#define EMO_SPOUT_ONLY 0x10               // the thing only dissolves, and nothing happens at item_pos: kkSetEmoUse with mode 0
#define EMO_ITEM_QUIET 0x20               // kkDispGetItem makes no sound for the next item

#define KK_PI 3.141592f                   // the drawing code's own pi, one digit shorter than M_PI
#define DEGREE (KK_PI / 180.0f)           // its angles are in radians

// KK_FIELD.flg
#define KKF_READING 0x1                   // an area is on its way: kkCdMapLoad
#define KKF_FILES 0x2                     // mfd and tfd are WORLD.MDD and WORLD.TEX
#define KKF_NO_WALLS 0x8                  // the actors walk through everything. Nothing in the program sets it
#define KKF_SHIOSAI 0x10                  // the sound of the waves is on

// KK_FIELD_POLY.flg
#define POLY_WATER 0x1                    // there is water above the square
#define POLY_SHORE 0x2                    // ... and ground above the water, too
#define POLY_CLOUD 0x4                    // the water is a sea of clouds (kumo_kumo)

// KK_FIELD_POLY.water, which is also the place in KK_FIELD.water
#define WATER_SEA 0                       // its height goes up and down
#define WATER_RIVER 2                     // it flows to wdir
#define WATER_TABLE 3                     // a lake: KK_FIELD.water_ex_table has its colour

// Places in the GS's memory, in blocks of 256 bytes
#define TEX_CLUT_ADRS 0x1300              // the palettes of the pictures: TrnsImage8, kkTrnsImage8
#define PARTICLE_TEX_ADRS 0x1380          // the texture of the particles and the clouds, with its palette: kkLoadParticleTex
#define BACKUP_ADRS 0x1400                // the copy of the picture: kkBackupDrawFrame
#define TEX_ADRS 0x1600                   // the pictures' textures

// How a colour is mixed with what is there, and what decides whether a pixel is drawn (SCE_GS_ALPHA_1, SCE_GS_TEST_1)
#define MIX_ALPHA SCE_GS_SET_ALPHA(0, 1, 0, 1, 0)          // as far as its alpha says
#define MIX_LIGHT SCE_GS_SET_ALPHA(0, 2, 0, 1, 0)          // it is added, like light
#define MIX_DARK SCE_GS_SET_ALPHA(2, 0, 0, 1, 0)           // it is taken away
#define TEST_NONE SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1)  // each one is drawn

// A random number from min to max, from the file's own kk_rand
#define RANDOM(min, max) (kk_rand() % ((max) + 1 - (min)) + (min))

// The message board (bbs.c, disp/menu.c)
#define BBS_MAX 256                       // places in GAME_WORK.bbs_array
#define BBS_NEW 0x8000                    // added to an article's number: it came with the last flush_bbs
#define BBS_NO 0x7FFF                     // the number without it

// The kanji font (text.c, disp/menu.c)
#define FONT_COLUMNS 94                   // font2424_tex has the 94 x 94 letters of JIS X 0208, each 24 x 24 pixels
#define FONT_SIZE 24

// Everything from the disc and the memory card is read into this first. Our name (apd.c, omake.c, title.c, mcard.c)
#define READ_BUFFER 0x1440000

// APDINFO.flg: the files of the animated pictures. Our names (apd.c)
#define APDI_READ 0x1                     // the file is in the memory
#define APDI_TEX_LATER 0x2                // read for a texture that ReadWorldActorApd brings
#define APDI_TEX_SW1 0x4                  // read with sw 1 (ReadApdStep)
#define APDI_WORLD 0x8                    // the first actor that asked for it was one of the world
#define APDI_AREA 0x10                    // ... or one of an area: init_area_apd takes these out
#define APDI_USED 0x20                    // an actor that stays needs it: delete_out_area_actor
#define APDI_TEX_IN_MEMORY 0x40           // otkMalloc's memory has the texture: isKeepingTexture
#define APDI_TEX_GS 0x80                  // read for a texture in the GS

#endif
