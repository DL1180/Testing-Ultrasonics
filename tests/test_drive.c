#include <assert.h>
#include <stdio.h>
#include "drive_control.h"

static void check(int16_t l, int16_t r, int16_t a, int16_t b)
{
    int16_t m1 = 99, m2 = 99;
    drive_calculate_wheels(l,r,&m1,&m2);
    printf("left=%d right=%d -> M1=%d M2=%d (expected %d,%d)\n",l,r,m1,m2,a,b);
    assert(m1==a && m2==b);
}
int main(void)
{
#ifdef TEST_DISABLED
    assert(!drive_control_ready());
    check(1000,1000,0,0);
    check(-32768,32767,0,0);
#elif defined(TEST_SWAPPED)
    assert(drive_control_ready());
    check(200,200,-3,3);
    check(-1000,1000,-7,-7);
    check(1000,0,0,15);
#elif defined(TEST_SPEED_LIMIT)
    assert(drive_control_ready());
    check(1000,1000,7,7); // 400 mm/s at full output; estimated linear cap 200
    check(-1000,1000,-3,3); // estimated angular cap 400 mrad/s
#else
    assert(drive_control_ready());
    check(0,0,0,0);
    check(200,200,3,3);
    check(-200,-200,-3,-3);
    check(1000,1000,15,15);
    check(-1000,-1000,-15,-15);
    check(-1000,1000,-7,7);
    check(1000,-1000,7,-7);
    check(1000,0,15,0);
    check(0,1000,0,15);
    check(1001,0,0,0);
    check(-32768,32767,0,0);
#endif
    puts("PASS drive: wheel normalization, directions, mapping, estimated limits and inhibition");
    return 0;
}
