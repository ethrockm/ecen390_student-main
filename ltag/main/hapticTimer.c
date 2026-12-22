#include <stdbool.h>
#include <stdint.h>
#include <hapticTimer.h>
#include "freertos/FreeRTOS.h"
#include "freertos/timers.h"
#include "driver/ledc.h"


#define HAPTIC_MOTOR_GPIO_PIN_FIRST 8
#define HAPTIC_MOTOR_GPIO_PIN_SECOND 47


static TimerHandle_t haptic_timer; //timer
static volatile bool runningh;


static void haptic_timer_callback(TimerHandle_t timer) {
   gpio_set_level(HAPTIC_MOTOR_GPIO_PIN_FIRST, 0);
   gpio_set_level(HAPTIC_MOTOR_GPIO_PIN_SECOND, 0);
   runningh = false;
}


// Initialize the timer.
// period: Specify the timer period in milliseconds.
// Return zero if successful, or non-zero otherwise.
int32_t hapticTimer_init(uint32_t period){
   runningh = false;
   haptic_timer = xTimerCreate("Haptic Timer", pdMS_TO_TICKS(period), pdFALSE, NULL, haptic_timer_callback);


   //error check if timer is not created
   if (haptic_timer == NULL) {
       return 1;
   }
   return 0; //returns zero if sucessful
}


// Start the timer from the beginning.
void hapticTimer_start(uint32_t period, uint32_t strength){
   runningh = true;
   if(strength == 1){
    gpio_set_level(HAPTIC_MOTOR_GPIO_PIN_FIRST, 1);
   }
   else {
    gpio_set_level(HAPTIC_MOTOR_GPIO_PIN_FIRST, 1);
    gpio_set_level(HAPTIC_MOTOR_GPIO_PIN_SECOND, 1);
   }
   haptic_timer = xTimerCreate("Haptic Timer", pdMS_TO_TICKS(period), pdFALSE, NULL, haptic_timer_callback);
   xTimerReset(haptic_timer, 0);
}

// Return true if the timer is running.
bool hapticTimer_running(void){
   return runningh;
}