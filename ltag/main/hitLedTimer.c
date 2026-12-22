//include statements for included libraries
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
//include statements for local .h files
#include "hitLedTimer.h"
#include "lcd.h"
#include "neo.h"
#include "detector.h"
//include statements for freeRTOS
#include "freertos/FreeRTOS.h"
#include "freertos/timers.h"
#include "driver/ledc.h"

#define PIXEL_SZ 3 // how many colors
#define PIXEL_CNT 4 // how many leds
static uint8_t pixels_def[PIXEL_SZ * PIXEL_CNT]; // Default color
static uint8_t pixels_hit[PIXEL_SZ * PIXEL_CNT]; // Hit color
static const uint8_t black[PIXEL_SZ] = {0, 0, 0}; //black RGB
static const uint8_t white[PIXEL_SZ] = {255, 255, 255}; //white RGB

volatile bool running; // running bool
static TimerHandle_t led_timer; //timer

// Each time _start is called, the timer runs once for the period specified
// in _init. The timer is started after a hit is detected. While the timer
// is active, the hit LED is turned on.
//neopixels - send 3 bytes to determine a color
//create an array that stores all of the LED values for each 
//neopixel driver does the work for you - but you need the array to use the drivers.
//look at neo.h
// don't call xTimerIsActive() - use a boolean instead. The default settings for xTimerIsActive()

//helper function to fill pixels and ensure grb order
static void fill_all(uint8_t pixels[], const uint8_t color[]){
    //for loop to go through all pixels passed through
    for(uint32_t i = 0; i < PIXEL_CNT; i++){
        //assign colors
		pixels[i * PIXEL_SZ + 0] = color[1];
		pixels[i * PIXEL_SZ + 1] = color[0];
		pixels[i * PIXEL_SZ + 2] = color[2];
	}
}

//stops the timer
static void hit_led_timer_callback(void){
    running = false;
    detector_ignoreAllHits(false);
    neo_write(pixels_def, sizeof(pixels_def), false);
}

// Initialize the timer.
// period: Specify the timer period in milliseconds.
// gpio_num: GPIO pin number of the hit LED.
// Return zero if successful, or non-zero otherwise.
int32_t hitLedTimer_init(uint32_t period, int32_t gpio_num){
    //initially fills pixels in black and white
    fill_all(pixels_def, black);
    fill_all(pixels_hit, white);
    if (neo_init(gpio_num)) { //error handling if neo_init doesn't work
        return -1;
    }
    neo_write(pixels_def, sizeof(pixels_def), false);
    led_timer = xTimerCreate("LED Timer", pdMS_TO_TICKS(period), pdFALSE, NULL, hit_led_timer_callback); //create timer 
    if (led_timer == NULL) { //error handling if timer was not created sucessfully
        return -1;
    }
    xTimerStop(led_timer, 0); //stop timer
    running = false;
    return 0; //return zero if successful
}

// Start the timer from the beginning.
void hitLedTimer_start(void){
    running = true;
    detector_ignoreAllHits(true);
    neo_write(pixels_hit, sizeof(pixels_hit), false);
    xTimerStartFromISR(led_timer, 0); //start timer
}

// Return true if the timer is running.
bool hitLedTimer_running(void){
    return running;
}

// Set the default color for the hit LED when no hit is indicated.
// color: An array of color intensities ([0]:red, [1]:green, [2]:blue)
void hitLedTimer_setColor(const uint8_t color[]){
    fill_all(pixels_def, color); //sets default color when there is no hit
    if (running == false){ // if not running do not write pixels
        neo_write(pixels_def, sizeof(pixels_def), false);
    }
}

// Set the color used when a hit is indicated.
// color: An array of color intensities ([0]:red, [1]:green, [2]:blue)
void hitLedTimer_setHitColor(const uint8_t color[]){
    fill_all(pixels_hit, color); //fills pixels
    if (running == false){ // if not running do not write pixels
        neo_write(pixels_def, sizeof(pixels_def), false);
    }
}