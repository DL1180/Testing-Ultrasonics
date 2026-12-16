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
    assert(safety_check(r,ULTRASONIC_SENSOR_COUNT,false,true)&SAFETY_OBSTACLE); // startup latch
    fill(CLEAR_DISTANCE_M);
    assert(safety_check(r,ULTRASONIC_SENSOR_COUNT,false,true)==0);
    r[ULTRASONIC_SENSOR_COUNT-1].distance_m=STOP_DISTANCE_M;
    assert(safety_check(r,ULTRASONIC_SENSOR_COUNT,false,true)&SAFETY_OBSTACLE);
    fill((STOP_DISTANCE_M+CLEAR_DISTANCE_M)/2);
    assert(safety_check(r,ULTRASONIC_SENSOR_COUNT,false,true)&SAFETY_OBSTACLE);
    fill(CLEAR_DISTANCE_M);
    assert(safety_check(r,ULTRASONIC_SENSOR_COUNT,false,true)==0);
    r[0].valid=false;
    assert(safety_check(r,ULTRASONIC_SENSOR_COUNT,false,true)&SAFETY_INVALID);
    fill(CLEAR_DISTANCE_M);
    r[0].distance_m=NAN;
    assert(safety_check(r,ULTRASONIC_SENSOR_COUNT,false,true)&SAFETY_INVALID);
    r[0].distance_m=-1;
    assert(safety_check(r,ULTRASONIC_SENSOR_COUNT,false,true)&SAFETY_INVALID);
    r[0].distance_m=ULTRASONIC_MAX_DISTANCE_M+1;
    assert(safety_check(r,ULTRASONIC_SENSOR_COUNT,false,true)&SAFETY_INVALID);
    fill(CLEAR_DISTANCE_M);
    assert(safety_check(r,ULTRASONIC_SENSOR_COUNT,true,true)&SAFETY_TIMEOUT);
    assert(safety_check(r,ULTRASONIC_SENSOR_COUNT,false,false)&SAFETY_MODE);
    assert(safety_check(r,ULTRASONIC_SENSOR_COUNT,true,false)==(SAFETY_TIMEOUT|SAFETY_MODE));
    assert(safety_check(r,0,false,true)&SAFETY_INVALID);
    assert(safety_check(r,ULTRASONIC_SENSOR_COUNT+1,false,true)&SAFETY_INVALID);
    fill(CLEAR_DISTANCE_M);
    for (unsigned n=1;n<=ULTRASONIC_SENSOR_COUNT;n++)
        assert(safety_check(r,n,false,true)==0);
    r[ULTRASONIC_SENSOR_COUNT-1].valid=false;
    assert(safety_check(r,ULTRASONIC_SENSOR_COUNT-1,false,true)==0);
    assert(safety_check(r,ULTRASONIC_SENSOR_COUNT,false,true)&SAFETY_INVALID);
    puts("PASS safety: startup, obstacle, hysteresis, invalid, timeout, mode, count");

    // Exercise the actual gate used by main, independent of electrical hardware.
    motion_gate_t gate = {.latched=true};
    safety_gate_update(&gate,true,false,false,MOTION_EVENT_MOTORS);
    assert(gate.latched && !gate.reset_ready); // normal wheel data cannot arm
    safety_gate_update(&gate,true,false,false,MOTION_EVENT_ARM);
    assert(gate.latched && !gate.reset_ready); // ARM alone cannot arm
    safety_gate_update(&gate,true,true,true,MOTION_EVENT_RESET);
    assert(gate.latched && gate.reset_ready);
    safety_gate_update(&gate,true,false,false,MOTION_EVENT_MOTORS);
    assert(gate.latched && !gate.reset_ready); // pause wheel stream during reset/arm
    safety_gate_update(&gate,true,false,true,MOTION_EVENT_RESET);
    assert(gate.reset_ready);
    safety_gate_update(&gate,true,false,true,MOTION_EVENT_ARM);
    assert(gate.latched && !gate.reset_ready); // STOP/RESET + ARM in one poll
    safety_gate_update(&gate,true,false,true,MOTION_EVENT_RESET);
    safety_gate_update(&gate,true,false,false,MOTION_EVENT_ARM);
    assert(!gate.latched && !gate.reset_ready);
    safety_gate_update(&gate,true,false,false,MOTION_EVENT_MOTORS);
    assert(!gate.latched);
    safety_gate_update(&gate,false,false,false,MOTION_EVENT_MOTORS);
    assert(gate.latched && !gate.reset_ready); // obstacle/feedback/etc fault
    safety_gate_update(&gate,true,false,false,MOTION_EVENT_MOTORS);
    assert(gate.latched); // fault clearing cannot restart
    safety_gate_update(&gate,true,false,true,MOTION_EVENT_RESET);
    safety_gate_update(&gate,true,true,false,MOTION_EVENT_ARM);
    assert(gate.latched && !gate.reset_ready); // reset expired
    safety_gate_update(&gate,false,false,true,MOTION_EVENT_RESET);
    assert(gate.latched && !gate.reset_ready); // unhealthy reset rejected
    safety_gate_update(&gate,true,false,true,MOTION_EVENT_RESET);
    safety_gate_update(&gate,true,false,false,MOTION_EVENT_ARM);
    assert(!gate.latched);
    safety_gate_update(&gate,true,false,true,MOTION_EVENT_MOTORS);
    assert(gate.latched); // STOP/invalid followed by M in same poll
    safety_gate_update(&gate,true,false,true,MOTION_EVENT_RESET);
    safety_gate_update(&gate,true,false,false,MOTION_EVENT_ARM);
    safety_gate_update(&gate,true,true,false,MOTION_EVENT_MOTORS);
    assert(gate.latched); // loss of communication even if traffic has returned
    // Simplified partner interface: neutral M replaces the extra RESET.
    gate = (motion_gate_t){.latched=true};
    safety_gate_update(&gate,true,true,false,MOTION_EVENT_NEUTRAL);
    assert(gate.latched && gate.reset_ready); // fresh normal zero after startup
    safety_gate_update(&gate,true,false,false,MOTION_EVENT_NEUTRAL);
    assert(gate.latched && gate.reset_ready); // repeated zero does not arm
    safety_gate_update(&gate,true,false,false,MOTION_EVENT_ARM);
    assert(!gate.latched && !gate.reset_ready);
    safety_gate_update(&gate,true,false,false,MOTION_EVENT_MOTORS);
    assert(!gate.latched); // no repeated ARM needed
    safety_gate_update(&gate,true,false,false,MOTION_EVENT_NEUTRAL);
    assert(!gate.latched && !gate.reset_ready); // normal stop, still armed
    safety_gate_update(&gate,false,false,false,MOTION_EVENT_NEUTRAL);
    assert(gate.latched && !gate.reset_ready); // fault latches even at zero
    safety_gate_update(&gate,true,false,false,MOTION_EVENT_NEUTRAL);
    assert(gate.latched && gate.reset_ready); // clear fault and zero never restart
    safety_gate_update(&gate,true,false,false,MOTION_EVENT_MOTORS);
    assert(gate.latched && !gate.reset_ready); // nonzero cancels readiness
    safety_gate_update(&gate,true,false,false,MOTION_EVENT_ARM);
    assert(gate.latched); // must intentionally arm from neutral
    safety_gate_update(&gate,true,false,true,MOTION_EVENT_NEUTRAL);
    assert(gate.latched && !gate.reset_ready); // STOP/invalid plus zero same poll
    safety_gate_update(&gate,true,false,false,MOTION_EVENT_NEUTRAL);
    assert(gate.reset_ready);
    safety_gate_update(&gate,true,true,false,MOTION_EVENT_ARM);
    assert(gate.latched && !gate.reset_ready); // stale zero cannot arm
    safety_gate_update(&gate,true,false,false,MOTION_EVENT_NEUTRAL);
    safety_gate_update(&gate,true,false,true,MOTION_EVENT_ARM);
    assert(gate.latched && !gate.reset_ready); // STOP/invalid plus ARM
    safety_gate_update(&gate,true,false,false,MOTION_EVENT_NEUTRAL);
    safety_gate_update(&gate,true,false,false,MOTION_EVENT_ARM);
    assert(!gate.latched);
    safety_gate_update(&gate,true,true,false,MOTION_EVENT_NEUTRAL);
    assert(gate.latched && gate.reset_ready); // timeout always disarms
    safety_gate_update(&gate,true,false,false,MOTION_EVENT_MOTORS);
    assert(gate.latched && !gate.reset_ready);
    puts("PASS safety gate: neutral/arm, legacy reset, timeout, stop and no automatic restart");
    return 0;
}
