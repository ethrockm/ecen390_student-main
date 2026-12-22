// Digital signal processing routines for the laser-tag project.
// Processing is performed in three stages, as described below.
// 1. The first filter is a decimating FIR filter.
// 2. The output from the decimating FIR filter is passed through a bank
// of IIR filters.
// 3. The energy is computed for the output of each IIR filter over a
// window of time.

//include statements so we can use bool, int types, etc.
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

//includes filter definitions, coefficients, and delay
#include "coef.h"
#include "filter.h"
#include "delay.h"
#include "config.h"


// FIR filter needs this many new inputs to compute a new output.
#define FILTER_FIR_DECIMATION_FACTOR 8
// Window for calculating energy in decimated sample counts
#define FILTER_ENERGY_SAMPLE_COUNT 2000

// IIR filter coefficients B0-B2
#define SOS_B0 0
#define SOS_B1 1
#define SOS_B2 2

// IIR filter coefficients A1-A2
#define SOS_A1 3
#define SOS_A2 4

// IIR state
#define SOS_STATE 4


// Type for filter data.
typedef delay_data_t filter_data_t;

//My Global Variables
static delay_t eDelay[FILTER_CHANNELS]; //IIR delay
static delay_t fDelay; //FIR delay
static delay_data_t currentEnergy[FILTER_CHANNELS]; //energy variable
static filter_data_t iir_state[IIR_FILTERS][IIR_SOS_SECTS][SOS_STATE];

/******************************************************************************
***** Main Filter Functions
******************************************************************************/

// Must call this prior to using any filter function.
void filter_init(void){
    delay_init(&fDelay, FIR_B_COEFS); //initialize delay for FIR filter

    //initialize delay for each IIR filter
    for (uint8_t i = 0; i < IIR_FILTERS; i++){ 
        delay_init(&(eDelay[i]), FILTER_ENERGY_SAMPLE_COUNT);
        currentEnergy[i] = (filter_data_t)0; //sets the current energy to zero
    }

    memset(iir_state, 0, sizeof(iir_state)); //create memset for IIR
}

// Reset filter state to zero.
void filter_reset(void){
    delay_reset(&fDelay); //reset delay for FIR filter

    //reset delay for each IIR filter
    for (uint8_t i = 0; i < IIR_FILTERS; i++){ 
        delay_reset(&(eDelay[i]));
        currentEnergy[i] = (filter_data_t)0; //resets the current energy to zero
    }

    memset(iir_state, 0, sizeof(iir_state)); //reset memset for IIR
}

// Adds a sample to the filter pipeline and runs each of the stages as
// necessary: decimating FIR filter, IIR filters, power computation.
// Returns true if the filters were run (sample count was a multiple of
// the decimation factor). The result of each power computation is saved
// internally and is retrievable with one of the getEnergy functions.
bool filter_addSample(filter_data_t in){
    static uint32_t count = 0; //initialize count variable
    bool run = ++count == FILTER_FIR_DECIMATION_FACTOR; //run every eighth sample
    filter_data_t fir_out = filter_firFilter(in, run);

    //add sample if run is true
    if (run) {
        count = 0; //reset count for next sample

        //run filter and compute energy for each sample
        for(uint16_t i = 0; i < FILTER_CHANNELS; i++){ 
            filter_data_t iir_out = filter_iirFilter(i, fir_out); // run IIR filters
            currentEnergy[i] = filter_computeEnergy(i, iir_out); // compute energy
        }
    }

    return run; //returns true if filters ran
}

// Invoke the FIR filter. Control decimation with the 'run' parameter.
// in:  Input to the filter.
// run: If true, perform computation; otherwise, skip computation.
// returns: The filter output when 'run' is true; otherwise zero.
filter_data_t filter_firFilter(filter_data_t in, bool run){
    delay_save(&fDelay, in);
    filter_data_t output = (filter_data_t)0.0; //initialize output in the filter_data_t type
    
    //filters if run is true
    if (run){
        //increments output for each FIR coefficient
        for (delay_size_t i = 0; i < FIR_B_COEFS; i++){ 
            output += delay_read(&fDelay, i) * fir_b[i]; //increment output
        }
    }

    return output; //returns the output if the filter ran
}

// Invoke the IIR filter.
// chan: Specify which channel.static filter_data_t iir_state[IIR_FILTERS][IIR_SOS_SECTS][SOS_STATE];
// in: Input to the filter.
// returns: The filter output.
filter_data_t filter_iirFilter(uint16_t chan, filter_data_t in){
    filter_data_t signal = in; // sets signal that will be filtered to input passed in
    
    //runs the filter for each section of the IIR
    for (int8_t section = 0; section < IIR_SOS_SECTS; section++) { 
        const filter_data_t *c = iir_sos[chan][section]; // 5 coefficients, c[0] = b0, c[1] = b1, c[2] = b2, c[3] = a1, c[4] = a2
        filter_data_t *w = iir_state[chan][section]; // state variables, w[0] = w[n-1], w[1] = w[n-2]

        filter_data_t state_input = signal - (w[SOS_B0] * c[SOS_A1]) - (w[SOS_B1] * c[SOS_A2]); // direct form II
        filter_data_t filtered_signal = (state_input * c[SOS_B0]) + (w[SOS_B0] * c[SOS_B1]) + (w[SOS_B1] * c[SOS_B2]); // output of current second order section
        w[1] = w[0];
        w[0] = state_input;
        signal = filtered_signal; // the output becomes the input for the next section
    }
    
    return signal; // returns filter output after all IIR sections
}

// Incrementally compute the energy over a window of values stored in
// a buffer. A new value is added to the buffer displacing the oldest.
// chan: Specify which channel.
// in:   Next value to be stored in the buffer.
// returns: The total energy (sum of the square of each element).
filter_data_t filter_computeEnergy(uint16_t chan, filter_data_t in){
    //Read the oldest value from the delay line
    delay_data_t old = delay_read(&eDelay[chan], (eDelay[chan]).size - 1); //delay_read(channel array, size of dereferenced array - 1)
    delay_save(&eDelay[chan], (delay_data_t) in);

    //calculate the new energy value in chan
    delay_data_t new_energy_value = currentEnergy[chan] - (old * old) + (in * in);

    //in the currentEnergy array for chan, save the newest calculated energy value
    currentEnergy[chan] = new_energy_value;

    return (filter_data_t) new_energy_value;
}

// Retrieve the current energy value for a channel.
// chan: Specify which channel.
// returns: The energy value.
filter_data_t filter_getEnergyValue(uint16_t chan){
    return currentEnergy[chan];
}

//Dean -- not sure if I implemented this correctly...
// Copy all current energy values to the specified array.
// energy: Array that will be populated upon return.
void filter_getEnergyArray(filter_data_t energy[]){
    //computes energy for each channel
    for (uint8_t i = 0; i < FILTER_CHANNELS; i++){ 
        energy[i] = currentEnergy[i];
    }
}

/******************************************************************************
***** Verification-Assisting Functions
***** External test functions access the internal data structures of filter.c
***** via these functions. They are not used by the main filter functions.
******************************************************************************/


// Returns the array of FIR coefficients.
const filter_data_t *filter_getFirCoefArray(void){
    return fir_b;
}

// Returns the number of FIR coefficients.
uint32_t filter_getFirCoefCount(void){
    return FIR_B_COEFS;
}

// Returns the array of coefficients for a channel.
// chan: Specify which channel.
const filter_data_t *filter_getIirSosCoefArray(uint16_t chan){
    return (const filter_data_t *) iir_sos[chan];
}

// Returns the number of IIR second-order sections.
uint32_t filter_getIirSosSectionCount(void){
    return IIR_SOS_SECTS;
}

// Returns the number of IIR coefficients in a second-order section.
uint32_t filter_getIirSosCoefCount(void){
    return IIR_SOS_COEFS;
}

