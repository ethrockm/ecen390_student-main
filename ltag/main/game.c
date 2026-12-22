#include <stdbool.h>
#include <string.h> // memset
#include <stdint.h>

#include "esp_timer.h" // esp_timer_get_time, for alternate lockout timer
#include "driver/gpio.h"

#include "invincibilityTimer.h"
#include "lockoutTimer.h"
#include "config.h"
#include "hw.h"
#include "panel.h"
#include "histogram.h"
#include "detector.h"
#include "filter.h"
#include "hitLedTimer.h"
#include "shot.h"
#include "trigger.h"
#include "tx.h"
#include "rx.h"
#include "sound.h"
#include "neo.h"
#include "lcd.h"
#include "hapticTimer.h"
// Sound Files
#include "bcFire.h"
#include "clipEmpty.h"
#include "gameBoyStartup.h"
#include "gameOver.h"
#include "ouch.h"
#include "pacmanDeath.h"
#include "powerUp.h"
#include "screamAndDie.h"



//***********TO-DO*************
// 


// If defined, enables alternate lockout timer.
// Remove when lockoutTimer is implemented.
#define ALT_LOCKOUT 1
#define EP3(x) ((x)*1000)
#define DEFAULT_CH 1
#define DEFAULT_VOL 10
#define DEFAULT_THRESH 64
#define STARTING_LIVES 3
#define HITS_PER_LIFE 5
#define VOLUME_INCREMENT 10
#define HAPTIC_MOTOR_GPIO_PIN_FIRST 8
#define HAPTIC_MOTOR_GPIO_PIN_SECOND 47
#define MAX_THRESH_FAC (1<<16)
#define PIXEL_SZ 3 // how many colors
#define PIXEL_CNT 4 // how many leds
#define FULL_COLOR 255
#define HALF_COLOR 128
#define QUARTER_COLOR 64
#define CYAN_GREEN 156
#define CYAN_BLUE 209
#define COLOR_RGB 3 // Three values in meaning r, g, b
#define PREDEFINED_COLORS 12 // We have an order set of 12 colors
#define SHOT_X_POS 15
#define SHOT_W_POS 5
#define HIT_X_POS 8
#define HIT_W_POS 4
#define LIVES_W_POS 5
#define MAX_VOLUME 100
#define MAG_SHOTS 15
#define RELOAD_TIME 2000

//define statements for panel
#define PANEL_TX_W 4
#define PANEL_TX_X 0
#define PANEL_TX_Y 0
#define PANEL_CH_W 2
#define PANEL_CH_X 5
#define PANEL_CH_Y 0
#define PANEL_VOL_W 3
#define PANEL_VOL_X 8
#define PANEL_VOL_Y 0
#define PANEL_THRESH_W 6
#define PANEL_THRESH_X 14
#define PANEL_THRESH_Y 0

//LED Colors
static uint8_t blue_led[COLOR_RGB] = {0, 0, FULL_COLOR}; // blue
static uint8_t red_led[COLOR_RGB] = {QUARTER_COLOR,  0,  0}; //red
static uint8_t green_led[COLOR_RGB] = {0, FULL_COLOR, 0}; // green
static uint8_t cyan_led[COLOR_RGB] = {0, CYAN_GREEN, CYAN_BLUE}; //cyan
static uint8_t magenta_led[COLOR_RGB] = {HALF_COLOR, 0, HALF_COLOR}; //magenta
static uint8_t yellow_led[COLOR_RGB] = {FULL_COLOR, FULL_COLOR, 0}; //yellow
static uint8_t white_led[COLOR_RGB] = {FULL_COLOR, FULL_COLOR, FULL_COLOR}; //white
static uint8_t pixels_hit[] = {FULL_COLOR,  0,  0}; // red

// Default values for team LED colors
const static uint8_t *defaultLightColors[PREDEFINED_COLORS] = {
      blue_led,    green_led,  magenta_led,  cyan_led,
      yellow_led, yellow_led, blue_led,    red_led,
      green_led,   white_led,  blue_led,    red_led
};


static const uint16_t play_freq[FILTER_CHANNELS] = CONFIG_PLAY_FREQ;
static uint8_t pixels_player[PREDEFINED_COLORS]; 
static uint16_t hit_count[FILTER_CHANNELS];
static bool hit_up; // Hit histogram update flag

static bool alive;


//---------------------------------------------------------------------------//
// START TESTSHOOTER.C
// Display Panel Code:
// Each panel consists of two rows of characters, the first for the heading,
// and the second for the value. With a font size of 2, the laser tag unit
// display can accommodate 20 characters per row. The panel location and
// block dimensions are specified by x, y, and w. The height is always 2.

/*
   00000000001111111111
   01234567890123456789
  |--------------------
0 |  TX CH VOL   THRESH
1 |xxxx  c vvv    ttttt
2 |LIVES   HITS   SHOTS
3 |    l     hh      ss
4 |Histogram Area ...
*/

static void fill_all(uint8_t pixels[], const uint8_t color[]){
    //for loop to go through all pixels passed through
    for(uint32_t i = 0; i < PIXEL_CNT; i++){
        //assign colors
		pixels[i * PIXEL_SZ + 0] = color[1];
		pixels[i * PIXEL_SZ + 1] = color[0];
		pixels[i * PIXEL_SZ + 2] = color[2];
	}
}


enum {TX_SHOT, TX_ON};
//tx mode contstant shot
static char *tx_mode[] = {"shot", "on"};



// Selection state enum
typedef enum {
	STATE_SETUP,
	STATE_PLAYING
} game_state_t;

static game_state_t current_state = STATE_SETUP;
static int32_t trigger_hold_ticks = 0;
#define TRIGGER_HOLD_TARGET_TICKS (2000 / 50) // Assuming 50ms tick period, or check time duration

// Control panel names for setup screen (Team/CH and Volume only)
typedef enum {SETUP_CH, SETUP_VOL} setup_sel_e;
static setup_sel_e setup_sel = SETUP_CH;
static panel_t setup_panels[] = {
	{
		.head = "TEAM",
		.x = 0, .y = 0, .w = 4,
		.t = P_INT,
		.u.i = DEFAULT_CH,
		.sel = true,
	},
	{
		.head = "VOL",
		.x = 6, .y = 0, .w = 4,
		.t = P_INT,
		.u.i = DEFAULT_VOL,
		.sel = false,
	}
};

typedef enum {TX, CH, VOL, THRESH} ctl_e; // Control panel names
static ctl_e c_sel; // Control select
static panel_t ctl[] = { // Control variables

typedef enum {LIVES, HITS, SHOTS} sts_e; // Status panel names
static panel_t sts[] = { // Status variables
	{
		//variables for lives
		 .head = "LIVES",
		 .x = 0, .y = 2, .w = LIVES_W_POS,
		 .t = P_INT,
	     .u.i = STARTING_LIVES,
	},
	{
		//variables for hits
		.head = "HITS",
		.x = HIT_X_POS, .y = 2, .w = HIT_W_POS,
		.t = P_INT,
		.u.i = 0,
	},
	{
		//variables for shots
		.head = "SHOTS",
		.x = SHOT_X_POS, .y = 2, .w = SHOT_W_POS,
		.t = P_INT,
		.u.i = 0,
	},
};
//---------------------------------------------------------------------------//

// Trigger pressed callback.
static void trig_pressed(void)
{
	//If alive allow to shoot
	if(alive){
		//when there is a shot left, shoot, make sound, and decrement
		if (shot_remaining() && ctl[TX].u.m.x == TX_SHOT && !invincibilityTimer_running()) {
			tx_pulse(CONFIG_TX_PULSE); //pulse
			shot_decrement();
			sound_start((bcFire), sizeof(bcFire), false); //plays fire sound
			hapticTimer_start(300, 1);
			sts[SHOTS].u.i = shot_remaining(); // Update status panel
			sts[SHOTS].up = true;
		}else{
			//play clip empty sound
			sound_start((clipEmpty), sizeof(clipEmpty), false);
			hapticTimer_start(150, 1);
		}
		if (!shot_timer_running()){
			//start shot timer to initiate reload
			shot_timer_start(); // Initiate manual reload
		}
	}
}

// Trigger released callback.
static void trig_released(void)
{
	//stops timer for manual reload  if there aren't shots left
	if(sts[SHOTS].u.i != 0){
        shot_timer_stop(); // Stop manual reload
    }
}

// Shot reload callback.
static void reload(void)
{
	sts[SHOTS].u.i = shot_remaining(); // Update status panel
	sts[SHOTS].up = true;
	// Also reset hit count
	memset(hit_count, 0, sizeof(hit_count));
	hit_up = true; // Can't draw to LCD from timer callback.
	// histogram_plotInteger() will be called from test_shooter().
	sound_start(powerUp, sizeof(powerUp), false);
}

// Disable hit detection on the specified channel.
static void disable_channel(uint16_t ch)
{
	bool chan[FILTER_CHANNELS];
	for (uint16_t i = 0; i < FILTER_CHANNELS; i++) chan[i] = i != ch;
	detector_setChannels(chan);
}

// ORIGINAL COMMENT
// Initialize the game state.
// period: Specify the period in milliseconds between calls to game_tick().
// Return zero if successful, or non-zero otherwise.
// TEST_SHOOTER.C COMMENT
// Initialize the application state.
// period: Specify the period in milliseconds between calls to _tick().
// Return zero if successful, or non-zero otherwise.
int32_t game_init(uint32_t period)
{
	shot_init(MAG_SHOTS,RELOAD_TIME); // Set shot count to 10 and reload time to 2000 ms
	// Haptic motor pin setup
	gpio_reset_pin(HAPTIC_MOTOR_GPIO_PIN_FIRST);
	gpio_set_direction(HAPTIC_MOTOR_GPIO_PIN_FIRST, GPIO_MODE_OUTPUT);
	gpio_reset_pin(HAPTIC_MOTOR_GPIO_PIN_SECOND);
	gpio_set_direction(HAPTIC_MOTOR_GPIO_PIN_SECOND, GPIO_MODE_OUTPUT);
	//gpio_set_level(HAPTIC_MOTOR_GPIO_PIN, 1);
	hapticTimer_init(300);
	// Play startup sound
	sound_set_volume(DEFAULT_VOL);
	sound_start(gameBoyStartup, sizeof(gameBoyStartup), false);
	// Configuration... keep init functions in main()
	detector_setThreshFactor(ctl[THRESH].u.i);
	// Disable hit detection on current transmit frequency
	hapticTimer_init(900);
	disable_channel(ctl[CH].u.i);
	tx_set_freq(play_freq[ctl[CH].u.i]);
	trigger_register_pressed(trig_pressed);
	trigger_register_released(trig_released);
	shot_register_reload(reload);
	hitLedTimer_setHitColor(pixels_hit);
	ctl[c_sel].sel = true; // highlight first panel
	sts[SHOTS].u.i = shot_remaining();
	panel_init(ctl, sizeof(ctl)/sizeof(panel_t));
	panel_init(sts, sizeof(sts)/sizeof(panel_t));
	panel_update(ctl, sizeof(ctl)/sizeof(panel_t));
	panel_update(sts, sizeof(sts)/sizeof(panel_t));
	fill_all(pixels_player, defaultLightColors[ctl[CH].u.i]);
	neo_write(pixels_player, sizeof(pixels_player), false);
	alive = true;
	//gpio_set_level(HAPTIC_MOTOR_GPIO_PIN, 0);
	return 0;
}

// Standard tick function.
// This function is safe to call from an ISR context.
void game_tick(void)
{
	// Read buttons
	static bool pressed = false;
	uint64_t btns = 0;
	btns |= !gpio_get_level(HW_NAV_LT) << HW_NAV_LT;
	btns |= !gpio_get_level(HW_NAV_RT) << HW_NAV_RT;
	btns |= !gpio_get_level(HW_NAV_DN) << HW_NAV_DN;
	btns |= !gpio_get_level(HW_NAV_UP) << HW_NAV_UP;
	//if the buttons are initialized, make button press available
	if (!pressed && btns) {
		pressed = true;
		// NAV Left and Right buttons select the control to change
		if (btns & (1ULL << HW_NAV_LT)) {
			// if select is more than tx
			if (c_sel > TX) {
				ctl[c_sel].sel = false; ctl[c_sel--].up = true;
				ctl[c_sel].sel = true;  ctl[c_sel].up = true;
			}
		} else if (btns & (1ULL << HW_NAV_RT)) {
			// if select is less than threshold factor
			if (c_sel < THRESH) {
				ctl[c_sel].sel = false; ctl[c_sel++].up = true;
				ctl[c_sel].sel = true;  ctl[c_sel].up = true;
			}
		}
		// NAV Down button changes control to next lower option
		if (btns & (1ULL << HW_NAV_DN)) {
			// Handle the currently selected control
			switch (c_sel) {
			case TX:
				// change from TX mode to TX shot
				if (ctl[TX].u.m.x != TX_SHOT) {
					ctl[TX].u.m.x = TX_SHOT;
					ctl[TX].up = true;
					tx_emit(false);
				}
				break;
			case CH:
				// Minimum channel is zero. Channel is updated with changes
				if (ctl[CH].u.i > 0) {
					ctl[CH].u.i--;
					ctl[CH].up = true;
					tx_set_freq(play_freq[ctl[CH].u.i]);
					disable_channel(ctl[CH].u.i);
					fill_all(pixels_player, defaultLightColors[ctl[CH].u.i]);
					neo_write(pixels_player, sizeof(pixels_player), false);
				}
				break;
			 case VOL:
				// Minimum volume is zero. Updates with changes
                if (ctl[VOL].u.i > 0) {
					ctl[VOL].u.i-= VOLUME_INCREMENT;
					ctl[VOL].up = true;
					sound_set_volume(ctl[VOL].u.i);
				}
				 break;
			case THRESH:
				// If statement stops us from going below zero on the threshold. Threshold updates with changes
				if (ctl[THRESH].u.i > 1) {
					ctl[THRESH].u.i >>= 1;
					ctl[THRESH].up = true;
					detector_setThreshFactor(ctl[THRESH].u.i);
				}
				break;
			}
		// NAV Up button changes control to next higher option
		} else if (btns & (1ULL << HW_NAV_UP)) {
			// Handle the currently selected control
			switch (c_sel) {
			case TX:
				// Allows us to switch from regular shot mode to tx mode
				if (ctl[TX].u.m.x != TX_ON) {
					ctl[TX].u.m.x = TX_ON;
					ctl[TX].up = true;
					tx_emit(true);
				}
				break;
			case CH:
				// allows us to change channels from 0-9. Changes the frequency and led to corresepond to channel
				if (ctl[CH].u.i < FILTER_CHANNELS-1) {
					ctl[CH].u.i++;
					ctl[CH].up = true;
					tx_set_freq(play_freq[ctl[CH].u.i]);
					disable_channel(ctl[CH].u.i);
					fill_all(pixels_player, defaultLightColors[ctl[CH].u.i]);
					neo_write(pixels_player, sizeof(pixels_player), false);
				}
				break;
			 case VOL:
			 	// allows us to change the volume from 0-100 in increments of 10
                if (ctl[VOL].u.i < MAX_VOLUME) {
                        ctl[VOL].u.i+= VOLUME_INCREMENT;
                        ctl[VOL].up = true;
						sound_set_volume(ctl[VOL].u.i);
                    }
				 break;
			case THRESH: 
				// Logic to change threshold. If statement makes sure we don't go above the max threshold
				if (ctl[THRESH].u.i < MAX_THRESH_FAC) {
					ctl[THRESH].u.i <<= 1;
					ctl[THRESH].up = true;
					detector_setThreshFactor(ctl[THRESH].u.i);
				}
				break;
			}
		}
	} else if (pressed && !btns) {
		pressed = false;
	}
}

// Game loop that manages all functionality
// This game supports multiple teams.
// Each team operates on its own configurable frequency channel.
// Each player has a fixed set of lives and once they
// have expended all lives, operation ceases and they are told
// to return to base to await the ultimate end of the game.
// The tag unit has a clip that contains a fixed number of shots.
// The clip can be manually reloaded, after a short time interval.
// The clip is automatically reloaded when empty, after a short time.
void game_loop(void)
{
	#ifdef ALT_LOCKOUT
		int64_t tlock = esp_timer_get_time() + EP3(CONFIG_LOCKOUT_PERIOD);
		detector_ignoreAllHits(true);
	#else
		lockoutTimer_start(); // Ignore erroneous hits at startup
	#endif

	trigger_operation(true); // Enable trigger to fire shots
	for (;;) { // run forever for the game loop
		// Run filters, compute energy, run hit-detection
		detector_run();
		if (detector_getHit() && !lockoutTimer_running() && !invincibilityTimer_running()) { // Hit detected and invincibility/lockout timers aren't running
			hitLedTimer_start();
            lockoutTimer_start();
			sts[HITS].u.i++;     // Increment the hit count
			// This if statement manages lives and sounds/timers associated with them
            if((sts[HITS].u.i == HITS_PER_LIFE) && (sts[LIVES].u.i > 1)){
                sts[LIVES].u.i--;
				printf("lives: %ld", sts[LIVES].u.i);
                sts[HITS].u.i = 0;
                sound_start((screamAndDie), sizeof(screamAndDie), false);
                invincibilityTimer_start();
				hapticTimer_start(900, 2);
            }else if((sts[HITS].u.i == HITS_PER_LIFE) && (sts[LIVES].u.i == 1)){
                sts[LIVES].u.i--;
				hapticTimer_start(2000, 2);
                sound_start((pacmanDeath), sizeof(pacmanDeath), true); 
                sound_start((gameOver), sizeof(gameOver), false);
				alive = false;
            }else{
                sound_start((ouch), sizeof(ouch), false);
				hapticTimer_start(500, 2);
            }
			sts[HITS].up = true; //set the status update flag for hits
            sts[LIVES].up = true;  //set the status update flag for lives
			hit_count[detector_getHitChannel()]++;
			histogram_plotInteger(hit_count, FILTER_CHANNELS);
			#ifdef ALT_LOCKOUT
				detector_ignoreAllHits(true);
				tlock = esp_timer_get_time() + EP3(CONFIG_LOCKOUT_PERIOD);
			#else
				lockoutTimer_start(); // Wait for pulse to terminate
			#endif
			detector_clearHit(); // Clear the hit
		}
		#ifdef ALT_LOCKOUT
			else if (tlock > 0 && esp_timer_get_time() > tlock) {
				detector_ignoreAllHits(false);
				tlock = -1;
			}
		#endif
		
		// Turn on team color LEDs when not hit
		if(!hitLedTimer_running()){
			fill_all(pixels_player, defaultLightColors[ctl[CH].u.i]);
			neo_write(pixels_player, sizeof(pixels_player), false);
		}
		panel_update(ctl, sizeof(ctl)/sizeof(panel_t));
		panel_update(sts, sizeof(sts)/sizeof(panel_t));
		if (hit_up) { // Set by shot reload callback
			histogram_plotInteger(hit_count, FILTER_CHANNELS);
			hit_up = false;
		}
	}
}