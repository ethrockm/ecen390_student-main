//include libraries and .h files
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "buffer.h"

// variables
#define BUFFER_SIZE 16384

// This implements a dedicated circular buffer for storing integer values
// from the ADC until they are read and processed. The function of the
// buffer is similar to a queue or FIFO.

// Type of elements in the buffer.
typedef uint16_t buffer_data_t;
// define buffer_t struct
typedef struct {
    uint32_t indexIn; // Points to the next open slot.
    uint32_t indexOut; // Points to the next element to be removed.
    uint32_t elementCount; // Number of elements in the buffer.
    buffer_data_t data[BUFFER_SIZE]; // Values are stored here.
} buffer_t;
//create buffer
volatile static buffer_t buf;

// Initialize the buffer to empty.
void buffer_init(void){
    //Initialize to zero
    for (uint32_t i = 0; i < BUFFER_SIZE; i++){
        buf.data[i] = 0;
    }
    //Initialize to zero just in case
    buf.indexIn = 0;
    buf.indexOut = 0;
    buf.elementCount = 0;
}

// Add a value to the buffer. Overwrite the oldest value if full.
void buffer_pushover(buffer_data_t value){
    // save data at position with value passed in
    buf.data[buf.indexIn] = value;

    //if buffer full, overwrite oldest
    if (buf.elementCount == BUFFER_SIZE) {
        //increments position, and goes to size - 1 if the position is zero
        if (buf.indexOut == BUFFER_SIZE - 1) {
            buf.indexOut = 0;
        } else { //increment index of oldest value
            buf.indexOut++;
        }
    } else { //increment element count
        buf.elementCount++;
    }

    //if the index reaches the end of the buffer size, go back to zero
    if (buf.indexIn == BUFFER_SIZE - 1) {
        buf.indexIn = 0; //reset
    } else{ //increment new value index
        buf.indexIn++;
    }
}

// Remove a value from the buffer. Return zero if empty.
buffer_data_t buffer_pop(void){
    buffer_data_t temp; //temporary value
    //if no elements return zero (empty)
    if(buf.elementCount == 0) {
        return 0;
    }
    // set temporary value to data at the oldest index
    temp = buf.data[buf.indexOut];
    //if the oldest value index reaches the end, reset to zero
    if (buf.indexOut == BUFFER_SIZE - 1){
        buf.indexOut = 0;
    } else{ //increment if not at the end of the buffer
        buf.indexOut++;
    }
    // decrement the element count
    buf.elementCount--;
    return temp; //return temporary value
}

// Return the number of elements in the buffer.
uint32_t buffer_elements(void){
    return buf.elementCount;
}

// Return the capacity of the buffer in elements.
uint32_t buffer_size(void){
    return BUFFER_SIZE;
}

