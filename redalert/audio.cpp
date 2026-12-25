//
// Copyright 2020 Electronic Arts Inc.
//
// TiberianDawn.DLL and RedAlert.dll and corresponding source code is free
// software: you can redistribute it and/or modify it under the terms of
// the GNU General Public License as published by the Free Software Foundation,
// either version 3 of the License, or (at your option) any later version.

// TiberianDawn.DLL and RedAlert.dll and corresponding source code is distributed
// in the hope that it will be useful, but with permitted additional restrictions
// under Section 7 of the GPL. See the GNU General Public License in LICENSE.TXT
// distributed with this program. You should have received a copy of the
// GNU General Public License along with permitted additional restrictions
// with this program. If not, see https://github.com/electronicarts/CnC_Remastered_Collection

/* $Header: /CounterStrike/AUDIO.CPP 1     3/03/97 10:24a Joe_bostic $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S               ***
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer                                            *
 *                                                                                             *
 *                    File Name : AUDIO.CPP                                                    *
 *                                                                                             *
 *                   Programmer : Joe L. Bostic                                                *
 *                                                                                             *
 *                   Start Date : September 10, 1993                                           *
 *                                                                                             *
 *                  Last Update : November 1, 1996 [JLB]                                       *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions:                                                                                  *
 *   Is_Speaking -- Checks to see if the eva voice is still playing.                           *
 *   Sound_Effect -- General purpose sound player.                                             *
 *   Sound_Effect -- Plays a sound effect in the tactical map.                                 *
 *   Speak -- Computer speaks to the player.                                                   *
 *   Speak_AI -- Handles starting the EVA voices.                                              *
 *   Speech_Name -- Fetches the name for the voice specified.                                  *
 *   Stop_Speaking -- Forces the EVA voice to stop talking.                                    *
 *   Voc_From_Name -- Fetch VocType from ASCII name specified.                                 *
 *   Voc_Name -- Fetches the name for the sound effect.                                        *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */

#include "function.h"

/***************************************************************************
**	Controls what special effects may occur on the sound effect.
*/
typedef enum
{
    IN_NOVAR, // No variation or alterations allowed.
    IN_VAR    // Infantry variance response modification.
} ContextType;

// static struct { // MBL 02.21.2019
// Had to name the struct for VS 2017 distributed build. ST - 4/10/2019 3:59PM
struct SoundEffectNameStruct
{
    char const* Name;  // Digitized voice file name.
    int Priority;      // Playback priority of this sample.
    ContextType Where; // In what game context does this sample exist.
} SoundEffectName[VOC_COUNT] = {

    /*
    **	Civilian voices (technicians too).
    */
    {"GIRLOKAY", 20, IN_NOVAR}, //	VOC_GIRL_OKAY
    {"GIRLYEAH", 20, IN_NOVAR}, //	VOC_GIRL_YEAH
    {"GUYOKAY1", 20, IN_NOVAR}, //	VOC_GUY_OKAY
    {"GUYYEAH1", 20, IN_NOVAR}, //	VOC_GUY_YEAH

    {"MINELAY1", 5, IN_VAR}, // VOC_MINELAY1

    /*
    **	Infantry and vehicle responses.
    */
    {"ACKNO", 20, IN_VAR},      //	VOC_ACKNOWL			"acknowledged"
    {"AFFIRM1", 20, IN_VAR},    //	VOC_AFFIRM			"affirmative"
    {"AWAIT1", 20, IN_VAR},     //	VOC_AWAIT1			"awaiting orders"
    {"EAFFIRM1", 20, IN_NOVAR}, // VOC_ENG_AFFIRM	Engineer: "affirmative"
    {"EENGIN1", 20, IN_NOVAR},  //	VOC_ENG_ENG			Engineer: "engineering"
    {"NOPROB", 20, IN_VAR},     // VOC_NO_PROB			"not a problem"
    {"READY", 20, IN_VAR},      // VOC_READY			"ready and waiting"
    {"REPORT1", 20, IN_VAR},    //	VOC_REPORT			"reporting"
    {"RITAWAY", 20, IN_VAR},    // VOC_RIGHT_AWAY		"right away sir"
    {"ROGER", 20, IN_VAR},      // VOC_ROGER			"roger"
    {"UGOTIT", 20, IN_VAR},     // VOC_UGOTIT			"you got it"
    {"VEHIC1", 20, IN_VAR},     //	VOC_VEHIC1			"vehicle reporting"
    {"YESSIR1", 20, IN_VAR},    //	VOC_YESSIR			"yes sir"

    {"DEDMAN1", 10, IN_NOVAR},  // VOC_SCREAM1			short infantry scream
    {"DEDMAN2", 10, IN_NOVAR},  // VOC_SCREAM3			short infantry scream
    {"DEDMAN3", 10, IN_NOVAR},  // VOC_SCREAM4			short infantry scream
    {"DEDMAN4", 10, IN_NOVAR},  // VOC_SCREAM5			short infantry scream
    {"DEDMAN5", 10, IN_NOVAR},  // VOC_SCREAM6			short infantry scream
    {"DEDMAN6", 10, IN_NOVAR},  // VOC_SCREAM7			short infantry scream
    {"DEDMAN7", 10, IN_NOVAR},  // VOC_SCREAM10		short infantry scream
    {"DEDMAN8", 10, IN_NOVAR},  // VOC_SCREAM11		short infantry scream
    {"DEDMAN10", 10, IN_NOVAR}, // VOC_YELL1			long infantry scream

    {"CHRONO2", 5, IN_NOVAR},   //	VOC_CHRONO			Chronosphere sound
    {"CANNON1", 1, IN_NOVAR},   //	VOC_CANNON1			Cannon sound (medium).
    {"CANNON2", 1, IN_NOVAR},   //	VOC_CANNON2			Cannon sound (short).
    {"IRONCUR9", 10, IN_NOVAR}, // VOC_IRON1
    {"EMOVOUT1", 20, IN_NOVAR}, //	VOC_ENG_MOVEOUT	Engineer: "movin' out"
    {"SONPULSE", 10, IN_NOVAR}, //	VOC_SONAR
    {"SANDBAG2", 5, IN_NOVAR},  // VOC_SANDBAG			sand bag crunch
    {"MINEBLO1", 5, IN_NOVAR},  // VOC_MINEBLOW		weird mine explosion
    {"CHUTE1", 1, IN_NOVAR},    //	VOC_CHUTE1			Wind swoosh sound.
    {"DOGY1", 5, IN_NOVAR},     //	VOC_DOG_BARK		Dog bark.
    {"DOGW5", 10, IN_NOVAR},    //	VOC_DOG_WHINE		Dog whine.
    {"DOGG5P", 10, IN_NOVAR},   //	VOC_DOG_GROWL2		Strong dog growl.
    {"FIREBL3", 1, IN_NOVAR},   //	VOC_FIRE_LAUNCH	Fireball launch sound.
    {"FIRETRT1", 1, IN_NOVAR},  //	VOC_FIRE_EXPLODE	Fireball explode sound.
    {"GRENADE1", 1, IN_NOVAR},  //	VOC_GRENADE_TOSS	Grenade toss.
    {"GUN11", 1, IN_NOVAR},     //	VOC_GUN_5			5 round gun burst (slow).
    {"GUN13", 1, IN_NOVAR},     //	VOC_GUN_7			7 round gun burst (fast).
    {"EYESSIR1", 20, IN_NOVAR}, //	VOC_ENG_YES,		Engineer: "yes sir"
    {"GUN27", 1, IN_NOVAR},     //	VOC_GUN_RIFLE		Rifle shot.
    {"HEAL2", 1, IN_NOVAR},     //	VOC_HEAL				Healing effect.
    {"HYDROD1", 1, IN_NOVAR},   //	VOC_DOOR				Hyrdrolic door.
    {"INVUL2", 1, IN_NOVAR},    //	VOC_INVULNERABLE	Invulnerability effect.
    {"KABOOM1", 1, IN_NOVAR},   //	VOC_KABOOM1			Long explosion (muffled).
    {"KABOOM12", 1, IN_NOVAR},  //	VOC_KABOOM12		Very long explosion (muffled).
    {"KABOOM15", 1, IN_NOVAR},  //	VOC_KABOOM15		Very long explosion (muffled).
    {"SPLASH9", 5, IN_NOVAR},   // VOC_SPLASH			water splash
    {"KABOOM22", 1, IN_NOVAR},  //	VOC_KABOOM22		Long explosion (sharp).
    {"AACANON3", 1, IN_NOVAR},
    {"TANDETH1", 10, IN_NOVAR},
    {"MGUNINF1", 1, IN_NOVAR}, //	VOC_GUN_5F			5 round gun burst (fast).
    {"MISSILE1", 1, IN_NOVAR}, //	VOC_MISSILE_1		Missile with high tech effect.
    {"MISSILE6", 1, IN_NOVAR}, //	VOC_MISSILE_2		Long missile launch.
    {"MISSILE7", 1, IN_NOVAR}, //	VOC_MISSILE_3		Short missile launch.
    {"x", 1, IN_NOVAR},
    {"PILLBOX1", 1, IN_NOVAR},  //	VOC_GUN_5R			5 round gun burst (rattles).
    {"RABEEP1", 1, IN_NOVAR},   //	VOC_BEEP				Generic beep sound.
    {"RAMENU1", 1, IN_NOVAR},   //	VOC_CLICK			Generic click sound.
    {"SILENCER", 1, IN_NOVAR},  //	VOC_SILENCER		Silencer.
    {"TANK5", 1, IN_NOVAR},     //	VOC_CANNON6			Long muffled cannon shot.
    {"TANK6", 1, IN_NOVAR},     //	VOC_CANNON7			Sharp mechanical cannon fire.
    {"TORPEDO1", 1, IN_NOVAR},  //	VOC_TORPEDO			Torpedo launch.
    {"TURRET1", 1, IN_NOVAR},   //	VOC_CANNON8			Sharp cannon fire.
    {"TSLACHG2", 10, IN_NOVAR}, //	VOC_TESLA_POWER_UP	Hum charge up.
    {"TESLA1", 10, IN_NOVAR},   //	VOC_TESLA_ZAP		Tesla zap effect.
    {"SQUISHY2", 10, IN_NOVAR}, //	VOC_SQUISH			Squish effect.
    {"SCOLDY1", 10, IN_NOVAR},  //	VOC_SCOLD			Scold bleep.
    {"RADARON2", 20, IN_NOVAR}, //	VOC_RADAR_ON		Powering up electronics.
    {"RADARDN1", 10, IN_NOVAR}, //	VOC_RADAR_OFF		B movie power down effect.
    {"PLACBLDG", 10, IN_NOVAR}, //	VOC_PLACE_BUILDING_DOWN	Building slam down sound.
    {"KABOOM30", 1, IN_NOVAR},  //	VOC_KABOOM30		Short explosion (HE).
    {"KABOOM25", 10, IN_NOVAR}, //	VOC_KABOOM25		Short growling explosion.
    {"x", 10, IN_NOVAR},
    {"DOGW7", 10, IN_NOVAR},    //	VOC_DOG_HURT		Dog whine (loud).
    {"DOGW3PX", 10, IN_NOVAR},  //	VOC_DOG_YES			Dog 'yes sir'.
    {"CRMBLE2", 10, IN_NOVAR},  //	VOC_CRUMBLE			Building crumble.
    {"CASHUP1", 10, IN_NOVAR},  //	VOC_MONEY_UP		Rising money tick.
    {"CASHDN1", 10, IN_NOVAR},  //	VOC_MONEY_DOWN		Falling money tick.
    {"BUILD5", 10, IN_NOVAR},   //	VOC_CONSTRUCTION	Building construction sound.
    {"BLEEP9", 10, IN_NOVAR},   //	VOC_GAME_CLOSED	Long bleep.
    {"BLEEP6", 10, IN_NOVAR},   //	VOC_INCOMING_MESSAGE	Soft happy warble.
    {"BLEEP5", 10, IN_NOVAR},   //	VOC_SYS_ERROR		Sharp soft warble.
    {"BLEEP17", 10, IN_NOVAR},  //	VOC_OPTIONS_CHANGED	Mid range soft warble.
    {"BLEEP13", 10, IN_NOVAR},  //	VOC_GAME_FORMING	Long warble.
    {"BLEEP12", 10, IN_NOVAR},  //	VOC_PLAYER_LEFT	Chirp sequence.
    {"BLEEP11", 10, IN_NOVAR},  //	VOC_PLAYER_JOINED	Reverse chirp sequence.
    {"H2OBOMB2", 10, IN_NOVAR}, //	VOC_DEPTH_CHARGE	Distant explosion sound.
    {"CASHTURN", 10, IN_NOVAR}, //	VOC_CASHTURN		Airbrake.
    {"TUFFGUY1", 20, IN_NOVAR}, //	VOC_TANYA_CHEW			Tanya: "Chew on this"
    {"ROKROLL1", 20, IN_NOVAR}, //	VOC_TANYA_ROCK			Tanya: "Let's rock"
    {"LAUGH1", 20, IN_NOVAR},   //	VOC_TANYA_LAUGH		Tanya: "ha ha ha"
    {"CMON1", 20, IN_NOVAR},    //	VOC_TANYA_SHAKE		Tanya: "Shake it baby"
    {"BOMBIT1", 20, IN_NOVAR},  //	VOC_TANYA_CHING		Tanya: "Cha Ching"
    {"GOTIT1", 20, IN_NOVAR},   //	VOC_TANYA_GOT			Tanya: "That's all you got"
    {"KEEPEM1", 20, IN_NOVAR},  //	VOC_TANYA_KISS			Tanya: "Kiss it bye bye"
    {"ONIT1", 20, IN_NOVAR},    //	VOC_TANYA_THERE		Tanya: "I'm there"
    {"LEFTY1", 20, IN_NOVAR},   //	VOC_TANYA_GIVE			Tanya: "Give it to me"
    {"YEAH1", 20, IN_NOVAR},    //	VOC_TANYA_YEA			Tanya: "Yea?"
    {"YES1", 20, IN_NOVAR},     //	VOC_TANYA_YES			Tanya: "Yes sir?"
    {"YO1", 20, IN_NOVAR},      //	VOC_TANYA_WHATS		Tanya: "What's up."
    {"WALLKIL2", 5, IN_NOVAR},  //	VOC_WALLKILL2			Crushing wall sound.
    {"x", 10, IN_NOVAR},
    {"GUN5", 5, IN_NOVAR},     //	VOC_TRIPLE_SHOT		Three quick shots in succession.
    {"SUBSHOW1", 5, IN_NOVAR}, //	VOC_SUBSHOW				Submarine surface sound.
    {"EINAH1", 20, IN_NOVAR},  //	VOC_E_AH,				Einstien "ah"
    {"EINOK1", 20, IN_NOVAR},  //	VOC_E_OK,				Einstien "ok"
    {"EINYES1", 20, IN_NOVAR}, //	VOC_E_YES,				Einstien "yes"
    {"MINE1", 10, IN_NOVAR},   //	VOC_TRIP_MINE			mine explosion sound

    {"SCOMND1", 20, IN_NOVAR},  //	VOC_SPY_COMMANDER		Spy: "commander?"
    {"SYESSIR1", 20, IN_NOVAR}, //	VOC_SPY_YESSIR			Spy: "yes sir"
    {"SINDEED1", 20, IN_NOVAR}, //	VOC_SPY_INDEED			Spy: "indeed"
    {"SONWAY1", 20, IN_NOVAR},  //	VOC_SPY_ONWAY			Spy: "on my way"
    {"SKING1", 20, IN_NOVAR},   //	VOC_SPY_KING			Spy: "for king and country"
    {"MRESPON1", 20, IN_NOVAR}, //	VOC_MED_REPORTING		Medic: "reporting"
    {"MYESSIR1", 20, IN_NOVAR}, //	VOC_MED_YESSIR			Medic: "yes sir"
    {"MAFFIRM1", 20, IN_NOVAR}, //	VOC_MED_AFFIRM			Medic: "affirmative"
    {"MMOVOUT1", 20, IN_NOVAR}, //	VOC_MED_MOVEOUT		Medic: "movin' out"
    {"BEEPSLCT", 10, IN_NOVAR}, //	VOC_BEEP_SELECT		map selection beep

    {"SYEAH1", 20, IN_NOVAR},  //	VOC_THIEF_YEA			Thief: "yea?"
    {"ANTDIE", 20, IN_NOVAR},  //	VOC_ANTDIE
    {"ANTBITE", 20, IN_NOVAR}, //	VOC_ANTBITE
    {"SMOUT1", 20, IN_NOVAR},  //	VOC_THIEF_MOVEOUT		Thief: "movin' out"
    {"SOKAY1", 20, IN_NOVAR},  //	VOC_THIEF_OKAY			Thief: "ok"
    {"x", 20, IN_NOVAR},
    {"SWHAT1", 20, IN_NOVAR},   //	VOC_THIEF_WHAT			Thief: "what"
    {"SAFFIRM1", 20, IN_NOVAR}, //	VOC_THIEF_AFFIRM		Thief: "affirmative"
                                // ADDED VG 2/24/97
    {"STAVCMDR", 20, IN_NOVAR},
    {"STAVCRSE", 20, IN_NOVAR},
    {"STAVYES", 20, IN_NOVAR},
    {"STAVMOV", 20, IN_NOVAR},
    {"BUZZY1", 20, IN_NOVAR},
    {"RAMBO1", 20, IN_NOVAR},
    {"RAMBO2", 20, IN_NOVAR},
    {"RAMBO3", 20, IN_NOVAR},
#ifdef FIXIT_CSII               //	checked - ajw 9/28/98
    {"MYES1", 20, IN_NOVAR},    // VOC_MECHYES1			Mechanic: "Yes sir!"
    {"MHOWDY1", 20, IN_NOVAR},  // VOC_MECHHOWDY1			Mechanic: "Howdy!"
    {"MRISE1", 20, IN_NOVAR},   // VOC_MECHRISE1			Mechanic: "Rise 'n shine!"
    {"MHUH1", 20, IN_NOVAR},    // VOC_MECHHUH1			Mechanic: "Huh?"
    {"MHEAR1", 20, IN_NOVAR},   // VOC_MECHHEAR1			Mechanic: "I Hear Ya!"
    {"MLAFF1", 20, IN_NOVAR},   // VOC_MECHLAFF1			Mechanic: guffaw
    {"MBOSS1", 20, IN_NOVAR},   // VOC_MECHBOSS1			Mechanic: "Sure Thing, Boss!"
    {"MYEEHAW1", 20, IN_NOVAR}, // VOC_MECHYEEHAW1		Mechanic: "Yee Haw!"
    {"MHOTDIG1", 20, IN_NOVAR}, // VOC_MECHHOTDIG1		Mechanic: "Hot Diggity Dog!"
    {"MWRENCH1", 20, IN_NOVAR}, // VOC_MECHWRENCH1		Mechanic: "I'll get my wrench."

    {"JBURN1", 20, IN_NOVAR},  //	VOC_STBURN1				Shock Trooper: "Burn baby burn!"
    {"JCHRGE1", 20, IN_NOVAR}, //	VOC_STCHRGE1			Shock Trooper: "Fully charged!"
    {"JCRISP1", 20, IN_NOVAR}, //	VOC_STCRISP1			Shock Trooper: "Extra Crispy!"
    {"JDANCE1", 20, IN_NOVAR}, //	VOC_STDANCE1			Shock Trooper: "Let's Dance!"
    {"JJUICE1", 20, IN_NOVAR}, //	VOC_STJUICE1			Shock Trooper: "Got juice?"
    {"JJUMP1", 20, IN_NOVAR},  //	VOC_STJUMP1				Shock Trooper: "Need a jump?"
    {"JLIGHT1", 20, IN_NOVAR}, //	VOC_STLIGHT1			Shock Trooper: "Lights out!"
    {"JPOWER1", 20, IN_NOVAR}, //	VOC_STPOWER1			Shock Trooper: "Power on!"
    {"JSHOCK1", 20, IN_NOVAR}, //	VOC_STSHOCK1			Shock Trooper: "Shocking!"
    {"JYES1", 20, IN_NOVAR},   //	VOC_STYES1				Shock Trooper: "Yesssss!"

    {"CHROTNK1", 20, IN_NOVAR}, // VOC_CHRONOTANK1		Chrono tank teleport
    {"FIXIT1", 20, IN_NOVAR},   // VOC_MECH_FIXIT1		Mechanic fixes something
    {"MADCHRG2", 20, IN_NOVAR}, // VOC_MAD_CHARGE			MAD tank charges up
    {"MADEXPLO", 20, IN_NOVAR}, // VOC_MAD_EXPLODE		MAD tank explodes
    {"SHKTROP1", 20, IN_NOVAR}, // VOC_SHOCK_TROOP1		Shock Trooper fires

    {"BEACON", 10, IN_NOVAR}, // VOC_BEACON			Beacon sound.

#endif

    // TF: mod sounds, in the VocType order of defines.h: keep the two in step. A rules.ini Report= finds them
    // by sample name through Voc_From_Name.
    {"ROCKET2", 1, IN_NOVAR},  // VOC_TD_ROCKET2		TD rocket launch (light)
    {"TNKFIRE6", 1, IN_NOVAR}, // VOC_TD_TANK4			TD big gun tank fire
    {"OBELRAY1", 1, IN_NOVAR}, // VOC_TD_LASER			Obelisk humming laser beam
    {"OBELPOWR", 1, IN_NOVAR}, // VOC_TD_LASER_POWER	Obelisk laser warm-up
    {"CONSTRU2", 5, IN_NOVAR}, // VOC_TD_CONSTRUCTION	TD building construction loop
    {"GUN8",     1, IN_NOVAR}, // VOC_TD_MINI			TD chain-gun burst (CHAIN_GUN / TDGTWR)
    {"ION1",     1, IN_NOVAR}, // VOC_TD_ION1			TD Ion Cannon beam strike (ANIM_TD_ION_CANNON). Routed via RAC_SFX_ION1 / RAR_SFX_ION1 SFXEvents in SFXEVENTSNONLOCALIZED.XML.
    {"MOVOUT1", 20, IN_NOVAR}, // VOC_TD_MOVEOUT - TD "movin out", routed to TDMOVOUT1.V0x for GDI/Nod move orders
    {"UNIT1", 20, IN_NOVAR},   // VOC_TD_UNIT1 - TD "unit reporting", routed to TDUNIT1.V00/.V02 for GDI/Nod vehicles
    {"HVYDOOR1", 10, IN_NOVAR}, // VOC_TD_PLACE_BUILDING_DOWN - TD building slam-down, routed via RAC/RAR_SFX_HVYDOOR1 for GDI/Nod placement
    {"MGUN2", 1, IN_NOVAR},     // VOC_TD_M16 — TD Minigunner M-16 triple burst (WEAPON_TDM16 Report=), routed via RAC/RAR_SFX_MGUN2
    {"TOSS1", 1, IN_NOVAR},     // VOC_TD_TOSS — TD Grenadier toss (WEAPON_TDGRENADE Report=), routed via RAC/RAR_SFX_TOSS1
    {"BAZOOK1", 1, IN_NOVAR},   // VOC_TD_BAZOOKA — TD Rocket Soldier launch (WEAPON_TDDRAGON Report=), routed via RAC/RAR_SFX_BAZOOK1
    {"FLAMER2", 1, IN_NOVAR},   // VOC_TD_FLAMER — TD Flamethrower (WEAPON_TDFLAME Report=FLAMER2; TD VOC_FLAMER1 = file FLAMER2), routed via RAC/RAR_SFX_FLAMER2
    {"RAMGUN2", 1, IN_NOVAR},   // VOC_TD_SNIPER — TD Commando silenced rifle (WEAPON_TDRIFLE Report=RAMGUN2), routed via RAC/RAR_SFX_RAMGUN2
    // TD Commando one-liners, named TD+asset so the launcher resolves RAC/RAR_SFX_TD<NAME>. IN_NOVAR keeps the
    // single-take name free of a .V0x suffix.
    {"TDBOMBIT1", 20, IN_NOVAR},  // VOC_TD_CMD_BOMBIT — "I've got a present for ya"
    {"TDCMON1", 20, IN_NOVAR},    // VOC_TD_CMD_CMON — "c'mon"
    {"TDGOTIT1", 20, IN_NOVAR},   // VOC_TD_CMD_GOTIT — "you got it"
    {"TDKEEPEM1", 20, IN_NOVAR},  // VOC_TD_CMD_KEEPEM — "keep 'em comin'"
    {"TDLAUGH1", 20, IN_NOVAR},   // VOC_TD_CMD_LAUGH — "hahaha"
    {"TDLEFTY1", 20, IN_NOVAR},   // VOC_TD_CMD_LEFTY — "that was left handed"
    {"TDNOPRBLM1", 20, IN_NOVAR}, // VOC_TD_CMD_NOPROB — "no problem"
    {"TDONIT1", 20, IN_NOVAR},    // VOC_TD_CMD_ONIT — "I'm on it"
    {"TDRAMYELL1", 20, IN_NOVAR}, // VOC_TD_CMD_YELL — "ahhhhh"
    {"TDROKROLL1", 20, IN_NOVAR}, // VOC_TD_CMD_ROCK — "time to rock and roll"
    {"TDTUFFGUY1", 20, IN_NOVAR}, // VOC_TD_CMD_TUFF — "real tough guy"
    {"TDYEAH1", 20, IN_NOVAR},    // VOC_TD_CMD_YEAH — "yea"
    {"TDYES1", 20, IN_NOVAR},     // VOC_TD_CMD_YES — "yes"
    {"TDYO1", 20, IN_NOVAR},      // VOC_TD_CMD_YO — "yo"
    {"TNKFIRE4", 1, IN_NOVAR},    // VOC_TD_TANK3 — TD sharp tank fire (WEAPON_TD105MM Report=TNKFIRE4), routed via RAC/RAR_SFX_TNKFIRE4
    {"XPLOBIG6", 1, IN_NOVAR},    // VOC_TD_XPLOBIG6 — TD big explosion (ANIM_TDFRAG2 vehicle death), routed via RAC/RAR_SFX_XPLOBIG6
    {"TNKFIRE3", 1, IN_NOVAR},    // VOC_TD_TANK2 — TD sharp tank fire (WEAPON_TD75MM Report=TNKFIRE3), routed via RAC/RAR_SFX_TNKFIRE3
    {"ROCKET1", 1, IN_NOVAR},     // VOC_TD_ROCKET1 — TD rocket launch (WEAPON_TDTUSK Report=ROCKET1, Mammoth Tusk AA), routed via RAC/RAR_SFX_ROCKET1
    {"MGUN11", 1, IN_NOVAR},      // VOC_TD_MGUN11 — TD heavy machine gun (WEAPON_TDM60MG Report=MGUN11, Hum-vee/Buggy), routed via RAC/RAR_SFX_MGUN11
    {"TRANS1", 1, IN_NOVAR},      // VOC_TD_CLOAK — TD Stealth Tank cloak/decloak (TD VOC_CLOAK = file TRANS1), routed via RAC/RAR_SFX_TRANS1
    {"TNKFIRE2", 1, IN_NOVAR},    // VOC_TD_TANK1 — TD Artillery 155mm fire (WEAPON_TD155MM Report=TNKFIRE2; TD VOC_TANK1), routed via RAC/RAR_SFX_TNKFIRE2
    {"HOVRMIS1", 1, IN_NOVAR},    // VOC_TS_HOVRMIS1 — TS Hover MLRS missile launch (WEAPON_TSHOVERMISSILE Report=HOVRMIS1), routed via RAC/RAR_SFX_HOVRMIS1 (TS-HD-Assets)
    {"RAILUSE5", 1, IN_NOVAR},    // VOC_TS_RAILUSE5 — TS heavy mech railgun (WEAPON_MECHRAILGUN Report=RAILUSE5), routed via RAC/RAR_SFX_RAILUSE5 (TS-HD-Assets)
    {"TSMISL1", 1, IN_NOVAR},     // VOC_TS_MISL1 — TS missile launch (WEAPON_TSMKTUSK Report=TSMISL1), routed via RAC/RAR_SFX_TSMISL1 (TS-HD-Assets)
    {"TS120MMF", 1, IN_NOVAR},    // VOC_TS_120MMF — TS Titan cannon fire (WEAPON_TS120MM Report=TS120MMF), routed via RAC/RAR_SFX_TS120MMF (TS-HD-Assets)
    {"DROPDWN1", 1, IN_NOVAR},    // VOC_TS_DROPDWN1 — TS dropship landing, played at the pod's touchdown (TS-HD-Assets)
    {"DROPUP1", 1, IN_NOVAR},     // VOC_TS_DROPUP1 — TS dropship takeoff, played at the pod's liftoff (TS-HD-Assets)
    {"TSGUN4", 1, IN_NOVAR},      // VOC_TS_TSGUN4 — TS Wolverine assault cannon (WEAPON_ASSAULTCANNON Report=TSGUN4), routed via RAC/RAR_SFX_TSGUN4 (bundled TSGUN4.WAV)
    {"SONIC4", 1, IN_NOVAR},      // VOC_TS_SONIC4 — TS Disruptor sonic beam (WEAPON_SONICZAP Report=SONIC4), routed via RAC/RAR_SFX_SONIC4 (TS-HD-Assets)
    {"FLAMTNK1", 1, IN_NOVAR},    // VOC_TS_FLAMTNK1 -- TS flame tank fire (WEAPON_TSFIREBALL Report=FLAMTNK1), routed via RAC/RAR_SFX_FLAMTNK1 (TS-HD-Assets)
    {"SUBDRIL1", 1, IN_NOVAR},    // VOC_TS_SUBDRIL1 -- TS subterranean dig sound (UnitClass::Tunnel_AI), routed via RAC/RAR_SFX_SUBDRIL1 (TS-HD-Assets)
    {"TSION1", 1, IN_NOVAR},      // VOC_TS_ION1 -- TS Ion Cannon strike (ANIM_TS_ION_BEAM), routed via RAC/RAR_SFX_TSION1 (bundled TSION1.WAV, own name)
    {"TONE15", 10, IN_NOVAR},     // VOC_TD_MONEY_UP -- TD rising money tick (RAC/RAR_SFX_TONE15 -> TD?_SFX_TONE15.WAV)
    {"TONE16", 10, IN_NOVAR},     // VOC_TD_MONEY_DOWN -- TD falling money tick (RAC/RAR_SFX_TONE16 -> TD?_SFX_TONE16.WAV)
    {"CASHUPD", 10, IN_NOVAR},    // VOC_DLL_MONEY_UP -- RA rising money tick, DLL-fired alias (RAC/RAR_SFX_CASHUPD -> RA?_SFX_cashup1.WAV)
    {"CASHDND", 10, IN_NOVAR},    // VOC_DLL_MONEY_DOWN -- RA falling money tick, DLL-fired alias (RAC/RAR_SFX_CASHDND -> RA?_SFX_cashdn1.WAV)
    {"TSGUN4", 1, IN_NOVAR},      // VOC_TS_GUN4 -- TS Vulcan2 report: the drop pod's LZ strafe (RAC/RAR_SFX_TSGUN4 -> bundled TSGUN4.WAV, own name)
    {"TSMETEOR", 1, IN_NOVAR},    // VOC_TS_METEOR -- TS meteor whoosh: the drop pod descent scream (RAC/RAR_SFX_TSMETEOR -> bundled TSMETEOR.WAV, own name)
    {"TSHUNTR2", 1, IN_NOVAR},    // VOC_TS_HUNTER2 -- TS hunter seeker detonation (RAC/RAR_SFX_TSHUNTR2 -> bundled TSHUNTR2.WAV, own name)
    {"TSCREDUP1", 10, IN_NOVAR},  // VOC_TS_MONEY_UP -- TS rising money tick (RAC/RAR_SFX_TSCREDUP1 -> bundled TSCREDUP1.WAV, own name)
    {"TSCREDDWN1", 10, IN_NOVAR}, // VOC_TS_MONEY_DOWN -- TS falling money tick (RAC/RAR_SFX_TSCREDDWN1 -> bundled TSCREDDWN1.WAV, own name)
    {"TSCOMMUP1", 1, IN_NOVAR},   // VOC_TS_RADAR_ON -- TS radar up (RAC/RAR_SFX_TSCOMMUP1 -> bundled TSCOMMUP1.WAV, own name)
    {"TSRADARDN1", 1, IN_NOVAR},  // VOC_TS_RADAR_OFF -- TS radar down (RAC/RAR_SFX_TSRADARDN1 -> bundled TSRADARDN1.WAV, own name)
    {"TSPLACE2", 10, IN_NOVAR},   // VOC_TS_PLACE_BUILDING_DOWN -- TS building slam (RAC/RAR_SFX_TSPLACE2 -> bundled TSPLACE2.WAV, own name)
    {"TSCHAINGN1", 1, IN_NOVAR},  // VOC_TS_CHAINGN1 -- TS Vulcan tower (RAC/RAR_SFX_TSCHAINGN1 -> bundled TSCHAINGN1.WAV, own name)
    {"TSGLNCH4", 1, IN_NOVAR},    // VOC_TS_GLNCH4 -- TS RPG tower (RAC/RAR_SFX_TSGLNCH4 -> bundled TSGLNCH4.WAV, own name)
    {"TSSAMSHOT1", 1, IN_NOVAR},  // VOC_TS_SAMSHOT1 -- TS SAM tower (RAC/RAR_SFX_TSSAMSHOT1 -> bundled TSSAMSHOT1.WAV, own name)
    {"TSEXPNEW13", 1, IN_NOVAR},  // VOC_TS_EXPNEW13 -- TS missile impact (RAC/RAR_SFX_TSEXPNEW13 -> bundled TSEXPNEW13.WAV, own name)
    {"TSEXPNEW14", 1, IN_NOVAR},  // VOC_TS_EXPNEW14 -- TS grenade impact (RAC/RAR_SFX_TSEXPNEW14 -> bundled TSEXPNEW14.WAV, own name)
    {"TS120MMX9", 1, IN_NOVAR},   // VOC_TS_120MMX9 -- TS Mammoth Tank cannon (RAC/RAR_SFX_TS120MMX9 -> bundled TS120MMX9.WAV, own name)
    {"TSINFGUN3", 1, IN_NOVAR},   // VOC_TS_INFGUN3 -- TS Light Infantry minigun (RAC/RAR_SFX_TSINFGUN3 -> bundled TSINFGUN3.WAV, own name)
    {"TSHEALER1", 1, IN_NOVAR},   // VOC_TS_HEALER1 -- TS Medic heal (RAC/RAR_SFX_TSHEALER1 -> bundled TSHEALER1.WAV, own name)
    {"TSBIGGGUN1", 1, IN_NOVAR},  // VOC_TS_BIGGGUN1 -- TS Ghost Stalker railgun (RAC/RAR_SFX_TSBIGGGUN1 -> bundled TSBIGGGUN1.WAV, own name)
    {"TSJUMPJET1", 1, IN_NOVAR},  // VOC_TS_JUMPJET1 -- TS Jumpjet Infantry cannon (RAC/RAR_SFX_TSJUMPJET1 -> bundled TSJUMPJET1.WAV, own name)

    // TS Engineer / Medic / Ghost Stalker voice sets 19 / 20 / 14, single takes like the TD
    // Commando's (localized RAC/RAR_SFX_TS<set>I<line>, scripts/ts_voices_build.py SINGLES).
    {"TS19I000", 20, IN_NOVAR},   // VOC_TS_19I000
    {"TS19I002", 20, IN_NOVAR},   // VOC_TS_19I002
    {"TS19I006", 20, IN_NOVAR},   // VOC_TS_19I006
    {"TS19I010", 20, IN_NOVAR},   // VOC_TS_19I010
    {"TS19I016", 20, IN_NOVAR},   // VOC_TS_19I016
    {"TS19I018", 20, IN_NOVAR},   // VOC_TS_19I018
    {"TS20I000", 20, IN_NOVAR},   // VOC_TS_20I000
    {"TS20I004", 20, IN_NOVAR},   // VOC_TS_20I004
    {"TS20I006", 20, IN_NOVAR},   // VOC_TS_20I006
    {"TS20I008", 20, IN_NOVAR},   // VOC_TS_20I008
    {"TS20I010", 20, IN_NOVAR},   // VOC_TS_20I010
    {"TS20I012", 20, IN_NOVAR},   // VOC_TS_20I012
    {"TS20I016", 20, IN_NOVAR},   // VOC_TS_20I016
    {"TS20I018", 20, IN_NOVAR},   // VOC_TS_20I018
    {"TS20I020", 20, IN_NOVAR},   // VOC_TS_20I020
    {"TS14I000", 20, IN_NOVAR},   // VOC_TS_14I000
    {"TS14I002", 20, IN_NOVAR},   // VOC_TS_14I002
    {"TS14I004", 20, IN_NOVAR},   // VOC_TS_14I004
    {"TS14I008", 20, IN_NOVAR},   // VOC_TS_14I008
    {"TS14I010", 20, IN_NOVAR},   // VOC_TS_14I010
    {"TS14I012", 20, IN_NOVAR},   // VOC_TS_14I012
    {"TS14I014", 20, IN_NOVAR},   // VOC_TS_14I014
    {"TS14I016", 20, IN_NOVAR},   // VOC_TS_14I016
    {"TSEXPNEW10", 1, IN_NOVAR},  // VOC_TS_EXPNEW10 -- TS small explosion, a jumpjet shot down (RAC/RAR_SFX_TSEXPNEW10 -> bundled TSEXPNEW10.WAV, own name)
    {"TSORCAMIS1", 1, IN_NOVAR},  // VOC_TS_ORCAMIS1 -- TS Orca missile launch
    {"TSORCAUP1", 1, IN_NOVAR},   // VOC_TS_ORCAUP1 -- TS Orca take-off
    {"TSORCADWN1", 1, IN_NOVAR},  // VOC_TS_ORCADWN1 -- TS Orca landing
    {"TS30I000", 20, IN_NOVAR},   // VOC_TS_30I000
    {"TS30I002", 20, IN_NOVAR},   // VOC_TS_30I002
    {"TS30I004", 20, IN_NOVAR},   // VOC_TS_30I004
    {"TS30I006", 20, IN_NOVAR},   // VOC_TS_30I006
    {"TS30I014", 20, IN_NOVAR},   // VOC_TS_30I014
    {"TS30I016", 20, IN_NOVAR},   // VOC_TS_30I016
    {"TS30I018", 20, IN_NOVAR},   // VOC_TS_30I018
    {"TS30I022", 20, IN_NOVAR},   // VOC_TS_30I022
    {"TS30I030", 20, IN_NOVAR},   // VOC_TS_30I030
    {"TS30I034", 20, IN_NOVAR},   // VOC_TS_30I034
    {"TS30I036", 20, IN_NOVAR},   // VOC_TS_30I036
    {"TSDEPLOY", 1, IN_NOVAR},    // VOC_TS_DEPLOY -- TS DeploySound 27-I002, the deploy key's "deploying"
    {"TSJUGGER1", 1, IN_NOVAR},   // VOC_TS_JUGGER1 -- TS Juggernaut cannon report
    {"TSLIMPBOM1", 1, IN_NOVAR},  // VOC_TS_LIMPBOM1 -- TS Limpet Drone attaching
    {"TSLIMPQ3", 20, IN_NOVAR},   // VOC_TS_LIMPQ3 -- TS Limpet Drone select
    {"TSLIMPQ4", 20, IN_NOVAR},   // VOC_TS_LIMPQ4
    {"TSLIMPC3", 20, IN_NOVAR},   // VOC_TS_LIMPC3 -- TS Limpet Drone move/attack
    {"TSLIMPC4", 20, IN_NOVAR},   // VOC_TS_LIMPC4
    {"R2VAPOSEA", 20, IN_NOVAR},   // VOC_R2_VAPOSEA -- Apocalypse select voice
    {"R2VAPOSEB", 20, IN_NOVAR},   // VOC_R2_VAPOSEB -- Apocalypse select voice
    {"R2VAPOSEC", 20, IN_NOVAR},   // VOC_R2_VAPOSEC -- Apocalypse select voice
    {"R2VAPOSED", 20, IN_NOVAR},   // VOC_R2_VAPOSED -- Apocalypse select voice
    {"R2VAPOSEE", 20, IN_NOVAR},   // VOC_R2_VAPOSEE -- Apocalypse select voice
    {"R2VAPOMOA", 20, IN_NOVAR},   // VOC_R2_VAPOMOA -- Apocalypse move voice
    {"R2VAPOMOB", 20, IN_NOVAR},   // VOC_R2_VAPOMOB -- Apocalypse move voice
    {"R2VAPOMOC", 20, IN_NOVAR},   // VOC_R2_VAPOMOC -- Apocalypse move voice
    {"R2VAPOMOD", 20, IN_NOVAR},   // VOC_R2_VAPOMOD -- Apocalypse move voice
    {"R2VAPOMOE", 20, IN_NOVAR},   // VOC_R2_VAPOMOE -- Apocalypse move voice
    {"R2VAPOATA", 20, IN_NOVAR},   // VOC_R2_VAPOATA -- Apocalypse attack order voice
    {"R2VAPOATB", 20, IN_NOVAR},   // VOC_R2_VAPOATB -- Apocalypse attack order voice
    {"R2VAPOATC", 20, IN_NOVAR},   // VOC_R2_VAPOATC -- Apocalypse attack order voice
    {"R2VAPOATD", 20, IN_NOVAR},   // VOC_R2_VAPOATD -- Apocalypse attack order voice
    {"R2VAPOATE", 20, IN_NOVAR},   // VOC_R2_VAPOATE -- Apocalypse attack order voice
    {"R2VAPOATF", 20, IN_NOVAR},   // VOC_R2_VAPOATF -- Apocalypse attack order voice
    {"R2VAPOSTAA", 10, IN_NOVAR},  // VOC_R2_VAPOSTAA -- Apocalypse engine start
    {"R2VAPOSTAB", 10, IN_NOVAR},  // VOC_R2_VAPOSTAB -- Apocalypse engine start
    {"R2VAPOSTAC", 10, IN_NOVAR},  // VOC_R2_VAPOSTAC -- Apocalypse engine start
    {"R2VAPOAT1A", 1, IN_NOVAR},  // VOC_R2_VAPOAT1A -- Apocalypse cannon report
    {"R2VAPOAT2A", 1, IN_NOVAR},  // VOC_R2_VAPOAT2A -- Apocalypse tusk launch
    {"R2VAPOAT2B", 1, IN_NOVAR},  // VOC_R2_VAPOAT2B -- Apocalypse tusk launch
    {"R2VAPOAT2C", 1, IN_NOVAR},  // VOC_R2_VAPOAT2C -- Apocalypse tusk launch
    {"R2VPRISEA", 20, IN_NOVAR},   // VOC_R2_VPRISEA -- Prism Tank select voice
    {"R2VPRISEB", 20, IN_NOVAR},   // VOC_R2_VPRISEB -- Prism Tank select voice
    {"R2VPRISEC", 20, IN_NOVAR},   // VOC_R2_VPRISEC -- Prism Tank select voice
    {"R2VPRISED", 20, IN_NOVAR},   // VOC_R2_VPRISED -- Prism Tank select voice
    {"R2VPRISEE", 20, IN_NOVAR},   // VOC_R2_VPRISEE -- Prism Tank select voice
    {"R2VPRIMOA", 20, IN_NOVAR},   // VOC_R2_VPRIMOA -- Prism Tank move voice
    {"R2VPRIMOB", 20, IN_NOVAR},   // VOC_R2_VPRIMOB -- Prism Tank move voice
    {"R2VPRIMOC", 20, IN_NOVAR},   // VOC_R2_VPRIMOC -- Prism Tank move voice
    {"R2VPRIMOD", 20, IN_NOVAR},   // VOC_R2_VPRIMOD -- Prism Tank move voice
    {"R2VPRIMOE", 20, IN_NOVAR},   // VOC_R2_VPRIMOE -- Prism Tank move voice
    {"R2VPRIATA", 20, IN_NOVAR},   // VOC_R2_VPRIATA -- Prism Tank attack order voice
    {"R2VPRIATB", 20, IN_NOVAR},   // VOC_R2_VPRIATB -- Prism Tank attack order voice
    {"R2VPRIATC", 20, IN_NOVAR},   // VOC_R2_VPRIATC -- Prism Tank attack order voice
    {"R2VPRIATD", 20, IN_NOVAR},   // VOC_R2_VPRIATD -- Prism Tank attack order voice
    {"R2VPRIATE", 20, IN_NOVAR},   // VOC_R2_VPRIATE -- Prism Tank attack order voice
    {"R2VPRISTAA", 10, IN_NOVAR},  // VOC_R2_VPRISTAA -- Prism Tank engine start
    {"R2VPRISTAB", 10, IN_NOVAR},  // VOC_R2_VPRISTAB -- Prism Tank engine start
    {"R2VPRISTAC", 10, IN_NOVAR},  // VOC_R2_VPRISTAC -- Prism Tank engine start
    {"R2VPRIATTA", 1, IN_NOVAR},  // VOC_R2_VPRIATTA -- Prism Tank beam
    {"TSPLSECAN2", 1, IN_NOVAR},  // VOC_TS_PLSECAN2 -- TS EMP Pulse Cannon firing
    {"TSFIRSTRM1", 5, IN_NOVAR},  // VOC_TS_FIRSTRM1 -- TS Firestorm burning
    {"C3MSEA", 20, IN_NOVAR},  // VOC_C3MSEA -- Mammoth Mk. III select voice
    {"C3MSEB", 20, IN_NOVAR},  // VOC_C3MSEB -- Mammoth Mk. III select voice
    {"C3MSEC", 20, IN_NOVAR},  // VOC_C3MSEC -- Mammoth Mk. III select voice
    {"C3MSED", 20, IN_NOVAR},  // VOC_C3MSED -- Mammoth Mk. III select voice
    {"C3MSEE", 20, IN_NOVAR},  // VOC_C3MSEE -- Mammoth Mk. III select voice
    {"C3MSEF", 20, IN_NOVAR},  // VOC_C3MSEF -- Mammoth Mk. III select voice
    {"C3MMOA", 20, IN_NOVAR},  // VOC_C3MMOA -- Mammoth Mk. III move voice
    {"C3MMOB", 20, IN_NOVAR},  // VOC_C3MMOB -- Mammoth Mk. III move voice
    {"C3MMOC", 20, IN_NOVAR},  // VOC_C3MMOC -- Mammoth Mk. III move voice
    {"C3MMOD", 20, IN_NOVAR},  // VOC_C3MMOD -- Mammoth Mk. III move voice
    {"C3MMOE", 20, IN_NOVAR},  // VOC_C3MMOE -- Mammoth Mk. III move voice
    {"C3MMOF", 20, IN_NOVAR},  // VOC_C3MMOF -- Mammoth Mk. III move voice
    {"C3MATA", 20, IN_NOVAR},  // VOC_C3MATA -- Mammoth Mk. III attack voice
    {"C3MATB", 20, IN_NOVAR},  // VOC_C3MATB -- Mammoth Mk. III attack voice
    {"C3MATC", 20, IN_NOVAR},  // VOC_C3MATC -- Mammoth Mk. III attack voice
    {"C3MATD", 20, IN_NOVAR},  // VOC_C3MATD -- Mammoth Mk. III attack voice
    {"C3MATE", 20, IN_NOVAR},  // VOC_C3MATE -- Mammoth Mk. III attack voice
    {"C3MATF", 20, IN_NOVAR},  // VOC_C3MATF -- Mammoth Mk. III attack voice
    {"C3MGUN", 1, IN_NOVAR},  // VOC_C3MGUN -- Mammoth Mk. III cannon (random take)
    {"C3MPOD", 1, IN_NOVAR},  // VOC_C3MPOD -- Mammoth Mk. III rocket pods (random take)
    {"C3PSEA", 20, IN_NOVAR},  // VOC_C3PSEA -- Predator select voice
    {"C3PSEB", 20, IN_NOVAR},  // VOC_C3PSEB -- Predator select voice
    {"C3PSEC", 20, IN_NOVAR},  // VOC_C3PSEC -- Predator select voice
    {"C3PSED", 20, IN_NOVAR},  // VOC_C3PSED -- Predator select voice
    {"C3PSEE", 20, IN_NOVAR},  // VOC_C3PSEE -- Predator select voice
    {"C3PSEF", 20, IN_NOVAR},  // VOC_C3PSEF -- Predator select voice
    {"C3PMOA", 20, IN_NOVAR},  // VOC_C3PMOA -- Predator move voice
    {"C3PMOB", 20, IN_NOVAR},  // VOC_C3PMOB -- Predator move voice
    {"C3PMOC", 20, IN_NOVAR},  // VOC_C3PMOC -- Predator move voice
    {"C3PMOD", 20, IN_NOVAR},  // VOC_C3PMOD -- Predator move voice
    {"C3PMOE", 20, IN_NOVAR},  // VOC_C3PMOE -- Predator move voice
    {"C3PATA", 20, IN_NOVAR},  // VOC_C3PATA -- Predator attack voice
    {"C3PATB", 20, IN_NOVAR},  // VOC_C3PATB -- Predator attack voice
    {"C3PATC", 20, IN_NOVAR},  // VOC_C3PATC -- Predator attack voice
    {"C3PATD", 20, IN_NOVAR},  // VOC_C3PATD -- Predator attack voice
    {"C3PATE", 20, IN_NOVAR},  // VOC_C3PATE -- Predator attack voice
    {"C3PATF", 20, IN_NOVAR},  // VOC_C3PATF -- Predator attack voice
    {"C3PGUN", 1, IN_NOVAR},  // VOC_C3PGUN -- Predator cannon (random take)
    {"TSGATEDWN1", 5, IN_NOVAR},  // VOC_TS_GATEDWN1 -- TS gate lowering
    {"TSGATEUP1", 5, IN_NOVAR},   // VOC_TS_GATEUP1 -- TS gate rising
    {"TSLACHG2R", 5, IN_NOVAR},   // VOC_TSLACHG2R -- Tesla gate arcs winding down
    {"TSRKETINF1", 1, IN_NOVAR},  // VOC_TS_RKETINF1 -- TS Rocket Infantry bazooka
    {"TSLASTUR1", 1, IN_NOVAR},   // VOC_TS_LASTUR1 -- TS Laser Turret
    {"TSOBELRAY1", 1, IN_NOVAR},  // VOC_TS_OBELRAY1 -- TS Obelisk
    {"TSCYGUN1", 1, IN_NOVAR},    // VOC_TS_CYGUN1 -- TS Cyborg and Harpy guns
    {"TSSCRIN5B", 1, IN_NOVAR},   // VOC_TS_SCRIN5B -- TS Banshee and Cyborg Commando plasma
    {"TSOBELPOWR", 1, IN_NOVAR},  // VOC_TS_OBELPOWR -- TS Obelisk charging
    {"TSCLOAK5", 1, IN_NOVAR},    // VOC_TS_CLOAK5 -- TS cloak and uncloak
    {"TSREPAIR11", 1, IN_NOVAR},  // VOC_TS_REPAIR11 -- TS Repair Vehicle welding
    {"TFBAOCATT", 1, IN_NOVAR},   // VOC_R2_BAOCATT -- RA2 garrison fire (random take)

    // TS voice sets 22, 23 and 24: the Cyborg, Cyborg Commando and Mutant Hijacker (ts_voices_build.py SINGLES).
    {"TS22I000", 20, IN_NOVAR},   // VOC_TS_22I000
    {"TS22I002", 20, IN_NOVAR},   // VOC_TS_22I002
    {"TS22I006", 20, IN_NOVAR},   // VOC_TS_22I006
    {"TS22I008", 20, IN_NOVAR},   // VOC_TS_22I008
    {"TS22I010", 20, IN_NOVAR},   // VOC_TS_22I010
    {"TS22I012", 20, IN_NOVAR},   // VOC_TS_22I012
    {"TS22I014", 20, IN_NOVAR},   // VOC_TS_22I014
    {"TS22I016", 20, IN_NOVAR},   // VOC_TS_22I016
    {"TS22I018", 20, IN_NOVAR},   // VOC_TS_22I018
    {"TS22I020", 20, IN_NOVAR},   // VOC_TS_22I020
    {"TS23I000", 20, IN_NOVAR},   // VOC_TS_23I000
    {"TS23I002", 20, IN_NOVAR},   // VOC_TS_23I002
    {"TS23I004", 20, IN_NOVAR},   // VOC_TS_23I004
    {"TS23I006", 20, IN_NOVAR},   // VOC_TS_23I006
    {"TS23I008", 20, IN_NOVAR},   // VOC_TS_23I008
    {"TS23I010", 20, IN_NOVAR},   // VOC_TS_23I010
    {"TS23I012", 20, IN_NOVAR},   // VOC_TS_23I012
    {"TS23I014", 20, IN_NOVAR},   // VOC_TS_23I014
    {"TS23I016", 20, IN_NOVAR},   // VOC_TS_23I016
    {"TS23I018", 20, IN_NOVAR},   // VOC_TS_23I018
    {"TS23I020", 20, IN_NOVAR},   // VOC_TS_23I020
    {"TS23I022", 20, IN_NOVAR},   // VOC_TS_23I022
    {"TS24I000", 20, IN_NOVAR},   // VOC_TS_24I000
    {"TS24I002", 20, IN_NOVAR},   // VOC_TS_24I002
    {"TS24I004", 20, IN_NOVAR},   // VOC_TS_24I004
    {"TS24I006", 20, IN_NOVAR},   // VOC_TS_24I006
    {"TS24I008", 20, IN_NOVAR},   // VOC_TS_24I008
    {"TS24I010", 20, IN_NOVAR},   // VOC_TS_24I010
    {"TS24I012", 20, IN_NOVAR},   // VOC_TS_24I012
    {"TS24I014", 20, IN_NOVAR},   // VOC_TS_24I014
    {"TS24I016", 20, IN_NOVAR},   // VOC_TS_24I016
    {"TS24I018", 20, IN_NOVAR},   // VOC_TS_24I018
    {"TS24I020", 20, IN_NOVAR},   // VOC_TS_24I020
    {"TS24I022", 20, IN_NOVAR},   // VOC_TS_24I022
    {"TS24I024", 20, IN_NOVAR},   // VOC_TS_24I024

    // Firestorm voice set 60, the Cyborg Reaper (ts_voices_build.py FS_SINGLES), and its net and cry.
    {"TS60N100", 20, IN_NOVAR},   // VOC_TS_60N100
    {"TS60N102", 20, IN_NOVAR},   // VOC_TS_60N102
    {"TS60N104", 20, IN_NOVAR},   // VOC_TS_60N104
    {"TS60N106", 20, IN_NOVAR},   // VOC_TS_60N106
    {"TS60N108", 20, IN_NOVAR},   // VOC_TS_60N108
    {"TS60N110", 20, IN_NOVAR},   // VOC_TS_60N110
    {"TS60N112", 20, IN_NOVAR},   // VOC_TS_60N112
    {"TS60N114", 20, IN_NOVAR},   // VOC_TS_60N114
    {"TS60N116", 20, IN_NOVAR},   // VOC_TS_60N116
    {"TSFIREWEB1", 1, IN_NOVAR},  // VOC_TS_FIREWEB1
    {"TSSPIDDIE1", 1, IN_NOVAR},  // VOC_TS_SPIDDIE1
    {"TDMYES1", 10, IN_NOVAR}, // VOC_TD_MYES1
    {"TDMCOMND1", 10, IN_NOVAR}, // VOC_TD_MCOMND1
    {"TDMHELLO1", 10, IN_NOVAR}, // VOC_TD_MHELLO1
    {"TDMHMMM1", 10, IN_NOVAR}, // VOC_TD_MHMMM1
    {"TDMCOURSE1", 10, IN_NOVAR}, // VOC_TD_MCOURSE1
    {"TDMYESYES1", 10, IN_NOVAR}, // VOC_TD_MYESYES1
    {"TDMPLAN3", 10, IN_NOVAR}, // VOC_TD_MPLAN3
    {"TDMTIBER1", 10, IN_NOVAR}, // VOC_TD_MTIBER1
    {"TDDINOYES", 10, IN_NOVAR}, // VOC_TD_DINOYES
    {"TDDINOMOUT", 10, IN_NOVAR}, // VOC_TD_DINOMOUT
    {"TDDINOATK1", 10, IN_NOVAR}, // VOC_TD_DINOATK1
    {"TDDINODIE1", 10, IN_NOVAR}, // VOC_TD_DINODIE1
};

//
// External handlers. MBL 06.17.2019
//
extern void On_Sound_Effect(int sound_index, int variation, COORDINATE coord, int house);
// extern void On_Speech(int speech_index); MBL 02.06.2020
extern void On_Speech(int speech_index, HouseClass* house);
extern void On_Ping(const HouseClass* player_ptr, COORDINATE coord);

/***********************************************************************************************
 * Voc_From_Name -- Fetch VocType from ASCII name specified.                                   *
 *                                                                                             *
 *    This will find the corresponding VocType from the ASCII string specified. It does this   *
 *    by finding a root filename that matches the string.                                      *
 *                                                                                             *
 * INPUT:   name  -- Pointer to the ASCII string that will be converted into a VocType.        *
 *                                                                                             *
 * OUTPUT:  Returns with the VocType that matches the string specified. If no match could be   *
 *          found, then VOC_NONE is returned.                                                  *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   07/06/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
VocType Voc_From_Name(char const* name)
{
    if (name == NULL)
        return (VOC_NONE);

    for (VocType voc = VOC_FIRST; voc < VOC_COUNT; voc++) {
        if (stricmp(name, SoundEffectName[voc].Name) == 0) {
            return (voc);
        }
    }

    return (VOC_NONE);
}

/***********************************************************************************************
 * Voc_Name -- Fetches the name for the sound effect.                                          *
 *                                                                                             *
 *    This routine returns the descriptive name of the sound effect. Currently, this is just   *
 *    the root of the file name.                                                               *
 *                                                                                             *
 * INPUT:   voc   -- The VocType that the corresponding name is requested.                     *
 *                                                                                             *
 * OUTPUT:  Returns with a pointer to the text string the represents the sound effect.         *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   05/06/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
char const* Voc_Name(VocType voc)
{
    if (voc == VOC_NONE)
        return ("none");
    return (SoundEffectName[voc].Name);
}

/***********************************************************************************************
 * Sound_Effect -- Plays a sound effect in the tactical map.                                   *
 *                                                                                             *
 *    This routine is used when a sound effect occurs in the game world. It handles fading     *
 *    the sound according to distance.                                                         *
 *                                                                                             *
 * INPUT:   voc   -- The sound effect number to play.                                          *
 *                                                                                             *
 *          coord -- The world location that the sound originates from.                        *
 *                                                                                             *
 *          variation   -- This is the optional variation number to use when playing special   *
 *                         sound effects that have variations. For normal sound effects, this  *
 *                         parameter is ignored.                                               *
 *                                                                                             *
 *          house -- This specifies the optional house override value to use when playing      *
 *                   sound effects that have a variation. If not specified, then the current   *
 *                   player is examined for the house variation to use.                        *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   11/12/1994 JLB : Created.                                                                 *
 *   01/05/1995 JLB : Reduces sound more dramatically when off screen.                         *
 *   09/15/1996 JLB : Revamped volume logic.                                                   *
 *   11/01/1996 JLB : House override control.                                                  *
 *=============================================================================================*/
void Sound_Effect(VocType voc, COORDINATE coord, int variation, HousesType house)
{
#ifdef REMASTER_BUILD
    //
    // Intercept sound effect calls. MBL 06.17.2019
    //
    On_Sound_Effect((int)voc, variation, coord, (int)house);

#else
    CELL cell_pos = 0;
    int pan_value;

    if (Debug_Quiet || Options.Volume == 0 || voc == VOC_NONE || !SoundOn || SampleType == SAMPLE_NONE) {
        return;
    }
    if (coord) {
        cell_pos = Coord_Cell(coord);
    }

    fixed volume = 1;
    pan_value = 0;
    if (coord && !Map.In_View(cell_pos)) {
        int distance = Distance(coord, Map.TacticalCoord) / CELL_LEPTON_W;
        fixed dfixed = fixed(distance, 128 + 64);
        dfixed.Sub_Saturate(1);
        volume = fixed(1) - dfixed;

        pan_value = Cell_X(cell_pos);
        pan_value -= Coord_XCell(Map.TacticalCoord) + (Lepton_To_Cell(Map.TacLeptonWidth) / 2);
        if (ABS(pan_value) > Lepton_To_Cell(Map.TacLeptonWidth / 2)) {
            pan_value *= 0x8000;
            pan_value /= (MAP_CELL_W >> 2);
            pan_value = Bound(pan_value, -0x7FFF, 0x7FFF);
        } else {
            pan_value = 0;
        }
    }

    Sound_Effect(voc, volume, variation, pan_value, house);
#endif
}

/***********************************************************************************************
 * Sound_Effect -- General purpose sound player.                                               *
 *                                                                                             *
 *    This is used for general purpose sound effects. These are sounds that occur outside      *
 *    of the game world. They do not have a corresponding game world location as their source. *
 *                                                                                             *
 * INPUT:   voc      -- The sound effect number to play.                                       *
 *                                                                                             *
 *          volume   -- The volume to assign to this sound effect.                             *
 *                                                                                             *
 *          variation   -- This is the optional variation number to use when playing special   *
 *                         sound effects that have variations. For normal sound effects, this  *
 *                         parameter is ignored.                                               *
 *                                                                                             *
 *          house -- This specifies the optional house override value to use when playing      *
 *                   sound effects that have a variation. If not specified, then the current   *
 *                   player is examined for the house variation to use.                        *
 *                                                                                             *
 * OUTPUT:  Returns with the sound handle (-1 if no sound was played).                         *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   11/12/1994 JLB : Created.                                                                 *
 *   11/12/1994 JLB : Handles cache logic.                                                     *
 *   05/04/1995 JLB : Variation adjustments.                                                   *
 *   11/01/1996 JLB : House override control.                                                  *
 *=============================================================================================*/
int Sound_Effect(VocType voc, fixed volume, int variation, signed short pan_value, HousesType house)
{
#ifdef REMASTER_BUILD
    //
    // Intercept sound effect calls. MBL 06.17.2019
    //
    pan_value;
    COORDINATE coord = 0;
    On_Sound_Effect((int)voc, variation, coord, (int)house);
#else
    char name[_MAX_FNAME + _MAX_EXT]; // Working filename of sound effect.

    if (Debug_Quiet || Options.Volume == 0 || voc == VOC_NONE || !SoundOn || SampleType == SAMPLE_NONE) {
        return (-1);
    }

    /*
	**	Alter the volume according to the game volume setting.
	*/
    volume = volume * Options.Volume;

    /*
	**	Fetch a pointer to the sound effect data. Modify the sound as appropriate and desired.
	*/
    char const* ext = ".AUD";
    if (SoundEffectName[voc].Where == IN_VAR) {

        /*
		**	If there is no forced house, then use the current player
		**	act like house.
		*/
        if (house == HOUSE_NONE) {
            house = PlayerPtr->ActLike;
        }

        /*
		**	Change the extension based on the variation and house accent requested.
		*/
        if (((1 << house) & HOUSEF_ALLIES) != 0) {

            /*
			**	For infantry, use a variation on the response. For vehicles, always
			**	use the vehicle response table.
			*/
            if (variation < 0) {
                if (ABS(variation) % 2) {
                    ext = ".V00";
                } else {
                    ext = ".V02";
                }
            } else {
                if (variation % 2) {
                    ext = ".V01";
                } else {
                    ext = ".V03";
                }
            }
        } else {
            if (variation < 0) {
                if (ABS(variation) % 2) {
                    ext = ".R00";
                } else {
                    ext = ".R02";
                }
            } else {
                if (variation % 2) {
                    ext = ".R01";
                } else {
                    ext = ".R03";
                }
            }
        }
    }
    _makepath(name, NULL, NULL, SoundEffectName[voc].Name, ext);
    void const* ptr = MFCD::Retrieve(name);

    /*
	**	If the sound data pointer is not null, then presume that it is valid.
	*/
    if (ptr != NULL) {
        volume.Sub_Saturate(1);
        return (Play_Sample(ptr, SoundEffectName[voc].Priority * volume, volume * 256, pan_value));
    }
#endif

    return (-1);
}

/*
**	This elaborates all the EVA speech voices.
*/
/*static PG*/ char const* Speech[VOX_COUNT] = {
    "MISNWON1",   //	VOX_ACCOMPLISHED					mission accomplished
    "MISNLST1",   //	VOX_FAIL								your mission has failed
    "PROGRES1",   //	VOX_NO_FACTORY						unable to comply, building in progress
    "CONSCMP1",   //	VOX_CONSTRUCTION					construction complete
    "UNITRDY1",   //	VOX_UNIT_READY						unit ready
    "NEWOPT1",    //	VOX_NEW_CONSTRUCT					new construction options
    "NODEPLY1",   //	VOX_DEPLOY							cannot deploy here
    "STRCKIL1",   //	VOX_STRUCTURE_DESTROYED,		structure destroyed
    "NOPOWR1",    //	VOX_INSUFFICIENT_POWER,			insufficient power
    "NOFUNDS1",   //	VOX_NO_CASH							insufficient funds
    "BCT1",       //	VOX_CONTROL_EXIT					battle control terminated
    "REINFOR1",   //	VOX_REINFORCEMENTS				reinforcements have arrived
    "CANCLD1",    //	VOX_CANCELED						canceled
    "ABLDGIN1",   //	VOX_BUILDING						building
    "LOPOWER1",   //	VOX_LOW_POWER						low power
    "NOFUNDS1",   //	VOX_NEED_MO_MONEY					insufficent funds
    "BASEATK1",   //	VOX_BASE_UNDER_ATTACK			our base is under attack
    "NOBUILD1",   //	VOX_UNABLE_TO_BUILD				unable to build more
    "PRIBLDG1",   //	VOX_PRIMARY_SELECTED				primary building selected
#ifdef FIXIT_CSII //	checked - ajw 9/28/98
#ifdef ENGLISH
    "TANK01", // VOX_MADTANK_DEPLOYED				M.A.D. Tank Deployed
#else
    "none",
#endif
#else
    "none",
#endif
    "none",     //	VOX_SOVIET_CAPTURED				Allied building captured
    "UNITLST1", // VOX_UNIT_LOST						unit lost
    "SLCTTGT1", // VOX_SELECT_TARGET					select target
    "ENMYAPP1", //	VOX_PREPARE							enemy approaching
    "SILOND1",  //	VOX_NEED_MO_CAPACITY				silos needed
    "ONHOLD1",  //	VOX_SUSPENDED						on hold
    "REPAIR1",  //	VOX_REPAIRING						repairing
    "none",     "none",
    "AUNITL1", //	VOX_AIRCRAFT_LOST					airborne unit lost
    "none",
    "AAPPRO1",  //	VOX_ALLIED_FORCES_APPROACHING	allied forces approaching
    "AARRIVE1", // VOX_ALLIED_APPROACHING			allied reinforcements have arrived
    "none",     "none",
    "BLDGINF1", // VOX_BUILDING_INFILTRATED		building infiltrated
    "CHROCHR1", // VOX_CHRONO_CHARGING				chronosphere charging
    "CHRORDY1", // VOX_CHRONO_READY					chronosphere ready
    "CHROYES1", // VOX_CHRONO_TEST					chronosphere test successful
    "CMDCNTR1", //	VOX_HQ_UNDER_ATTACK				command center under attack
    "CNTLDED1", //	VOX_CENTER_DEACTIVATED			control center deactivated
    "CONVYAP1", //	VOX_CONVOY_APPROACHING			convoy approaching
    "CONVLST1", // VOX_CONVOY_UNIT_LOST				convoy unit lost
    "XPLOPLC1", //	VOX_EXPLOSIVE_PLACED				explosive charge placed
    "CREDIT1",  // VOX_MONEY_STOLEN					credits stolen
    "NAVYLST1", // VOX_SHIP_LOST						naval unit lost
    "SATLNCH1", //	VOX_SATALITE_LAUNCHED			satalite launched
    "PULSE1",   //	VOX_SONAR_AVAILABLE				sonar pulse available
    "none",
    "SOVFAPP1", //	VOX_SOVIET_FORCES_APPROACHING	soviet forces approaching
    "SOVREIN1", // VOX_SOVIET_REINFROCEMENTS		soviet reinforcements have arrived
    "TRAIN1",   //	VOX_TRAINING						training
    "AREADY1",  //	VOX_ABOMB_READY
    "ALAUNCH1", //	VOX_ABOMB_LAUNCH
    "AARRIVN1", //	VOX_ALLIES_N
    "AARRIVS1", //	VOX_ALLIES_S
    "AARIVE1",  //	VOX_ALLIES_E
    "AARRIVW1", //	VOX_ALLIES_W
    "1OBJMET1", //	VOX_OBJECTIVE1
    "2OBJMET1", //	VOX_OBJECTIVE2
    "3OBJMET1", //	VOX_OBJECTIVE3
    "IRONCHG1", //	VOX_IRON_CHARGING
    "IRONRDY1", //	VOX_IRON_READY
    "KOSYRES1", //	VOX_RESCUED
    "OBJNMET1", //	VOX_OBJECTIVE_NOT
    "FLAREN1",  //	VOX_SIGNAL_N
    "FLARES1",  //	VOX_SIGNAL_S
    "FLAREE1",  //	VOX_SIGNAL_E
    "FLAREW1",  //	VOX_SIGNAL_W
    "SPYPLN1",  //	VOX_SPY_PLANE
    "TANYAF1",  //	VOX_FREED
    "ARMORUP1", //	VOX_UPGRADE_ARMOR
    "FIREPO1",  //	VOX_UPGRADE_FIREPOWER
    "UNITSPD1", //	VOX_UPGRADE_SPEED
    "MTIMEIN1", //	VOX_MISSION_TIMER
    "UNITFUL1", //	VOX_UNIT_FULL
    "UNITREP1", //	VOX_UNIT_REPAIRED
    "40MINR",   //	VOX_TIME_40
    "30MINR",   //	VOX_TIME_30
    "20MINR",   //	VOX_TIME_20
    "10MINR",   //	VOX_TIME_10
    "5MINR",    //	VOX_TIME_5
    "4MINR",    //	VOX_TIME_4
    "3MINR",    //	VOX_TIME_3
    "2MINR",    //	VOX_TIME_2
    "1MINR",    //	VOX_TIME_1
    "TIMERNO1", //	VOX_TIME_STOP
    "UNITSLD1", //	VOX_UNIT_SOLD
    "TIMERGO1", //	VOX_TIMER_STARTED
    "TARGRES1", //	VOX_TARGET_RESCUED
    "TARGFRE1", //	VOX_TARGET_FREED
    "TANYAR1",  //	VOX_TANYA_RESCUED
    "STRUSLD1", //	VOX_STRUCTURE_SOLD
    "SOVFORC1", //	VOX_SOVIET_FORCES_FALLEN
    "SOVEMP1",  //	VOX_SOVIET_SELECTED
    "SOVEFAL1", //	VOX_SOVIET_EMPIRE_FALLEN
    "OPTERM1",  //	VOX_OPERATION_TERMINATED
    "OBJRCH1",  //	VOX_OBJECTIVE_REACHED
    "OBJNRCH1", //	VOX_OBJECTIVE_NOT_REACHED
    "OBJMET1",  //	VOX_OBJECTIVE_MET
    "MERCR1",   //	VOX_MERCENARY_RESCUED
    "MERCF1",   //	VOX_MERCENARY_FREED
    "KOSYFRE1", //	VOX_KOSOYGEN_FREED
    "FLARE1",   //	VOX_FLARE_DETECTED
    "COMNDOR1", //	VOX_COMMANDO_RESCUED
    "COMNDOF1", //	VOX_COMMANDO_FREED
    "BLDGPRG1", //	VOX_BUILDING_IN_PROGRESS
    "ATPREP1",  //	VOX_ATOM_PREPPING
    "ASELECT1", //	VOX_ALLIED_SELECTED
    "APREP1",   //	VOX_ABOMB_PREPPING
    "ATLNCH1",  //	VOX_ATOM_LAUNCHED
    "AFALLEN1", //	VOX_ALLIED_FORCES_FALLEN
    "AAVAIL1",  //	VOX_ABOMB_AVAILABLE
    "AARRIVE1", //	VOX_ALLIED_REINFORCEMENTS
    "SAVE1",    //	VOX_MISSION_SAVED
    "LOAD1",    //	VOX_MISSION_LOADED
    // TF: Tiberian-era EVA lines, each registered as RAC/RAR_SFX_<NAME> in the mod's SFXEVENTSLOCALIZED.XML.
    "TDGDIDEAD1", // VOX_TD_DEAD_GDI       (TD "GDI unit destroyed")
    "TDNODDEAD1", // VOX_TD_DEAD_NOD       (TD "Nod unit destroyed")
    "TDCIVDEAD1", // VOX_TD_DEAD_CIV       (TD "civilian killed")
    "TDINCOME1",  // VOX_TD_INCOMING_MISSILE
    "TDENEMYA",   // VOX_TD_ENEMY_PLANES   (TD "enemy planes approaching")
    "TDNUKE1",    // VOX_TD_INCOMING_NUKE
    "TDNODCAPT1", // VOX_TD_NOD_CAPTURED   (TD "Nod building captured")
    "TDGDICAPT1", // VOX_TD_GDI_CAPTURED
    "TDIONCHRG1", // VOX_TD_ION_CHARGING   (Ion Cannon charging)
    "TDIONREDY1", // VOX_TD_ION_READY
    "TDNUKAVAIL", // VOX_TD_NUKE_AVAILABLE
    "TDNUKLNCH1", // VOX_TD_NUKE_LAUNCHED
    "TDSTRCLOST", // VOX_TD_STRUCTURE_LOST
    "TDNEEDHARV", // VOX_TD_NEED_HARVESTER
    "TDAIRREDY1", // VOX_TD_AIRSTRIKE_READY
    "TDNOREDY1",  // VOX_TD_NOT_READY
    "TDESTRUCX",  // VOX_TD_ENEMY_STRUCTURE
    "TDGSTRUC1",  // VOX_TD_GDI_STRUCTURE
    "TDNSTRUC1",  // VOX_TD_NOD_STRUCTURE
    "TDENMYUNIT", // VOX_TD_ENEMY_UNIT
    "TSEMPREADY", // VOX_TS_EMP_READY      (TS "E.M. pulse cannon ready")
    "TSCLOAKDET", // VOX_TS_CLOAKED_DETECTED (TS "cloaked unit detected")
    "TSSUBDET",   // VOX_TS_SUBTERRANEAN_DETECTED (TS "subterranean unit detected")
    "TSFSREADY",  // VOX_TS_FIRESTORM_READY (TS "Firestorm defense ready")
    "TSFSOFFLN",  // VOX_TS_FIRESTORM_OFFLINE (TS "Firestorm defense offline")
    "TSMLTREADY", // VOX_TS_MULTI_MISSILE_READY (TS "cluster missile ready")
    "TSMISLDET",  // VOX_TS_MISSILE_LAUNCH_DETECTED (TS "missile launch detected")
};

static VoxType CurrentVoice = VOX_NONE;

// TF: the TD EVA sample for each VoxType, spoken for GDI and Nod. On a NULL slot they speak Speech[]'s line only
// if it is a TD one, else nothing: a TD side never hears the RA announcer (On_Speech).
char const* SpeechTD[VOX_COUNT] = {NULL};

void Init_SpeechTD(void)
{
    static bool inited = false;
    if (inited) return;
    inited = true;

    SpeechTD[VOX_ACCOMPLISHED]       = "TDACCOM1";
    SpeechTD[VOX_FAIL]               = "TDFAIL1";
    SpeechTD[VOX_NO_FACTORY]         = "TDBLDG1";
    SpeechTD[VOX_CONSTRUCTION]       = "TDCONSTRU1";
    SpeechTD[VOX_UNIT_READY]         = "TDUNITREDY";
    SpeechTD[VOX_NEW_CONSTRUCT]      = "TDNEWOPT1";
    SpeechTD[VOX_DEPLOY]             = "TDDEPLOY1";
    SpeechTD[VOX_NO_CASH]            = "TDNOCASH1";
    SpeechTD[VOX_CONTROL_EXIT]       = "TDBATLCON1";
    SpeechTD[VOX_REINFORCEMENTS]     = "TDREINFOR1";
    SpeechTD[VOX_CANCELED]           = "TDCANCEL1";
    SpeechTD[VOX_BUILDING]           = "TDBLDGING1";
    SpeechTD[VOX_TRAINING]           = "TDBLDGING1"; // TD has no "Training": it says "Building" for units too
    SpeechTD[VOX_LOW_POWER]          = "TDLOPOWER1";
    SpeechTD[VOX_INSUFFICIENT_POWER] = "TDNOPOWER1";
    SpeechTD[VOX_NEED_MO_MONEY]      = "TDMOCASH1";
    SpeechTD[VOX_BASE_UNDER_ATTACK]  = "TDBASEATK1";
    SpeechTD[VOX_UNABLE_TO_BUILD]    = "TDNOBUILD1";
    SpeechTD[VOX_PRIMARY_SELECTED]   = "TDPRIBLDG1";
    SpeechTD[VOX_UNIT_LOST]          = "TDUNITLOST";
    SpeechTD[VOX_SELECT_TARGET]      = "TDSELECT1";
    SpeechTD[VOX_PREPARE]            = "TDENMYAPP1";
    SpeechTD[VOX_NEED_MO_CAPACITY]   = "TDSILOS1";
    SpeechTD[VOX_SUSPENDED]          = "TDONHOLD1";
    SpeechTD[VOX_REPAIRING]          = "TDREPAIR1";
    SpeechTD[VOX_STRUCTURE_SOLD]     = "TDSTRUSLD1";
    SpeechTD[VOX_STRUCTURE_DESTROYED] = "TDSTRCLOST";
    SpeechTD[VOX_ABOMB_READY]        = "TDNUKAVAIL";
    SpeechTD[VOX_ABOMB_LAUNCH]       = "TDNUKLNCH1";
    SpeechTD[VOX_AIRCRAFT_LOST]      = "TDUNITLOST"; // TD has one "unit lost" for every arm
    SpeechTD[VOX_SHIP_LOST]          = "TDUNITLOST";
    SpeechTD[VOX_HQ_UNDER_ATTACK]    = "TDBASEATK1";
}

// TF: TS GDI's own EVA sample for each VoxType; a NULL slot is silence. The samples are bundled WAVs registered
// in the mod's loose SFXEVENTSLOCALIZED.XML.
char const* SpeechTS[VOX_COUNT] = {NULL};

void Init_SpeechTS(void)
{
    static bool inited = false;
    if (inited)
        return;
    inited = true;

    SpeechTS[VOX_ACCOMPLISHED]       = "TSACCOM1";
    SpeechTS[VOX_FAIL]               = "TSFAIL1";
    SpeechTS[VOX_NO_FACTORY]         = "TSNOFACT1";
    SpeechTS[VOX_CONSTRUCTION]       = "TSCONSTRU1";
    SpeechTS[VOX_UNIT_READY]         = "TSUNITREDY";
    SpeechTS[VOX_NEW_CONSTRUCT]      = "TSNEWOPT1";
    SpeechTS[VOX_DEPLOY]             = "TSDEPLOY1";
    SpeechTS[VOX_STRUCTURE_DESTROYED] = "TSSTRCLOST";
    SpeechTS[VOX_NO_CASH]            = "TSNOCASH1";
    SpeechTS[VOX_NEED_MO_MONEY]      = "TSNOCASH1"; // TS has one "insufficient funds"
    SpeechTS[VOX_CONTROL_EXIT]       = "TSBATLCON1";
    SpeechTS[VOX_REINFORCEMENTS]     = "TSREINFOR1";
    SpeechTS[VOX_CANCELED]           = "TSCANCEL1";
    SpeechTS[VOX_BUILDING]           = "TSBLDGING1";
    SpeechTS[VOX_TRAINING]           = "TSTRAIN1";
    SpeechTS[VOX_LOW_POWER]          = "TSLOPOWER1";
    SpeechTS[VOX_INSUFFICIENT_POWER] = "TSLOPOWER1"; // TS warns on low power only
    SpeechTS[VOX_BASE_UNDER_ATTACK]  = "TSBASEATK1";
    SpeechTS[VOX_HQ_UNDER_ATTACK]    = "TSBASEATK1";
    SpeechTS[VOX_PRIMARY_SELECTED]   = "TSPRIBLDG1";
    SpeechTS[VOX_UNIT_LOST]          = "TSUNITLOST";
    SpeechTS[VOX_AIRCRAFT_LOST]      = "TSUNITLOST"; // one "unit lost" for every arm
    SpeechTS[VOX_SHIP_LOST]          = "TSUNITLOST";
    SpeechTS[VOX_SELECT_TARGET]      = "TSSELECT1";
    SpeechTS[VOX_NEED_MO_CAPACITY]   = "TSSILOS1";
    SpeechTS[VOX_SUSPENDED]          = "TSONHOLD1";
    SpeechTS[VOX_REPAIRING]          = "TSREPAIR1";
    SpeechTS[VOX_STRUCTURE_SOLD]     = "TSSTRUSLD1";
    SpeechTS[VOX_UNIT_REPAIRED]      = "TSUNITREPD";
    SpeechTS[VOX_TS_EMP_READY]       = "TSEMPREADY";
    SpeechTS[VOX_TS_CLOAKED_DETECTED] = "TSCLOAKDET";
    SpeechTS[VOX_TS_SUBTERRANEAN_DETECTED] = "TSSUBDET";
    SpeechTS[VOX_TS_FIRESTORM_READY] = "TSFSREADY";
    SpeechTS[VOX_TS_FIRESTORM_OFFLINE] = "TSFSOFFLN";
    SpeechTS[VOX_TS_MULTI_MISSILE_READY] = "TSMLTREADY";
    SpeechTS[VOX_TS_MISSILE_LAUNCH_DETECTED] = "TSMISLDET";
}

// TF: TS Nod's CABAL for each VoxType: the same lines as SpeechTS[] in CABAL's recordings, named CBL<line>
// (scripts/ts_eva_build.py); a NULL slot is silence.
char const* SpeechCABAL[VOX_COUNT] = {NULL};

// Names each CABAL slot CBL plus its SpeechTS[] name after the TS prefix that every SpeechTS[] name carries.
void Init_SpeechCABAL(void)
{
    static char names[VOX_COUNT][16];
    static bool inited = false;
    if (inited)
        return;
    inited = true;

    Init_SpeechTS();
    for (int i = 0; i < VOX_COUNT; i++) {
        if (SpeechTS[i] != NULL) {
            snprintf(names[i], sizeof(names[i]), "CBL%s", SpeechTS[i] + 2);
            SpeechCABAL[i] = names[i];
        }
    }
}

// TF: Allied and Soviet names for RA EVA lines whose stock sample is a silent stub, muting the launcher's own
// faction-blind auto-fire; they name loose copies the DLL speaks mid-game. NULL keeps Speech[]'s name.
char const* SpeechRAO[VOX_COUNT] = {NULL};

void Init_SpeechRAO(void)
{
    static bool inited = false;
    if (inited)
        return;
    inited = true;

    SpeechRAO[VOX_STRUCTURE_SOLD] = "RAOSTRUSLD1";
}

/***********************************************************************************************
 * Speech_Name -- Fetches the name for the voice specified.                                    *
 *                                                                                             *
 *    Use this routine to fetch the ASCII name of the speech id specified. Typical use of this *
 *    would be to build a displayable list of the speech types. The trigger system uses this   *
 *    so that a speech type can be selected.                                                   *
 *                                                                                             *
 * INPUT:   speech   -- The speech type id to convert to ASCII string.                         *
 *                                                                                             *
 * OUTPUT:  Returns with a pointer to the speech ASCII representation of the speech id type.   *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   06/01/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
char const* Speech_Name(VoxType speech)
{
    if (speech == VOX_NONE)
        return ("none");
    return (Speech[speech]);
}

/***********************************************************************************************
 * Speak -- Computer speaks to the player.                                                     *
 *                                                                                             *
 *    This routine is used to have the game computer (EVA) speak to the player.                *
 *                                                                                             *
 * INPUT:   voice -- The voice number to speak (see defines.h).                                *
 *                                                                                             *
 * OUTPUT:  Returns with the handle of the playing speech (-1 if no voice started).            *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   11/12/1994 JLB : Created.                                                                 *
 *=============================================================================================*/
// void Speak(VoxType voice) // MBL 02.06.2020
void Speak(VoxType voice, HouseClass* house, COORDINATE coord)
{
#ifdef REMASTER_BUILD
    // MBL 06.17.2019
    if (voice == VOX_NONE) {
        return;
    }

    //
    // Intercept speech calls. MBL 06.17.2019
    //

    // On_Speech((int)voice); // MBL 02.06.2020
    On_Speech((int)voice, house);
    if (coord) {
        On_Ping(house, coord);
    }
#else
    if (!Debug_Quiet && Options.Volume != 0 && SampleType != 0 && voice != VOX_NONE && voice != SpeakQueue
        && voice != CurrentVoice && SpeakQueue == VOX_NONE) {
        SpeakQueue = voice;
        Speak_AI();
    }
#endif
}

/***********************************************************************************************
 * Speak_AI -- Handles starting the EVA voices.                                                *
 *                                                                                             *
 *    This starts the EVA voice talking as well. If there is any speech request in the queue,  *
 *    it will be started when the current voice is finished. Call this routine as often as     *
 *    possible (once per game tick is sufficient).                                             *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   12/27/1994 JLB : Created.                                                                 *
 *   10/11/1996 JLB : Handles multiple speech buffers.                                         *
 *=============================================================================================*/
void Speak_AI(void)
{
// MBL 06.17.2019 KO
#ifndef REMASTER_BUILD
    static int _index = 0;
    if (Debug_Quiet || SampleType == 0)
        return;

    if (!Is_Sample_Playing(SpeechBuffer[_index])) {
        CurrentVoice = VOX_NONE;
        if (SpeakQueue != VOX_NONE) {

            /*
			**	Try to find a previously loaded copy of the EVA speech in one of the
			**	speech buffers.
			*/
            void const* speech = NULL;
            for (int index = 0; index < ARRAY_SIZE(SpeechRecord); index++) {
                if (SpeechRecord[index] == SpeakQueue)
                    break;
            }

            /*
			**	If a previous copy could not be located, then load the requested
			**	voice into the oldest buffer available.
			*/
            if (speech == NULL) {
                _index = (_index + 1) % ARRAY_SIZE(SpeechRecord);

                char name[_MAX_FNAME + _MAX_EXT];

                _makepath(name, NULL, NULL, Speech[SpeakQueue], ".AUD");
                CCFileClass file(name);
                if (file.Is_Available() && file.Read(SpeechBuffer[_index], SPEECH_BUFFER_SIZE)) {
                    speech = SpeechBuffer[_index];
                    SpeechRecord[_index] = SpeakQueue;
                }
            }

            /*
			**	Since the speech file was loaded, play it.
			*/
            if (speech != NULL) {
                Play_Sample(speech, 254, Options.Volume * 256);
                CurrentVoice = SpeakQueue;
            }

            SpeakQueue = VOX_NONE;
        }
    }
#endif
#ifdef REMASTER_BUILD
    // MBL 06.18.2019
    if (SpeakQueue != VOX_NONE) {
        // On_Speech((int)SpeakQueue); // MBL 02.06.2020
        On_Speech((int)SpeakQueue, NULL);
        SpeakQueue = VOX_NONE;
    }
#endif
}

/***********************************************************************************************
 * Stop_Speaking -- Forces the EVA voice to stop talking.                                      *
 *                                                                                             *
 *    Use this routine to immediately stop the EVA voice from speaking. It also clears out     *
 *    the pending voice queue.                                                                 *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   12/27/1994 JLB : Created.                                                                 *
 *=============================================================================================*/
void Stop_Speaking(void)
{
    SpeakQueue = VOX_NONE;
    Stop_Sample_Playing(SpeechBuffer);
}

/***********************************************************************************************
 * Is_Speaking -- Checks to see if the eva voice is still playing.                             *
 *                                                                                             *
 *    Call this routine when the EVA voice being played needs to be checked. A typical use     *
 *    of this would be when some action needs to be delayed until the voice has finished --    *
 *    say the end of the game.                                                                 *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  bool; Is the EVA voice still playing?                                              *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   03/12/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
bool Is_Speaking(void)
{
    Speak_AI();
    if (!Debug_Quiet && SampleType != 0 && (SpeakQueue != VOX_NONE || Is_Sample_Playing(SpeechBuffer))) {
        return (true);
    }
    return (false);
}
