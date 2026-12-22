//include statements for bools and ints
#include <stdbool.h>
#include <stdint.h>

//include h files for freeRTOS features
#include "tx.h"
#include "freertos/FreeRTOS.h"
#include "freertos/timers.h"
#include "driver/ledc.h"

static TimerHandle_t tx_timer; //timer
static void (*tx_emit_callback)(bool on); //callback
static volatile bool running;

#define LEDC_TIMER_PERIOD       500
#define LEDC_TIMER              LEDC_TIMER_0
#define LEDC_MODE               LEDC_LOW_SPEED_MODE
#define LEDC_OUTPUT_IO          (5) // Define the output GPIO
#define LEDC_CHANNEL            LEDC_CHANNEL_0
#define LEDC_DUTY_RES           LEDC_TIMER_8_BIT // Set duty resolution to 8 bits
#define LEDC_DUTY               (128) // Set duty to 50%. (2 ** 8) * 50% = 128
#define LEDC_FREQUENCY          (1000) // Frequency in Hertz. Set frequency at 1 kHz

#define LEDC_DUTY_50(LEDC_DUTY_RES) ((1U<<((LEDC_DUTY_RES)-1))) // Set duty cycle to 50%

// Timer callback function
static void tx_timer_callback(TimerHandle_t timer) {
    // Call the reload callback if registered
    if (tx_emit_callback) { 
		tx_emit_callback(false);
	}
}

// The transmitter generates a square-wave output on a GPIO pin at a user
// specified frequency. The GPIO pin is selected at initialization.

// Initialize the transmitter driver.
// gpio_num: GPIO pin number.
// Return zero if successful, or non-zero otherwise.
int32_t tx_init(int32_t gpio_num){
    //trigger_register_pressed(); //start function pointer //error
    tx_emit_callback = &tx_emit;
    running = false;

    //ledc timer parameters
    ledc_timer_config_t ledc_timer = {
        .speed_mode       = LEDC_MODE, //timer mode parameter
        .timer_num        = LEDC_TIMER,
        .duty_resolution  = LEDC_DUTY_RES,
        .freq_hz          = LEDC_FREQUENCY,  // Set output frequency at 1 kHz
        .clk_cfg          = LEDC_AUTO_CLK
    };
    //ledc channel parameters
    ledc_channel_config_t ledc_channel = {
        .speed_mode     = LEDC_MODE,
        .channel        = LEDC_CHANNEL,
        .timer_sel      = LEDC_TIMER, //channel timer parameter
        .intr_type      = LEDC_INTR_DISABLE,
        .gpio_num       = gpio_num,
        .duty           = 0, // Set duty to 0%
        .hpoint         = 0
    };

    ESP_ERROR_CHECK(ledc_timer_config(&ledc_timer)); // config timer
    ESP_ERROR_CHECK(ledc_channel_config(&ledc_channel)); // config channel
    ESP_ERROR_CHECK(ledc_set_duty(LEDC_MODE, LEDC_CHANNEL, 0)); //set duty
    ESP_ERROR_CHECK(ledc_update_duty(LEDC_MODE, LEDC_CHANNEL)); //update duty
    tx_timer = xTimerCreate("TX Timer", pdMS_TO_TICKS(LEDC_TIMER_PERIOD), pdFALSE, NULL, tx_timer_callback);

    //error check if timer is not created
    if (tx_timer == NULL) {
        return -1;
    }

    return 0; //returns zero if sucessful
}

// Set the transmit frequency.
// freq_hz: frequency of the square-wave output signal in Hz.
void tx_set_freq(uint32_t freq_hz){
    //ledc timer parameters
    ledc_timer_config_t ledc_timer = {
        .speed_mode       = LEDC_MODE, // timer mode parameter
        .timer_num        = LEDC_TIMER,
        .duty_resolution  = LEDC_DUTY_RES,
        .freq_hz          = freq_hz,  // Set output frequency at 4 kHz
        .clk_cfg          = LEDC_AUTO_CLK
    };

    ESP_ERROR_CHECK(ledc_timer_config(&ledc_timer)); //config timer
    ledc_set_freq(LEDC_MODE, LEDC_TIMER, freq_hz); //set frequency
}

// Start or stop emitting at the set frequency.
// on: true = start emitting, false = stop emitting.
void tx_emit(bool on){
    xTimerStop(tx_timer, 0);
    if(on){ //starts emitting if on is true
        running = true;
        ledc_set_duty(LEDC_MODE, LEDC_CHANNEL, LEDC_DUTY); //set duty to 50%
        ledc_update_duty(LEDC_MODE, LEDC_CHANNEL);
    }else{ //stop emitting if on is false
        running = false;
        ledc_set_duty(LEDC_MODE, LEDC_CHANNEL, 0); //set duty to 0
        ledc_update_duty(LEDC_MODE, LEDC_CHANNEL);
    }
}

// Emit a pulse at the set frequency for the duration specified.
// ms: pulse duration in milliseconds.
void tx_pulse(uint32_t ms){
    tx_emit(true);
    xTimerChangePeriod(tx_timer, pdMS_TO_TICKS(ms), 0);
}