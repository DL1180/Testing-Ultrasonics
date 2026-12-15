#include <assert.h>
#include <stdio.h>
#include <math.h>
#include "safety.h"

static ultrasonic_reading_t r[ULTRASONIC_SENSOR_COUNT];
static void fill(float d)
{
    for (unsigned i=0;i<ULTRASONIC_SENSOR_COUNT;i++)
        r[i]=(ultrasonic_reading_t){.distance_m=d,.valid=true};
}
int main(void)
{
    fill((STOP_DISTANCE_M+CLEAR_DISTANCE_M)/2);
    assert(safety_check(r,4,false,true)&SAFETY_OBSTACLE); // startup latch
    fill(CLEAR_DISTANCE_M);
    assert(safety_check(r,4,false,true)==0);
    r[3].distance_m=STOP_DISTANCE_M;
    assert(safety_check(r,4,false,true)&SAFETY_OBSTACLE);
    fill((STOP_DISTANCE_M+CLEAR_DISTANCE_M)/2);
    assert(safety_check(r,4,false,true)&SAFETY_OBSTACLE);
    fill(CLEAR_DISTANCE_M);
    assert(safety_check(r,4,false,true)==0);
    r[0].valid=false;
    assert(safety_check(r,4,false,true)&SAFETY_INVALID);
    fill(CLEAR_DISTANCE_M);
    r[0].distance_m=NAN;
    assert(safety_check(r,4,false,true)&SAFETY_INVALID);
    r[0].distance_m=-1;
    assert(safety_check(r,4,false,true)&SAFETY_INVALID);
    r[0].distance_m=ULTRASONIC_MAX_DISTANCE_M+1;
    assert(safety_check(r,4,false,true)&SAFETY_INVALID);
    fill(CLEAR_DISTANCE_M);
    assert(safety_check(r,4,true,true)&SAFETY_TIMEOUT);
    assert(safety_check(r,4,false,false)&SAFETY_MODE);
    assert(safety_check(r,4,true,false)==(SAFETY_TIMEOUT|SAFETY_MODE));
    assert(safety_check(r,0,false,true)&SAFETY_INVALID);
    assert(safety_check(r,5,false,true)&SAFETY_INVALID);
    r[3].valid=false;
    assert(safety_check(r,3,false,true)==0);
    assert(safety_check(r,4,false,true)&SAFETY_INVALID);
    puts("PASS safety: startup, obstacle, hysteresis, invalid, timeout, mode, count");
    return 0;
}
