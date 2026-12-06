/* H9 start lights, active high through individual series resistors. */
#include "lights.h"
#include "pins.h"

void lights_init(void)
{
    lights_set(0);
}

void lights_set(uint8_t mask)
{
    PIN_OUT1 = (mask & LIGHT_RED1) != 0;
    PIN_OUT2 = (mask & LIGHT_RED2) != 0;
    PIN_OUT3 = (mask & LIGHT_RED3) != 0;
    PIN_OUT4 = (mask & LIGHT_GREEN) != 0;
}
