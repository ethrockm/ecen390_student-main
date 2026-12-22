//include libraries
#include <stdbool.h>
#include <stdint.h>
//include .h files
#include "detector.h"
#include "hitLedTimer.h"
#include "filter.h"
#include "rx.h"

//variables
#define MEDIAN_ENERGY_POSITION 4
#define MAX_ADC_VALUE 4095.0f
#define DOUBLE_ADC_VALUE 2.0f


static bool channel_functionality[FILTER_CHANNELS]; //bool for each channel functionality
static filter_data_t thresh_factor; //threshold for counting a shot
static bool hit; //bool for registered hit
static uint16_t sortedEnergyValues[FILTER_CHANNELS]; //array of sorted energy values
static bool ignore_hits; //true if we want the hit to be ignored
static uint16_t hit_channel; //channel of hit over threshold factor

//swap helper function for selection sort
void swap(uint16_t* x, uint16_t* y) {
    uint16_t temp = *x; //temp value then switch
    *x = *y;
    *y = temp;
}
// Sort the indices idx[] that reference array s[] in ascending order.
// Does not modify s[].
// idx[] and s[] are of length n.
static void sort(uint16_t idx[], filter_data_t s[], uint16_t n){
    for (uint16_t i = 0; i < n - 1; ++i) {
        uint16_t jMin = i; // Assume the current position as the minimum

        // Search for the smallest element in the unsorted portion
        for (uint16_t j = i + 1; j < n; ++j) {
            if (s[idx[j]] < s[idx[jMin]]) {
                // Found a smaller element
                jMin = j; // Update index of the minimum element
            }
        }

        // Swap only if a smaller element was found
        if (jMin != i) {
            swap(&idx[i], &idx[jMin]);
        }
    }
}

// Provides support for detecting hits based on the energy values
// output from the filter stages.

// Initialize the detector module.
// By default, all channels are considered for hits.
// Assumes the filter module is initialized previously.
void detector_init(void){
    //initially set all channel functionality to true
    for (uint8_t i = 0; i < FILTER_CHANNELS; i++){
        channel_functionality[i] = true;
    }
    //initialize threshold factor to 1
    thresh_factor = (filter_data_t) 1.0f;
    //initialize everything else to false
    hit = false;
    ignore_hits = false;
    hit_channel = 0;
}

// Set channels that are enabled for hit detection. The chanArray
// is indexed by channel number (0-9). If an element is set to true,
// the channel will be enabled. Enabling all but your own transmit
// channel is a good default.
void detector_setChannels(bool chanArray[]){
    //for each channel set their functionality based on chanArray passed in
    for (uint8_t i = 0; i < FILTER_CHANNELS; i++){
        channel_functionality[i] = chanArray[i];
    }
}

// Set the threshold factor used in determining a hit. A lower threshold
// factor gives a greater sensitivity to hits.
void detector_setThreshFactor(filter_data_t tfac){
    thresh_factor = tfac;
}

// The detector will ignore all hits if the flag is true, otherwise it
// will respond to hits normally. Used to provide limited invincibility
// in some game modes.
void detector_ignoreAllHits(bool flagValue){
    ignore_hits = flagValue;
}

// Check for a hit. This is the core hit detection function.
// Inputs:
//   energy values from each channel
//   skip detection if ignoring hits or a previous hit has not been cleared
//   only consider enabled channels
// Outputs: sets hit status variables retrievable with
//   detector_getHit(void)
//   detector_getHitChannel(void)
void detector_checkHit(filter_data_t energyValues[]){
    //initialize variables
    uint16_t channels_enabled_count = 0;
    uint16_t maximum_energy_channel;

    //if ignore hits is true, do not proceed with checkHit
    if(ignore_hits || hit){
        return;
    }

    //makes list of enabled channels
    for (uint16_t i = 0; i < FILTER_CHANNELS; i++) {
        //if the channel is functional, increment count and makre sure they are enabled in sortedEnergyValues
        if (channel_functionality[i]) {
            sortedEnergyValues[channels_enabled_count] = i;
            channels_enabled_count++; //increment
        }
    }

    // no channels enabled, do not proceed with chechHit
    if (!channels_enabled_count) {
        return;
    }

    // sort enabled channels
    sort(sortedEnergyValues, energyValues, channels_enabled_count);

    //find channel with the maximum energy. Should be the last value in sortedEnergyValues
    maximum_energy_channel = sortedEnergyValues[channels_enabled_count - 1];
    //find median energy value (at index 4 for consistancy)
    filter_data_t median_energy_value = energyValues[sortedEnergyValues[MEDIAN_ENERGY_POSITION]];
    
    //find maximum energy value. Value in original array at specified channel
    filter_data_t maximum_energy_value = energyValues[maximum_energy_channel];
    //set threshold value with threshold factor
    filter_data_t threshold = median_energy_value * thresh_factor;

    //only set hit to true, with the correct channel, if the maximum energy value is over the threshold
    if(maximum_energy_value > threshold){
        hit = true;
        hit_channel = maximum_energy_channel;
    }


}

// Returns true if a hit was detected.
bool detector_getHit(void){
    //if hit bool is true, return true
    if(hit){
        return true;
    }else{ //if not return false
        return false;
    }
}

// Returns the channel that had a hit.
uint16_t detector_getHitChannel(void){
    return hit_channel;
}

// Clear the detected hit once you have accounted for it.
void detector_clearHit(void){
    hit = false;
}

// Implements the receive path: read ADC buffer, filter stages, hit detection.
// Get a count of available samples in the ADC receive buffer.
// Process the count of samples:
//   Get a sample from the ADC receive buffer.
//   Convert the sample from integer to floating point (-1.0 to +1.0).
//   Provide a new input to the filter stages (call filter_addSample()).
//   If filter_addSample() returns true, meaning decimation occurred, then:
//     Get a copy of the energy values from each frequency channel.
//     Do hit detection based on these energy values.
// Assumptions:
//   1) Reading from the ADC buffer is protected with a critical section.
//   2) Draining the ADC buffer occurs faster than it can fill.
void detector_run(void){
    /*if(hitLedTimer_running()){
        return;
    }*/
    uint32_t adc_cnt = rx_get_count();
    //repeat the following steps adc_cnt times
    for (uint32_t i = 0; i < adc_cnt; i++) {
        //Get a sample from the ADC receive buffer using rx_get_sample()
        rx_data_t rawAdcValue = rx_get_sample();
        //scale the integer value contained in rawAdcValue
        filter_data_t scaledAdcValue = (((filter_data_t)rawAdcValue * (filter_data_t)DOUBLE_ADC_VALUE / (filter_data_t)MAX_ADC_VALUE) - (filter_data_t)1.0f);
        //if decimation occurred and the filter stages were run
        if (filter_addSample(scaledAdcValue) == true) {
            filter_data_t energyValues[FILTER_CHANNELS];
            //get a copy of the energy values
            filter_getEnergyArray(energyValues);
            //pass these energy values to check for a hit
            detector_checkHit(energyValues);
        }
    }
}