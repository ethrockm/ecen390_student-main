#include <stdbool.h>
#include <stdint.h>
#include "invincibilityTimer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/timers.h"
#include "driver/ledc.h"


static TimerHandle_t invincible_timer; //timer
static volatile bool running;
// Each time _start is called, the timer runs once for the period specified
// in _init. The timer is started when a life is lost. While the timer is
// active, hits are ignored and the trigger is disabled.

// Timer callback function
static void invincible_timer_callback(TimerHandle_t timer) {
    running = false;    
}
// Initialize the timer.
// period: Specify the timer period in milliseconds.
// Return zero if successful, or non-zero otherwise.
int32_t invincibilityTimer_init(uint32_t period){
    running = false;
    invincible_timer = xTimerCreate("Invincibility Timer", pdMS_TO_TICKS(period), pdFALSE, NULL, invincible_timer_callback);

    //error check if timer is not created
    if (invincible_timer == NULL) {
        return -1;
    }
    
    return 0;
}

// Start the timer from the beginning.
void invincibilityTimer_start(void){
    running = true;
    xTimerReset(invincible_timer, 0);
}

// Return true if the timer is running.
bool invincibilityTimer_running(void){
    return running;
}

