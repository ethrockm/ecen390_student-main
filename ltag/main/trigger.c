//include statements for libraries
#include <stdbool.h>
#include <stdint.h> 
//include statements for local .h files
#include "trigger.h"
#include "driver/gpio.h"
//include statements for freeRTOS
#include "freertos/FreeRTOS.h"
#include "freertos/timers.h"

#define DEBOUNCE_PERIOD 40 //debounce period in ms

//global variables
static uint32_t trigger_tick_period = 0;
static uint32_t elapsed_time = 0;
static int32_t gpio_pin;
static volatile bool trigger_enabled = false;

// function pointers
static void (*volatile trigger_pressed_action)(void); //returns void, takes no parameters
static void (*volatile trigger_released_action)(void);


// The trigger state machine debounces both the press and the release of
// a trigger. When transitioning from a released to a pressed state,
// a "pressed" function is called. It is specified as a callback function.
// When transitioning from a pressed to a released state, a "released"
// function is called. It also is specified as a callback function.

// States for the controller state machine.
enum triggerStates{
	WAIT_STATE,
	RISING_EDGE_DEBOUNCE_STATE, //rising edge
	CHECK_SWITCH_VALUE_STATE,
	FALLING_EDGE_DEBOUNCE_STATE //falling edge
};
volatile static enum triggerStates currentState; //current state
static bool triggerInput; //input enabled or disabled

// Initialize the trigger state machine.
// period: Specify the period in milliseconds between calls to trigger_tick().
// gpio_num: GPIO pin number of the trigger.
// Return zero if successful, or non-zero otherwise.
int32_t trigger_init(uint32_t period, int32_t gpio_num){
	//initialize state machine
	currentState = WAIT_STATE;
	elapsed_time = 0;
	//initialize trigger functions
	trigger_pressed_action = NULL;
	trigger_released_action = NULL;
	trigger_enabled = false;

	//reset the pin and set the direction to input only
	gpio_reset_pin(gpio_num);
	gpio_set_direction(gpio_num, GPIO_MODE_INPUT);

	//create global variable to use this debounce period
	trigger_tick_period = period;
	gpio_pin = gpio_num;

	return 0; //return zero if successful
}

// Standard tick function.
// This function is safe to call from an ISR context.
void trigger_tick(void){
	//check if the trigger is being pressed (gpio_get_level 0 is is released, 1 is pressed)
	//if the trigger is not enabled, trigger is set to false
	bool trigger = trigger_enabled? !gpio_get_level(gpio_pin):false;

	//button debounce state machine
	//state transitions
	switch(currentState){
		case WAIT_STATE: //wait for press
			//if trigger is pressed go to rising edge state
			if (trigger){
				currentState = RISING_EDGE_DEBOUNCE_STATE;
			}
			elapsed_time = 0;
		break;
		case RISING_EDGE_DEBOUNCE_STATE: //debounce timer
			if ((elapsed_time >= DEBOUNCE_PERIOD) && trigger){ //if trigger is still pressed after debounce timer goes off...
				elapsed_time = 0;
				if(trigger_pressed_action != NULL){
					trigger_pressed_action();
				}
				currentState = CHECK_SWITCH_VALUE_STATE;
			}
			
		break;
		case CHECK_SWITCH_VALUE_STATE:
			//if the trigger is released, change state and run the actions associated with the pressed triggers
			if (!trigger){
				currentState = FALLING_EDGE_DEBOUNCE_STATE;
				elapsed_time = 0;
			}
		break;
		case FALLING_EDGE_DEBOUNCE_STATE:
			if ((elapsed_time >= DEBOUNCE_PERIOD) && (!trigger)){ //if trigger is released after the debounce timer goes off...
				currentState = WAIT_STATE;
			}
		break;
		default:
			//if the state machine falls through reset to wait state
			currentState = WAIT_STATE;
			elapsed_time = 0;
		break;
	}

	//State Actions
	switch(currentState){
		case WAIT_STATE:
		break;
		case RISING_EDGE_DEBOUNCE_STATE:
			elapsed_time = elapsed_time + trigger_tick_period; //add the tick period to the time elapsed
		break;
		case CHECK_SWITCH_VALUE_STATE:
				//no action needed
		break;
		case FALLING_EDGE_DEBOUNCE_STATE:
			elapsed_time = elapsed_time + trigger_tick_period; //increment elapsed time by tick period
			if ((elapsed_time >= DEBOUNCE_PERIOD) && (!trigger)){ //released action
				trigger_released_action();
			}
		break;
		default:
			currentState = WAIT_STATE; //defaults to wait state
		break;
	}
}

// Register a trigger "pressed" callback function.
// If the trigger_tick() function is called from an ISR context,
// the "pressed" function also needs to be ISR safe.
// pressed: pointer to function called when the trigger is first pressed.
void trigger_register_pressed(void (*pressed)(void)){
	trigger_pressed_action = pressed;
}

// Register a trigger "released" callback function.
// If the trigger_tick() function is called from an ISR context,
// the "released" function also needs to be ISR safe.
// released: pointer to function called when the trigger is first released.
void trigger_register_released(void (*released)(void)){
	trigger_released_action = released;
}

// Enable or disable the trigger operation.
// If disabled, the trigger is ignored.
// enable: if true, enable the trigger, otherwise disable.
void trigger_operation(bool enable){
	trigger_enabled = enable;
	//if the trigger is disabled, enter the wait state in the debounce state machine
	if(trigger_enabled == false){
		elapsed_time = 0;
		currentState = WAIT_STATE;
	}
}