#include <assert.h>
#include <stdio.h>
#include "drive_control.h"

static void check(int16_t v, int16_t w, int16_t a, int16_t b)
{
    int16_t m1 = 99, m2 = 99;
    drive_calculate(v,w,&m1,&m2);
    printf("v=%d w=%d -> M1=%d M2=%d (expected %d,%d)\n",v,w,m1,m2,a,b);
    assert(m1==a && m2==b);
}
int main(void)
{
#ifdef TEST_DISABLED
    assert(!drive_control_ready());
    check(100,200,0,0);
    check(-32768,32767,0,0);
#elif defined(TEST_SWAPPED)
    assert(drive_control_ready());
    check(100,0,-8,8);
    check(0,400,-8,-8);
#else
    assert(drive_control_ready());
    check(0,0,0,0);
    check(100,0,8,8);
    check(-100,0,-8,-8);
    check(0,400,-8,8);
    check(0,-400,8,-8);
    check(100,400,0,15);
    check(200,400,5,15);
    check(32767,32767,5,15);
    check(-32768,-32768,-5,-15);
#endif
    puts("PASS drive");
    return 0;
}
