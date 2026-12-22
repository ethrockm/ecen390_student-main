#include <stdbool.h>
#include <stdint.h>
#include <lockoutTimer.h>
#include "freertos/FreeRTOS.h"
#include "freertos/timers.h"
#include "driver/ledc.h"

// Each time _start is called, the timer runs once for the period specified
// in _init. The timer is started after a hit is detected. While the timer
// is active, hits are ignored. Only one hit is detected per timer interval.


static TimerHandle_t lock_timer; //timer
static volatile bool running;

static void lock_timer_callback(TimerHandle_t timer) {
    running = false;
}

// Initialize the timer.
// period: Specify the timer period in milliseconds.
// Return zero if successful, or non-zero otherwise.
int32_t lockoutTimer_init(uint32_t period){
    running = false;
    lock_timer = xTimerCreate("Lock Timer", pdMS_TO_TICKS(period), pdFALSE, NULL, lock_timer_callback);

    //error check if timer is not created
    if (lock_timer == NULL) {
        return 1;
    }
    return 0; //returns zero if sucessful
}

// Start the timer from the beginning.
void lockoutTimer_start(void){
    running = true;
    xTimerReset(lock_timer, 0);
}

// Return true if the timer is running.
bool lockoutTimer_running(void){
    return running;
}




