#ifndef HAPTICTIMER_H_
#define HAPTICTIMER_H_

#include <stdbool.h>
#include <stdint.h>

int32_t hapticTimer_init(uint32_t period);


// Start the timer from the beginning.
void hapticTimer_start(uint32_t period, uint32_t strength);


// Return true if the timer is running.
bool hapticTimer_running(void);

#endif // LOCKOUTTIMER_H_